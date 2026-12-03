#pragma once

#include "Interval.h"
#include "StraightLineRanges.h"

#include "llvm/ADT/DenseMap.h"
#include "llvm/IR/Instructions.h"
#include "llvm/Support/JSON.h"

namespace interval {

using State =
    llvm::DenseMap<const llvm::Value *, Interval>;

// Look up the interval of an LLVM value.
Interval lookup(
    const llvm::Value &Value,
    const State &In
);

// Evaluate arithmetic and cast instructions.
// These functions retain Yini's existing semantics.
Interval arithmetic(
    const llvm::BinaryOperator &Op,
    const State &In,
    llvm::json::Object &Row,
    ReportMode Mode
);

Interval castRange(
    const llvm::CastInst &Op,
    unsigned Bits,
    const State &In
);

Interval checkArithmetic(unsigned opcode, unsigned bits, Interval lhs, Interval rhs,
                     bool unsignedOp, llvm::json::Object &row);

// Common instruction evaluator for the CFG engine.
Interval evaluateInstruction(
    const llvm::Instruction &Inst,
    const State &In
);

} // namespace interval