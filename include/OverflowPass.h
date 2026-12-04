#pragma once
#include "llvm/IR/PassManager.h"

namespace interval {
struct OverflowPass : llvm::PassInfoMixin<OverflowPass> {
  bool narrowing, refinement, widening;
  OverflowPass(bool narrow, bool refine, bool widen) : narrowing(narrow), refinement(refine), widening(widen) {}
  llvm::PreservedAnalyses run(llvm::Function &, llvm::FunctionAnalysisManager &);
};
}
