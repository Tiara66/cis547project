#include "ArrayBounds.h"
#include "llvm/ADT/MapVector.h"
#include "llvm/IR/InstIterator.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/DebugInfoMetadata.h"
#include "llvm/IR/Operator.h"
#include "llvm/Support/JSON.h"
#include "llvm/Support/raw_ostream.h"
#include <set>
using namespace llvm;
namespace bounds {
struct Pointer { const AllocaInst *object; Range offset; bool unknown; };
static Pointer resolve(const Value *V, const Instruction *At, const DataLayout &DL,
                       const RangeQuery &query, std::set<const Value *> &seen) {
  if (!seen.insert(V).second) return {nullptr, {0,0}, true};
  if (auto *A = dyn_cast<AllocaInst>(V)) return {A, {0,0}, false};
  if (auto *G = dyn_cast<GEPOperator>(V)) {
    auto P = resolve(G->getPointerOperand(), At, DL, query, seen);
    if (!P.object) return P;
    unsigned bits = DL.getIndexSizeInBits(G->getPointerAddressSpace());
    MapVector<Value *, APInt> variables;
    APInt constant(bits, 0);
    if (bits > 64 || !G->collectOffset(DL, bits, variables, constant)) {
      P.unknown = true; return P;
    }
    __int128 lo = P.offset.lower, hi = P.offset.upper;
    lo += constant.getSExtValue(); hi += constant.getSExtValue();
    for (auto &entry : variables) {
      auto R = query(entry.first, At);
      if (!R || R->lower > R->upper) { P.unknown = true; return P; }
      int64_t scale = entry.second.getSExtValue();
      __int128 a = (__int128)scale * R->lower, b = (__int128)scale * R->upper;
      lo += std::min(a,b); hi += std::max(a,b);
      if (lo < INT64_MIN || hi > INT64_MAX) { P.unknown = true; return P; }
    }
    if (lo < INT64_MIN || hi > INT64_MAX) P.unknown = true;
    else P.offset = {(int64_t)lo, (int64_t)hi};
    return P;
  }
  if (auto *B = dyn_cast<BitCastOperator>(V))
    return resolve(B->getOperand(0), At, DL, query, seen);
  return {nullptr, {0,0}, true};
}
void checkFunction(Function &F, RangeQuery query, Reachable reachable) {
  const auto &DL = F.getParent()->getDataLayout();
  for (auto &I : instructions(F)) {
    const Value *ptr = nullptr; Type *type = nullptr;
    if (auto *L = dyn_cast<LoadInst>(&I)) { ptr=L->getPointerOperand(); type=L->getType(); }
    if (auto *S = dyn_cast<StoreInst>(&I)) { ptr=S->getPointerOperand(); type=S->getValueOperand()->getType(); }
    if (!ptr || (reachable && !reachable(&I))) continue;
    std::set<const Value *> seen;
    auto P = resolve(ptr, &I, DL, query, seen);
    std::string status="unsupported", reason="unresolved pointer target";
    auto accessSize = DL.getTypeStoreSize(type);
    uint64_t size=0, width=accessSize.isScalable() ? 0 : accessSize.getFixedValue();
    if (P.object) {
      auto *count = dyn_cast<ConstantInt>(P.object->getArraySize());
      auto objectSize = DL.getTypeAllocSize(P.object->getAllocatedType());
      if (!count || count->getValue().getActiveBits()>63 || objectSize.isScalable() || accessSize.isScalable())
        reason="dynamic or scalable allocation/access";
      else if ((__int128)objectSize.getFixedValue()*count->getZExtValue()>INT64_MAX)
        reason="allocation size exceeds supported offset range";
      else {
        size=objectSize.getFixedValue()*count->getZExtValue(); width=accessSize.getFixedValue();
        reason="object boundary";
        if (P.unknown) { status="possible"; reason="unknown offset"; }
        else if (P.offset.lower>=0 && (__int128)P.offset.upper+width<=size) status="safe";
        else if (P.offset.upper<0 || (__int128)P.offset.lower+width>size) status="definite";
        else status="possible";
      }
    }
    auto loc=I.getDebugLoc();
    json::Object O{{"bug_class","array_bounds"},{"function",F.getName()},
      {"file",loc ? loc->getFilename().str() : ""}, {"line",(int64_t)(loc ? loc.getLine():0)},
      {"column",(int64_t)(loc ? loc.getCol():0)}, {"status",status},{"reason",reason},
      {"object_bytes",(int64_t)size},{"access_bytes",(int64_t)width}};
    if (P.object && !P.unknown) { O["offset_lower"]=P.offset.lower; O["offset_upper"]=P.offset.upper; }
    outs()<<formatv("{0}\n",json::Value(std::move(O)));
  }
}
}
