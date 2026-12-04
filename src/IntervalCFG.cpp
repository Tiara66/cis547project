#include "IntervalCFG.h"
#include "llvm/ADT/SetVector.h"
#include "llvm/IR/CFG.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/Instructions.h"
#include <functional>
#include <set>
#include <limits>

namespace interval {
namespace {
using llvm::BasicBlock;
using llvm::Value;

using BlockMap = std::map<const BasicBlock *, BlockState>;

// Missing entries represent top, not bottom.
void assign(State &S, const Value *V, const Interval &I) {
    if (I.isTop()) {
        S.erase(V);
    } else {
        S[V] = I;
    }
}

Interval widenInterval(const Interval &Old, const Interval &New) {
    if (Old.isBottom()) {
        return New;
    }
    if (New.isBottom()) {
        return Old;
    }

    auto L = Old.lowerBound(), U = Old.upperBound();
    auto NL = New.lowerBound(), NU = New.upperBound();

    if (!NL || (L && *NL < *L)) {
        L.reset();
    }
    if (!NU || (U && *NU > *U)) {
        U.reset();
    }

    return Interval::fromBounds(L, U);
}

BlockState widenState(const BlockState &Old, const BlockState &New) {
    if (!Old.reachable) {
        return New;
    }
    if (!New.reachable) {
        return Old;
    }

    BlockState R;
    R.reachable = true;

    for (const auto &E : Old.values) {
        auto It = New.values.find(E.first);
        assign(R.values, E.first, 
            widenInterval(E.second, It == New.values.end() ? Interval::top() : It->second));
    }
    return R;
}

// DFS back-edge targets are widening points. This also covers cycles
// that are not natural loops, without a dependency on LLVMAnalysis.
std::set<const BasicBlock *> findWideningPoints(llvm::Function &F) {
    std::set<const BasicBlock *> Seen, Active, Headers;
    std::function<void(const BasicBlock *)> Visit = [&](const BasicBlock *B) {
        Seen.insert(B); Active.insert(B);
        for (auto *S : llvm::successors(B)) {
            if (Active.count(S)) {
                Headers.insert(S);
            } else if (!Seen.count(S)) {
                Visit(S);
            }
        }
        Active.erase(B);
    };
    Visit(&F.getEntryBlock());
    return Headers;
}

BlockState refineBranch(const BasicBlock *Pred, const BasicBlock *Succ, BlockState Edge) {
    if (!Edge.reachable) {
        return Edge;
    }

    const auto *Br = llvm::dyn_cast<llvm::BranchInst>(Pred->getTerminator());

    if (!Br || !Br->isConditional()) {
        return Edge;
    }

    if (Br->getSuccessor(0) == Br->getSuccessor(1)) {
        return Edge;
    }

    bool TrueEdge;
    if (Br->getSuccessor(0) == Succ) {
        TrueEdge = true;
    } else {
        TrueEdge = false;
    }

    if (const auto *C = llvm::dyn_cast<llvm::ConstantInt>(Br->getCondition())) {
        return C->isOne() == TrueEdge ? Edge : BlockState{};
    }

    const auto *Cmp = llvm::dyn_cast<llvm::ICmpInst>(Br->getCondition());

    if (!Cmp || Cmp->getParent() != Pred) {
        return Edge;
    }

    auto P = TrueEdge ? Cmp->getPredicate() : Cmp->getInversePredicate();

    const Value *V = Cmp->getOperand(0);

    const auto *C = llvm::dyn_cast<llvm::ConstantInt>(Cmp->getOperand(1));

    if (!C) {
        C = llvm::dyn_cast<llvm::ConstantInt>(V);
        V = Cmp->getOperand(1);
        P = llvm::CmpInst::getSwappedPredicate(P);
    }

    if (!C || C->getBitWidth() > 64 || !V->getType()->isIntegerTy()) {
        return Edge;
    }

    if (llvm::isa<llvm::UndefValue>(V) || llvm::isa<llvm::PoisonValue>(V)) {
        return Edge;
    }

    int64_t K = C->getSExtValue();

    Interval I = lookup(*V, Edge.values);
    Interval Constraint = Interval::top();
    using llvm::CmpInst;

    switch (P) {
        case CmpInst::ICMP_SLT:
            if (K == std::numeric_limits<int64_t>::min()) {
                return BlockState{};
            }
            Constraint = Interval::fromBounds(std::nullopt, K - 1);
            break;

        case CmpInst::ICMP_SLE:
            Constraint = Interval::fromBounds(std::nullopt, K);
            break;

        case CmpInst::ICMP_SGT:
            if (K == std::numeric_limits<int64_t>::max()) {
                return BlockState{};
            }
            Constraint = Interval::fromBounds(K + 1, std::nullopt);
            break;

        case CmpInst::ICMP_SGE:
            Constraint = Interval::fromBounds(K, std::nullopt);
            break;

        case CmpInst::ICMP_EQ:
            Constraint = Interval::constant(K);
            break;

        case CmpInst::ICMP_NE:
            if (I == Interval::constant(K)) {
                return BlockState{};
            }
            if (I.lowerBound() == K && K != std::numeric_limits<int64_t>::max()) {
                Constraint = Interval::fromBounds(K + 1, std::nullopt);
            } else if (I.upperBound() == K && K != std::numeric_limits<int64_t>::min()) {
                Constraint = Interval::fromBounds(std::nullopt, K - 1);
            }
            break;

        default:
            return Edge;
    }
    Interval Refined = I.meet(Constraint);

    if (Refined.isBottom()) {
        return BlockState{};
    }

    if (!llvm::isa<llvm::Constant>(V)) {
        assign(Edge.values, V, Refined);
    }

    return Edge;
}

Interval narrowInterval(const Interval &Old, const Interval &New) {
    if (New.isBottom()) {
        return New;
    }
    if (Old.isBottom()) {
        return Old;
    }

    auto L = Old.lowerBound();
    auto U = Old.upperBound();

    if (!L) {
        L = New.lowerBound();
    }
    if (!U) {
        U = New.upperBound();
    }

    return Interval::fromBounds(L, U);
}

BlockState narrowState(const BlockState &Old, const BlockState &New) {
    if (!New.reachable) {
        return New;
    }
    if (!Old.reachable) {
        return Old;
    }

    BlockState R = Old;

    // Missing entries represent TOP
    for (const auto &E : New.values) {
        auto It = Old.values.find(E.first);
        Interval O = It == Old.values.end() ? Interval::top() : It->second;
        assign(R.values, E.first, narrowInterval(O, E.second));
    }

    return R;
}

bool subsetState(const BlockState &A, const BlockState &B) {
    return equalState(joinState(A, B), B);
}

BlockState flowIn(BasicBlock *BB, const BasicBlock *Entry, const BlockMap &OutMap, bool refinement) {
    BlockState R;

    if (BB == Entry) {
        R.reachable = true;
        return R;
    }

    for (auto *Pred : llvm::predecessors(BB)) {
        BlockState Edge = refinement ? refineBranch(Pred, BB, OutMap.at(Pred)) : OutMap.at(Pred);

        if (!Edge.reachable) {
            continue;
        }

        // PHI
        State Incoming = Edge.values;

        for (const auto &Phi : BB->phis()) {
            if (!Phi.getType()->isIntegerTy()) {
                continue;
            }

            const Value *V = Phi.getIncomingValueForBlock(Pred);
            assign(Edge.values, &Phi, lookup(*V, Incoming));
        }

        R = joinState(R, Edge);
    }

    return R;
}

BlockState transferBlock(BasicBlock *BB, BlockState S) {
    if (!S.reachable) {
        return S;
    }

    for (const auto &I : *BB) {
        if (!I.getType()->isIntegerTy() || llvm::isa<llvm::PHINode>(I)) {
            continue;
        }
        assign(S.values, &I, evaluateInstruction(I, S.values));
    }
    return S;
}

} // namespace

// Compare two abstract states.
bool equalState(const BlockState &A, const BlockState &B) {
    if (A.reachable != B.reachable)
        return false;

    if (!A.reachable)
        return true;

    for (const auto &Entry : A.values) {
        const llvm::Value *V = Entry.first;

        auto It = B.values.find(V);
        Interval Other = It == B.values.end() ? Interval::top() : It->second;

        if (!(Entry.second == Other))
            return false;
    }

    for (const auto &Entry : B.values) {
        const llvm::Value *V = Entry.first;

        auto It = A.values.find(V);
        Interval Other = It == A.values.end() ? Interval::top() : It->second;

        if (!(Entry.second == Other))
            return false;
    }

    return true;
}

// Join two complete abstract states.
BlockState joinState(const BlockState &A, const BlockState &B) {
    if (!A.reachable)
        return B;

    if (!B.reachable)
        return A;

    BlockState Result;
    Result.reachable = true;

    // Missing variables represent top.
    for (const auto &Entry : A.values) {
        const llvm::Value *V = Entry.first;

        auto It = B.values.find(V);
        Interval Other = It == B.values.end() ? Interval::top() : It->second;

        Interval Joined = Entry.second.join(Other);

        if (!(Joined == Interval::top()))
            Result.values[V] = Joined;
    }

    return Result;
}

// Return the IN state of a basic block.
const BlockState *IntervalCFG::getInState(
    const llvm::BasicBlock *BB
) const {
    auto It = InMap.find(BB);
    return It == InMap.end() ? nullptr : &It->second;
}

// Return the OUT state of a basic block.
const BlockState *IntervalCFG::getOutState(
    const llvm::BasicBlock *BB
) const {
    auto It = OutMap.find(BB);
    return It == OutMap.end() ? nullptr : &It->second;
}

void IntervalCFG::run(llvm::Function &F, bool narrowing, bool refinement, bool widening) {
    visits = sweeps = 0;
    InMap.clear();
    OutMap.clear();

    if (F.isDeclaration()) {
        return;
    }

    auto *Entry = &F.getEntryBlock();
    auto Headers = findWideningPoints(F);

    llvm::SetVector<BasicBlock *> WorkSet;

    for (auto &BB : F) {
        InMap[&BB] = BlockState{};
        OutMap[&BB] = BlockState{};
    }

    WorkSet.insert(Entry);

    // Ascending phase (with widening)
    while (!WorkSet.empty()) {
        ++visits;
        BasicBlock *BB = WorkSet.pop_back_val();

        BlockState Candidate = flowIn(BB, Entry, OutMap, refinement);

        Candidate = joinState(InMap.at(BB), Candidate);

        // Widening
        if (widening && Headers.count(BB))
            Candidate = widenState(InMap.at(BB), Candidate);

        InMap[BB] = Candidate;

        // Transfer
        BlockState NewOut = joinState(
            OutMap.at(BB),
            transferBlock(BB, Candidate)
        );

        // Update worklist
        if (!equalState(NewOut, OutMap.at(BB))) {
            OutMap[BB] = NewOut;

            for (auto *Succ : llvm::successors(BB))
                WorkSet.insert(Succ);
        }
    }
    
    // Descending phase: narrowing
    constexpr unsigned MaxNarrowIter = 3;

    for (unsigned Iter = 0; narrowing && Iter < MaxNarrowIter; ++Iter) {
        ++sweeps;
        const auto SavedIn = InMap;
        const auto SavedOut = OutMap;
        bool Changed = false;
        bool Valid = true;

        for (auto &BB : F) {
            BlockState Candidate = flowIn(&BB, Entry, OutMap, refinement);
            const auto &OldIn = InMap.at(&BB);
            const auto &OldOut = OutMap.at(&BB);

            // A descending step must not expand any abstract state.
            if (!subsetState(Candidate, OldIn)) {
                Valid = false;
                break;
            }
            if (Headers.count(&BB)) {
                Candidate = narrowState(OldIn, Candidate);
            }

            BlockState NewOut = transferBlock(&BB, Candidate);
            if (!subsetState(NewOut, OldOut)) {
                Valid = false;
                break;
            }

            if (!equalState(Candidate, OldIn) || !equalState(NewOut, OldOut)) {
                Changed = true;
            }

            InMap[&BB] = Candidate;
            OutMap[&BB] = NewOut;
        }

        // Check every CFG equation before accepting this sweep.
        if (Valid) {
            for (auto &BB : F) {
                if (!subsetState(flowIn(&BB, Entry, OutMap, refinement), InMap.at(&BB)) ||
                    !subsetState(transferBlock(&BB, InMap.at(&BB)), OutMap.at(&BB))) {
                    Valid = false;
                    break;
                }
            }
        }

        if (!Valid) {
            InMap = SavedIn;
            OutMap = SavedOut;
            break;
        }
        if (!Changed) break;
    }
}

} // namespace interval
