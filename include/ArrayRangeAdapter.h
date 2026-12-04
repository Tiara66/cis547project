#pragma once
#include "ArrayBounds.h"
#include "IntervalCFG.h"
#include <map>
#include <set>
namespace bounds {
// Read-only adapter over the shared domain/transfer/CFG engine.
// No changes to Interval, IntervalTransfer or IntervalCFG are required.
class ArrayRangeAdapter {
public:
  explicit ArrayRangeAdapter(llvm::Function &F, bool constantsOnly = false,
                             bool narrowing = true, bool refinement = true, bool widening = true);
  std::optional<Range> query(const llvm::Value *, const llvm::Instruction *) const;
  bool reachable(const llvm::Instruction *) const;
  void reportStats(llvm::Function &) const;
private:
  std::set<const llvm::BasicBlock *> ReachableBlocks;
  std::map<const llvm::Instruction *, interval::State> Before;
  bool ConstantOnly = false;
  bool Narrowing = true, Refinement = true, Widening = true;
  unsigned Visits = 0, Sweeps = 0;
};
} // namespace bounds
