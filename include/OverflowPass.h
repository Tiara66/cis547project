#pragma once
#include "llvm/IR/PassManager.h"

namespace interval {
struct OverflowPass : llvm::PassInfoMixin<OverflowPass> {
  bool narrowing, refinement;
  OverflowPass(bool narrow, bool refine) : narrowing(narrow), refinement(refine) {}
  llvm::PreservedAnalyses run(llvm::Function &, llvm::FunctionAnalysisManager &);
};
}
