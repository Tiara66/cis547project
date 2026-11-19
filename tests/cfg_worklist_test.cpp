
#include "IntervalCFG.h"

#include "llvm/AsmParser/Parser.h"
#include "llvm/IR/BasicBlock.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/LLVMContext.h"
#include "llvm/IR/Module.h"
#include "llvm/Support/SourceMgr.h"

#include <iostream>
#include <memory>

using namespace llvm;
using namespace interval;

int main() {
    LLVMContext Context;
    SMDiagnostic Error;

    const char *IR = R"(
        define i32 @branch_test(i32 %x) {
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

        define i32 @arithmetic_test() {
        entry:
            %x = add nsw i32 5, 3
            br label %next

        next:
            %y = add nsw i32 %x, 2
            ret i32 %y
        }
    )";

    std::unique_ptr<Module> M =
        parseAssemblyString(IR, Error, Context);

    if (!M) {
        Error.print("cfg_worklist_test", errs());
        return 1;
    }

    IntervalCFG Analysis;

    // Test 1: CFG reachability.
    Function *Branch = M->getFunction("branch_test");
    Analysis.run(*Branch);

    for (BasicBlock &BB : *Branch) {
        const BlockState *In = Analysis.getInState(&BB);
        const BlockState *Out = Analysis.getOutState(&BB);

        if (!In || !Out || !In->reachable || !Out->reachable) {
            std::cerr << "FAIL: block " << BB.getName().str()
                      << " is not reachable\n";
            return 1;
        }

        std::cout << "PASS: block " << BB.getName().str()
                  << " is reachable\n";
    }

    // Test 2: Interval propagation across basic blocks.
    Function *Arithmetic = M->getFunction("arithmetic_test");
    Analysis.run(*Arithmetic);

    BasicBlock &Entry = Arithmetic->getEntryBlock();
    BasicBlock *Next = Entry.getTerminator()->getSuccessor(0);

    Instruction *X = &Entry.front();
    Instruction *Y = &Next->front();

    const BlockState *EntryOut = Analysis.getOutState(&Entry);
    const BlockState *NextIn = Analysis.getInState(Next);
    const BlockState *NextOut = Analysis.getOutState(Next);

    if (!EntryOut || !NextIn || !NextOut ||
        !EntryOut->reachable || !NextIn->reachable ||
        !NextOut->reachable) {
        std::cerr << "FAIL: arithmetic blocks not reachable\n";
        return 1;
    }

    auto checkInterval = [](const BlockState *S,
                            const Value *V,
                            int64_t Expected) {
        auto It = S->values.find(V);
        return It != S->values.end() &&
               It->second == Interval::constant(Expected);
    };

    if (!checkInterval(EntryOut, X, 8)) {
        std::cerr << "FAIL: expected x = [8,8] in entry OUT\n";
        return 1;
    }

    if (!checkInterval(NextIn, X, 8)) {
        std::cerr << "FAIL: expected x = [8,8] in next IN\n";
        return 1;
    }

    if (!checkInterval(NextOut, Y, 10)) {
        std::cerr << "FAIL: expected y = [10,10] in next OUT\n";
        return 1;
    }

    std::cout << "PASS: x = [8,8] propagated to next block\n";
    std::cout << "PASS: y = [10,10] calculated correctly\n";
    std::cout << "CFG worklist tests passed\n";

    return 0;
}
