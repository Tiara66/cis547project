#include "IntervalTransfer.h"

#include "llvm/ADT/APInt.h"
#include "llvm/ADT/SmallString.h"
#include "llvm/IR/Constants.h"

#include <algorithm>

using namespace llvm;

namespace interval {
namespace {

Interval typeRange(unsigned bits) {
  return Interval::closed(APInt::getSignedMinValue(bits).getSExtValue(),
                          APInt::getSignedMaxValue(bits).getSExtValue());
}

APInt wide(int64_t value) { 
    return APInt(64, value).sext(128); 
}

std::string decimal(const APInt &value) {
  SmallString<48> text;
  value.toStringSigned(text);
  return std::string(text);
}

} // anonymous namespace
Interval lookup(const Value &value, const State &state) {
  if (const auto *c = dyn_cast<ConstantInt>(&value)) {
    if (c->getBitWidth() <= 64)
      return Interval::constant(c->getSExtValue());
  }
  auto found = state.find(&value);
  return found == state.end() ? Interval::top() : found->second;
}
Interval arithmetic(const BinaryOperator &op, const State &state, json::Object &row,
                    ReportMode mode) {
  unsigned bits = op.getType()->getIntegerBitWidth();
  Interval limits = typeRange(bits);
  auto lhs = lookup(*op.getOperand(0), state).meet(limits);
  auto rhs = lookup(*op.getOperand(1), state).meet(limits);
  row["lhs"] = lhs.toString();
  row["rhs"] = rhs.toString();
  if (lhs.isBottom() || rhs.isBottom())
    return Interval::bottom();

  APInt a = wide(*lhs.lowerBound()), b = wide(*lhs.upperBound());
  APInt c = wide(*rhs.lowerBound()), d = wide(*rhs.upperBound());
  APInt lo(128, 0), hi(128, 0);
  switch (op.getOpcode()) {
  case Instruction::Add:
    lo = a + c;
    hi = b + d;
    break;
  case Instruction::Sub:
    lo = a - d;
    hi = b - c;
    break;
  case Instruction::Mul: {
    APInt products[] = {a * c, a * d, b * c, b * d};
    auto extrema = std::minmax_element(std::begin(products), std::end(products),
        [](const APInt &x, const APInt &y) { return x.slt(y); });
    lo = *extrema.first;
    hi = *extrema.second;
    break;
  }
  default:
    return Interval::top();
  }
  row["math_lower"] = decimal(lo);
  row["math_upper"] = decimal(hi);
  bool fits = lo.isSignedIntN(bits) && hi.isSignedIntN(bits);
  if (mode == ReportMode::SignedAddition && op.getOpcode() == Instruction::Add &&
      op.hasNoSignedWrap()) {
    bool outside = hi.slt(wide(*limits.lowerBound())) || lo.sgt(wide(*limits.upperBound()));
    row["signed_limits"] = limits.toString();
    if (fits) {
      row["status"] = "safe";
      row["reason"] = "sum fits signed type";
    } else if (outside) {
      row["status"] = "definite";
      row["reason"] = "entire sum range outside signed type";
    } else {
      row["status"] = "possible";
      row["reason"] = "sum range crosses signed type limit";
    }
  }
  if (!fits)
    return Interval::top();
  return Interval::closed(lo.getSExtValue(), hi.getSExtValue());
}

Interval castRange(const CastInst &op, unsigned bits, const State &state) {
  auto *source = dyn_cast<IntegerType>(op.getSrcTy());
  if (!source || source->getBitWidth() > 64)
    return Interval::top();
  unsigned from = source->getBitWidth();
  Interval input = lookup(*op.getOperand(0), state).meet(typeRange(from));
  if (input.isBottom() || op.getOpcode() == Instruction::SExt)
    return input;
  if (op.getOpcode() == Instruction::ZExt) {
    int64_t lo = *input.lowerBound(), hi = *input.upperBound();
    // Zero extension reinterprets negative source patterns as unsigned.
    if (lo >= 0)
      return input;
    if (hi < 0)
      return Interval::closed(APInt(from, lo).getZExtValue(), APInt(from, hi).getZExtValue());
    return Interval::closed(0, APInt::getMaxValue(from).getZExtValue());
  }
  if (op.getOpcode() == Instruction::Trunc) {
    if (input.isSubsetOf(typeRange(bits)))
      return input;
    if (input.isSingleton())
      return Interval::constant(APInt(bits, *input.lowerBound()).getSExtValue());
  }
  return Interval::top();
}

Interval evaluateInstruction(
    const Instruction &Inst,
    const State &In
) {
    auto *Ty = dyn_cast<IntegerType>(Inst.getType());

    if (!Ty)
        return Interval::top();

    unsigned Bits = Ty->getBitWidth();

    if (Bits > 64)
        return Interval::top();

    if (const auto *BinOp =
            dyn_cast<BinaryOperator>(&Inst)) {

        json::Object Row;

        return arithmetic(
            *BinOp,
            In,
            Row,
            ReportMode::Ranges
        );
    }

    if (const auto *Cast =
            dyn_cast<CastInst>(&Inst)) {

        return castRange(*Cast, Bits, In);
    }

    return Interval::top();
}


}