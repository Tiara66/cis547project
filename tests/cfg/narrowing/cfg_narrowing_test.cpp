#include "IntervalCFG.h"
#include "llvm/AsmParser/Parser.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/LLVMContext.h"
#include "llvm/IR/Module.h"
#include "llvm/Support/SourceMgr.h"
#include "llvm/Support/raw_ostream.h"
#include <iostream>
using namespace llvm;
using namespace interval;
int main(int argc, char **argv) {
    if (argc != 2) return 1;
    LLVMContext Context;
    SMDiagnostic Error;
    auto M = parseAssemblyFile(argv[1], Error, Context);
    if (!M) { Error.print("cfg_narrowing_test", errs()); return 1; }
    unsigned failures = 0;
    auto expect = [&](const char *function, const char *block, const char *value,
                      const Interval &expected) {
        Function *F = M->getFunction(function);
        const BasicBlock *B = nullptr;
        const Value *V = nullptr;
        if (F) {
            for (auto &A : F->args()) if (A.getName() == value) V = &A;
            for (auto &BB : *F) {
                if (BB.getName() == block) B = &BB;
                for (auto &I : BB) if (I.getName() == value) V = &I;
            }
        }
        bool ok = false;
        if (F && B) {
            IntervalCFG CFG;
            CFG.run(*F);
            auto *S = CFG.getInState(B);
            auto *Out = CFG.getOutState(B);
            if (expected.isBottom()) ok = S && Out && !S->reachable && !Out->reachable;
            else ok = S && Out && S->reachable && Out->reachable && V && lookup(*V, S->values) == expected;
        }
        std::cout << (ok ? "PASS: " : "FAIL: ") << function << " " << block
                  << " %" << value << " expected " << expected.toString() << "\n";
        if (!ok) ++failures;
    };
    expect("both_bounds", "header", "i", Interval::closed(-1, 1));
    expect("both_bounds", "exit", "i", Interval::closed(-1, 1));
    expect("unknown_bound", "header", "i", Interval::top());
    expect("unknown_bound", "exit", "i", Interval::top());
    expect("reverse_layout", "header", "i", Interval::closed(0, 10));
    expect("reverse_layout", "body", "i", Interval::closed(0, 9));
    expect("reverse_layout", "exit1", "i", Interval::constant(10));
    expect("reverse_layout", "exit2", "i", Interval::constant(10));
    expect("reverse_layout", "exit3", "i", Interval::fromBounds(10, std::nullopt));
    expect("reverse_layout", "exit4", "i", Interval::fromBounds(10, std::nullopt));
    expect("pruned_exit", "header", "i", Interval::closed(0, 1));
    expect("pruned_exit", "bad", "i", Interval::bottom());
    expect("pruned_exit", "exit", "i", Interval::closed(0, 1));
    std::cout << failures << " failed checks\n";
    return failures ? 1 : 0;
}
