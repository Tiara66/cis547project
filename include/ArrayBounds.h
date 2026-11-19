#pragma once
#include "llvm/IR/Instructions.h"
#include <functional>
#include <optional>
#include <cstdint>
namespace bounds {
// Mathematical signed ranges at the instruction BEFORE the access. nullopt = top.
// The producer must return top after possible machine-integer overflow.
struct Range { int64_t lower, upper; };
using RangeQuery = std::function<std::optional<Range>(const llvm::Value *, const llvm::Instruction *)>;
// Checks reachable accesses only when the caller supplies a reachability predicate.
using Reachable = std::function<bool(const llvm::Instruction *)>;
void checkFunction(llvm::Function &, RangeQuery, Reachable = {});
}
