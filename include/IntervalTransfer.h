#pragma once

#include "Interval.h"
#include "llvm/ADT/DenseMap.h"
#include "llvm/IR/Instruction.h"

namespace interval {

using State = llvm::DenseMap<
    const llvm::Value *, Interval
>;

// Evaluate an instruction using the incoming state.
// Integer arithmetic and cast semantics come from Yini.
Interval evaluateInstruction(
    const llvm::Instruction &Inst,
    const State &In
);

} // namespace interval