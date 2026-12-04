#include "ArrayRangeAdapter.h"
#include "llvm/IR/CFG.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/Module.h"
#include "llvm/Support/JSON.h"
#include "llvm/Support/raw_ostream.h"
#include <vector>
using namespace llvm;
namespace bounds {
ArrayRangeAdapter::ArrayRangeAdapter(Function &F, bool constantsOnly,
                                     bool narrowing, bool refinement, bool widening)
    : ConstantOnly(constantsOnly), Narrowing(narrowing), Refinement(refinement), Widening(widening) {
  if (F.isDeclaration()) return;
  if (ConstantOnly) {
    // The baseline deliberately does not use value ranges or branch refinement.
    std::vector<const BasicBlock *> pending{&F.getEntryBlock()};
    while (!pending.empty()) {
      auto *BB = pending.back(); pending.pop_back();
      if (!ReachableBlocks.insert(BB).second) continue;
      for (auto *Succ : successors(BB)) pending.push_back(Succ);
    }
    return;
  }

  interval::IntervalCFG cfg;
  cfg.run(F, Narrowing, Refinement, Widening);
  Visits = cfg.visits;
  Sweeps = cfg.sweeps;
  for (auto &BB : F) {
    auto *entry = cfg.getInState(&BB);
    if (!entry || !entry->reachable) continue;
    ReachableBlocks.insert(&BB);
    interval::State state = entry->values;
    for (auto &I : BB) {
      Before.emplace(&I, state);
      // CFG IN already includes predecessor-specific PHI evaluation.
      if (isa<PHINode>(I) || !I.getType()->isIntegerTy()) continue;
      auto range = interval::evaluateInstruction(I, state);
      if (range.isTop()) state.erase(&I);
      else state[&I] = range;
    }
  }
}
std::optional<Range> ArrayRangeAdapter::query(const Value *V, const Instruction *At) const {
  if (auto *C = dyn_cast<ConstantInt>(V)) {
    if (C->getBitWidth() <= 64) return Range{C->getSExtValue(), C->getSExtValue()};
    return std::nullopt;
  }
  auto it = Before.find(At);
  if (it == Before.end()) return std::nullopt;
  auto range = interval::lookup(*V, it->second);
  if (range.isBottom() || !range.isBounded()) return std::nullopt;
  return Range{*range.lowerBound(), *range.upperBound()};
}
bool ArrayRangeAdapter::reachable(const Instruction *At) const {
  return ReachableBlocks.count(At->getParent()) != 0;
}
void ArrayRangeAdapter::reportStats(Function &F) const {
  json::Object row{{"record_type", "analysis_stats"}, {"function", F.getName()},
    {"engine", ConstantOnly ? "constants" : "shared_cfg"},
    {"narrowing_enabled", !ConstantOnly && Narrowing},
    {"refinement_enabled", !ConstantOnly && Refinement},
    {"widening_enabled", !ConstantOnly && Widening},
    {"reachable_blocks", int64_t(ReachableBlocks.size())},
    {"instruction_states", int64_t(Before.size())},
    {"worklist_visits", int64_t(Visits)}, {"narrowing_sweeps", int64_t(Sweeps)}};
  outs() << formatv("{0}\n", json::Value(std::move(row)));
}
} // namespace bounds
