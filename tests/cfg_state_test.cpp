#include "IntervalCFG.h"

#include "llvm/IR/LLVMContext.h"
#include "llvm/IR/Constants.h"

#include <cassert>
#include <iostream>

using namespace interval;

int main() {
    llvm::LLVMContext Context;

    auto *X = llvm::ConstantInt::get(
        llvm::Type::getInt32Ty(Context), 1
    );

    BlockState A;
    A.reachable = true;
    A.values[X] = Interval::closed(1, 5);

    BlockState B;
    B.reachable = true;
    B.values[X] = Interval::closed(3, 10);

    BlockState Result = joinState(A, B);

    assert(Result.reachable);

    auto It = Result.values.find(X);
    assert(It != Result.values.end());
    assert(It->second == Interval::closed(1, 10));

    std::cout << "CFG state join test passed\n";
}