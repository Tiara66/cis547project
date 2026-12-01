#include "IntervalCFG.h"
#include "llvm/AsmParser/Parser.h"
#include "llvm/IR/Instructions.h"
#include "llvm/IR/LLVMContext.h"
#include "llvm/IR/Module.h"
#include "llvm/Support/SourceMgr.h"
#include <iostream>
#include <memory>
#include <string>

using namespace llvm;
using namespace interval;

int main(int argc, char **argv) {
    if (argc != 2) {
        std::cerr << "Usage: cfg_widening_test <test-directory>\n";
        return 1;
    }
    unsigned failures = 0;
    auto check = [&](bool ok, const std::string &message) {
        std::cout << (ok ? "PASS: " : "FAIL: ") << message << std::endl;
        if (!ok) ++failures;
    };
    for (unsigned test = 1; test <= 8; ++test) {
        const char *files[] = {"01_straight.ll", "02_branch_join.ll",
            "03_increasing.ll", "04_decreasing.ll", "05_stable_loop.ll",
            "06_no_refinement.ll", "07_upper_constant.ll", "08_lower_constant.ll"};
        std::string path = std::string(argv[1]) + "/" + files[test - 1];
        std::cout << "\n=== " << files[test - 1] << " ===" << std::endl;
        LLVMContext Context;
        SMDiagnostic Error;
        auto M = parseAssemblyFile(path, Error, Context);
        if (!M || M->empty()) {
            Error.print("cfg_widening_test", errs());
            ++failures;
            continue;
        }
        Function &F = *M->begin();
        IntervalCFG Analysis;
        Analysis.run(F);
        for (auto &BB : F) {
            auto *In = Analysis.getInState(&BB);
            auto *Out = Analysis.getOutState(&BB);
            bool reachable = !(test == 6 && BB.getName() == "right");
            check(In && Out && In->reachable == reachable && Out->reachable == reachable,
                  BB.getName().str() + (reachable ? " reachable" : " unreachable"));
        }
        auto expect = [&](const char *block, const char *value, bool in,
                          const Interval &expected) {
            const BasicBlock *B = nullptr;
            const Value *V = nullptr;
            for (auto &BB : F) {
                if (BB.getName() == block) B = &BB;
                for (auto &I : BB) if (I.getName() == value) V = &I;
            }
            std::string label = std::string(block) + (in ? " IN %" : " OUT %") + value;
            auto *S = B ? (in ? Analysis.getInState(B) : Analysis.getOutState(B)) : nullptr;
            if (!S || !S->reachable || !V) { check(false, label + " missing"); return; }
            auto actual = lookup(*V, S->values);
            check(actual == expected, label + " = " + actual.toString() +
                  " (expected " + expected.toString() + ")");
        };
        switch (test) {
        case 1:
            expect("entry", "x", false, Interval::constant(3));
            expect("entry", "y", false, Interval::constant(8)); break;
        case 2:
            expect("merge", "x", true, Interval::closed(2, 5));
            expect("merge", "y", false, Interval::closed(3, 6)); break;
        case 3:
            expect("header", "i", true, Interval::fromBounds(0, std::nullopt));
            expect("body", "next", false, Interval::closed(1, 10));
            expect("exit", "i", true, Interval::fromBounds(10, std::nullopt)); break;
        case 4:
            expect("header", "i", true, Interval::fromBounds(std::nullopt, 10));
            expect("body", "next", false, Interval::closed(0, 9));
            expect("exit", "i", true, Interval::fromBounds(std::nullopt, 0)); break;
        case 5:
            expect("header", "i", true, Interval::constant(7));
            expect("body", "next", false, Interval::constant(7));
            expect("exit", "i", true, Interval::constant(7)); break;
        case 6:
            expect("left", "a", false, Interval::constant(6));
            break;
        case 7:
            expect("header", "i", true, Interval::fromBounds(0, std::nullopt));
            expect("exit", "i", true, Interval::fromBounds(0, std::nullopt)); break;
        case 8:
            expect("header", "i", true, Interval::fromBounds(std::nullopt, 10));
            expect("exit", "i", true, Interval::fromBounds(std::nullopt, 10)); break;
        }
    }
    std::cout << "\n" << failures << " failed checks\n";
    return failures ? 1 : 0;
}
