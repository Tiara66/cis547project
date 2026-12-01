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
    if (!M) { Error.print("cfg_branch_refinement_test", errs()); return 1; }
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
    expect("slt", "yes", "x", Interval::closed(0, 4));
    expect("slt", "no", "x", Interval::closed(5, 10));
    expect("sle", "yes", "x", Interval::closed(0, 5));
    expect("sle", "no", "x", Interval::closed(6, 10));
    expect("sgt", "yes", "x", Interval::closed(6, 10));
    expect("sgt", "no", "x", Interval::closed(0, 5));
    expect("sge", "yes", "x", Interval::closed(5, 10));
    expect("sge", "no", "x", Interval::closed(0, 4));
    expect("swapped", "yes", "x", Interval::closed(6, 10));
    expect("swapped", "no", "x", Interval::closed(0, 5));
    expect("eq", "yes", "x", Interval::closed(5, 5));
    expect("eq", "no", "x", Interval::closed(0, 10));
    expect("ne_endpoint", "yes", "x", Interval::closed(1, 10));
    expect("ne_endpoint", "no", "x", Interval::closed(0, 0));
    expect("ne_singleton", "yes", "x", Interval::bottom());
    expect("ne_singleton", "no", "x", Interval::closed(5, 5));
    expect("infeasible", "yes", "x", Interval::closed(0, 10));
    expect("infeasible", "no", "x", Interval::bottom());
    expect("unsigned_fallback", "yes", "x", Interval::closed(0, 10));
    expect("unsigned_fallback", "no", "x", Interval::closed(0, 10));
    expect("constant_branch", "yes", "x", Interval::bottom());
    expect("constant_branch", "merge", "x", Interval::constant(7));
    expect("edge_phi", "yes", "p", Interval::constant(5));
    expect("same_successor", "merge", "x", Interval::top());
    std::cout << failures << " failed checks\n";
    return failures ? 1 : 0;
}
