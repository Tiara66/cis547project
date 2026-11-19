#pragma once

#include "llvm/IR/PassManager.h"

namespace interval {
enum class ReportMode { Ranges, SignedAddition };

// Print integer SSA ranges in program order within a single basic block.
struct StraightLineRangesPass : llvm::PassInfoMixin<StraightLineRangesPass> {
  explicit StraightLineRangesPass(ReportMode mode = ReportMode::Ranges) : mode(mode) {}
  llvm::PreservedAnalyses run(llvm::Function &, llvm::FunctionAnalysisManager &);
private:
  ReportMode mode;
};
} // namespace interval
