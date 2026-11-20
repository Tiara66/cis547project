#include "ArrayRangeAdapter.h"
#include "llvm/IR/CFG.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/Module.h"
#include "llvm/Support/JSON.h"
#include "llvm/Support/raw_ostream.h"
#include <vector>
using namespace llvm;
namespace bounds {
ArrayRangeAdapter::ArrayRangeAdapter(Function &F, bool constantsOnly)
    : ConstantOnly(constantsOnly) {
  if (F.isDeclaration()) return;
  // Enumerate structurally reachable blocks, then detect cycles with Kahn's
  // algorithm. The current shared CFG has no widening; never send it a cycle.
  std::vector<const BasicBlock *> pending{&F.getEntryBlock()};
  while (!pending.empty()) {
    auto *BB = pending.back(); pending.pop_back();
    if (!ReachableBlocks.insert(BB).second) continue;
    for (auto *Succ : successors(BB)) pending.push_back(Succ);
  }
  std::map<const BasicBlock *, unsigned> indegree;
  for (auto *BB : ReachableBlocks) indegree[BB] = 0;
  for (auto *BB : ReachableBlocks)
    for (auto *Succ : successors(BB)) ++indegree[Succ];
  pending.clear();
  for (auto &entry : indegree) if (!entry.second) pending.push_back(entry.first);
  unsigned visited = 0;
  while (!pending.empty()) {
    auto *BB = pending.back(); pending.pop_back(); ++visited;
    for (auto *Succ : successors(BB))
      if (--indegree[Succ] == 0) pending.push_back(Succ);
  }
  Cyclic = visited != ReachableBlocks.size();
  if (Cyclic || ConstantOnly) return;

  interval::IntervalCFG cfg;
  cfg.run(F);
  for (auto &BB : F) {
    auto *entry = cfg.getInState(&BB);
    if (!entry || !entry->reachable) continue;
    interval::State state = entry->values;
    for (auto &I : BB) {
      Before.emplace(&I, state);
      if (!I.getType()->isIntegerTy()) continue;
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
    {"engine", ConstantOnly ? "constants" : (Cyclic ? "cycle_fallback" : "shared_cfg")},
    {"reachable_blocks", int64_t(ReachableBlocks.size())},
    {"instruction_states", int64_t(Before.size())},
    {"convergence_iterations", nullptr}};
  if (Cyclic && !ConstantOnly)
    row["limitation"] = "cyclic CFG uses constant-only fallback until shared widening is available";
  outs() << formatv("{0}\n", json::Value(std::move(row)));
}
} // namespace bounds
