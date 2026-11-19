
#include "IntervalCFG.h"

#include "llvm/AsmParser/Parser.h"
#include "llvm/IR/BasicBlock.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/LLVMContext.h"
#include "llvm/IR/Module.h"
#include "llvm/Support/SourceMgr.h"

#include <cstdlib>
#include <iostream>
#include <memory>

using namespace llvm;
using namespace interval;

int main() {
    LLVMContext Context;
    SMDiagnostic Error;

    const char *IR = R"(
        define i32 @test(i32 %x) {
        entry:
            %cmp = icmp sgt i32 %x, 0
            br i1 %cmp, label %then, label %else

        then:
            br label %merge

        else:
            br label %merge

        merge:
            ret i32 0
        }
    )";

    std::unique_ptr<Module> M =
        parseAssemblyString(IR, Error, Context);

    if (!M) {
        Error.print("cfg_worklist_test", errs());
        return 1;
    }

    Function *F = M->getFunction("test");

    IntervalCFG Analysis;
    Analysis.run(*F);

    for (BasicBlock &BB : *F) {
        const BlockState *In = Analysis.getInState(&BB);
        const BlockState *Out = Analysis.getOutState(&BB);

        if (!In || !Out || !In->reachable || !Out->reachable) {
            std::cerr << "FAIL: block "
                      << BB.getName().str()
                      << " is not reachable\n";
            return 1;
        }

        std::cout << "PASS: block "
                  << BB.getName().str()
                  << " is reachable\n";
    }

    std::cout << "CFG worklist test passed\n";
    return 0;
}
