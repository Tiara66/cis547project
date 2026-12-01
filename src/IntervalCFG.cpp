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

BlockState flowIn(BasicBlock *BB, const BasicBlock *Entry, const BlockMap &OutMap) {
    BlockState R;

    if (BB == Entry) {
        R.reachable = true;
        return R;
    }

    for (auto *Pred : llvm::predecessors(BB)) {
        BlockState Edge = OutMap.at(Pred);

        if (!Edge.reachable) continue;

        // PHI
        State Incoming = Edge.values;

        for (const auto &Phi : BB->phis()) {
            if (!Phi.getType()->isIntegerTy()) continue;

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

void IntervalCFG::run(llvm::Function &F) {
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
        BasicBlock *BB = WorkSet.pop_back_val();

        BlockState Candidate = flowIn(BB, Entry, OutMap);

        Candidate = joinState(InMap.at(BB), Candidate);

        // Widening
        if (Headers.count(BB))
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
}

} // namespace interval
