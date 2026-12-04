#pragma once

#include "IntervalTransfer.h"
#include "llvm/IR/Function.h"

#include <map>

namespace interval {

struct BlockState {
    bool reachable = false;
    State values;

    BlockState() : reachable(false), values() {}
};

bool equalState(const BlockState &A, const BlockState &B);

BlockState joinState(const BlockState &A, const BlockState &B);

class IntervalCFG {
public:
    void run(llvm::Function &F, bool narrowing = true, bool refinement = true, bool widening = true);
    unsigned visits = 0, sweeps = 0;

    const BlockState *getInState(
        const llvm::BasicBlock *BB
    ) const;

    const BlockState *getOutState(
        const llvm::BasicBlock *BB
    ) const;

private:
    std::map<const llvm::BasicBlock *,
             BlockState> InMap;

    std::map<const llvm::BasicBlock *,
             BlockState> OutMap;
};

} // namespace interval