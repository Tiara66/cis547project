#include "IntervalCFG.h"
#include "llvm/IR/CFG.h"
#include "llvm/ADT/SetVector.h"

namespace interval {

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

    for (const auto &Entry : B.values) {
        if (A.values.find(Entry.first) != A.values.end())
            continue;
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

    if (F.isDeclaration())
        return;

    llvm::SetVector<llvm::BasicBlock *> WorkSet;

    for (auto &BB : F) {
        InMap[&BB] = BlockState{};
        OutMap[&BB] = BlockState{};
    }

    InMap[&F.getEntryBlock()].reachable = true;
    WorkSet.insert(&F.getEntryBlock());

    while (!WorkSet.empty()) {
        llvm::BasicBlock *BB = WorkSet.pop_back_val();
        BlockState NewIn;

        if (BB == &F.getEntryBlock())
            NewIn.reachable = true;

        for (auto *Pred : llvm::predecessors(BB)) {
            NewIn = joinState(NewIn, OutMap[Pred]);
        }

        InMap[BB] = NewIn;

        if (!NewIn.reachable)
            continue;

        BlockState NewOut = NewIn;

        for (const auto &Inst : *BB) {
            if (!Inst.getType()->isIntegerTy())
                continue;

            Interval Result = evaluateInstruction(
                Inst, NewOut.values
            );

            if (Result == Interval::top())
                NewOut.values.erase(&Inst);
            else
                NewOut.values[&Inst] = Result;
        }

        if (!equalState(NewOut, OutMap[BB])) {
            OutMap[BB] = NewOut;

            for (auto *Succ : llvm::successors(BB)) {
                WorkSet.insert(Succ);
            }
        }
    }
}

} // namespace interval

