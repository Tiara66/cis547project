#include "ArrayBounds.h"
#include "StraightLineRanges.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Passes/PassPlugin.h"
using namespace llvm;
namespace {
struct ArrayBoundsPass : PassInfoMixin<ArrayBoundsPass> {
  PreservedAnalyses run(Function &F, FunctionAnalysisManager &) {
    bounds::checkFunction(F, [](const Value *V, const Instruction *) -> std::optional<bounds::Range> {
      if (auto *C=dyn_cast<ConstantInt>(V))
        if (C->getBitWidth()<=64) return bounds::Range{C->getSExtValue(),C->getSExtValue()};
      return std::nullopt;
    });
    return PreservedAnalyses::all();
  }
};
}
// Reused Lab 6 new-pass-manager registration structure.
extern "C" LLVM_ATTRIBUTE_WEAK PassPluginLibraryInfo llvmGetPassPluginInfo() {
  return {LLVM_PLUGIN_API_VERSION,"ArrayBounds","0.1",[](PassBuilder &PB) {
    PB.registerPipelineParsingCallback([](StringRef name, ModulePassManager &MPM,
        ArrayRef<PassBuilder::PipelineElement>) {
      if (name == "interval-ranges") {
        MPM.addPass(createModuleToFunctionPassAdaptor(interval::StraightLineRangesPass()));
        return true;
      }
      if (name == "signed-add-overflow") {
        MPM.addPass(createModuleToFunctionPassAdaptor(
            interval::StraightLineRangesPass(interval::ReportMode::SignedAddition)));
        return true;
      }
      if(name!="array-bounds") return false;
      MPM.addPass(createModuleToFunctionPassAdaptor(ArrayBoundsPass())); return true;
    });
  }};
}
