#include "ArrayBounds.h"
#include "OverflowPass.h"
#include "ArrayRangeAdapter.h"
#include "StraightLineRanges.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Passes/PassPlugin.h"
using namespace llvm;
namespace {
struct ArrayBoundsPass : PassInfoMixin<ArrayBoundsPass> {
  explicit ArrayBoundsPass(bool constantsOnly = false, bool narrowing = true, bool refinement = true, bool widening = true)
      : ConstantsOnly(constantsOnly), Narrowing(narrowing), Refinement(refinement), Widening(widening) {}
  bool ConstantsOnly, Narrowing, Refinement, Widening;
  PreservedAnalyses run(Function &F, FunctionAnalysisManager &) {
    if (F.isDeclaration()) return PreservedAnalyses::all();
    bounds::ArrayRangeAdapter ranges(F, ConstantsOnly, Narrowing, Refinement, Widening);
    bounds::checkFunction(F,
      [&](const Value *V, const Instruction *At) { return ranges.query(V, At); },
      [&](const Instruction *At) { return ranges.reachable(At); });
    ranges.reportStats(F);
    return PreservedAnalyses::all();
  }
};
}
// Reused Lab 6 new-pass-manager registration structure.
extern "C" LLVM_ATTRIBUTE_WEAK PassPluginLibraryInfo llvmGetPassPluginInfo() {
  return {LLVM_PLUGIN_API_VERSION,"ArrayBounds","0.1",[](PassBuilder &PB) {
    PB.registerPipelineParsingCallback([](StringRef name, ModulePassManager &MPM,
        ArrayRef<PassBuilder::PipelineElement>) {
      if (name == "integer-overflow" || name == "integer-overflow-no-narrowing" ||
          name == "integer-overflow-no-refinement" || name == "integer-overflow-no-widening") {
        MPM.addPass(createModuleToFunctionPassAdaptor(interval::OverflowPass(
            name != "integer-overflow-no-narrowing", name != "integer-overflow-no-refinement", name != "integer-overflow-no-widening")));
        return true;
      }
      if (name == "interval-ranges") {
        MPM.addPass(createModuleToFunctionPassAdaptor(interval::StraightLineRangesPass()));
        return true;
      }
      if (name == "signed-add-overflow") {
        MPM.addPass(createModuleToFunctionPassAdaptor(
            interval::StraightLineRangesPass(interval::ReportMode::SignedAddition)));
        return true;
      }
      if (name != "array-bounds" && name != "array-bounds-constants" &&
          name != "array-bounds-no-narrowing" && name != "array-bounds-no-refinement" && name != "array-bounds-no-widening") return false;
      MPM.addPass(createModuleToFunctionPassAdaptor(ArrayBoundsPass(
          name == "array-bounds-constants", name != "array-bounds-no-narrowing",
          name != "array-bounds-no-refinement", name != "array-bounds-no-widening")));
      return true;
    });
  }};
}
