#include "StraightLineRanges.h"
#include "IntervalTransfer.h"

#include "llvm/IR/DebugInfoMetadata.h"
#include "llvm/IR/Instructions.h"
#include "llvm/Support/JSON.h"
#include "llvm/Support/raw_ostream.h"

using namespace llvm;

namespace interval {
namespace {

std::string operandName(const Value &value) {
  std::string text;
  raw_string_ostream out(text);
  value.printAsOperand(out, false);
  return out.str();
}

} // namespace

PreservedAnalyses StraightLineRangesPass::run(Function &f, FunctionAnalysisManager &) {
  if (f.isDeclaration())
    return PreservedAnalyses::all();
  if (f.size() != 1) {
    json::Object row{{"function", f.getName()}, {"status", "skipped"},
                     {"reason", "multiple basic blocks"}};
    if (mode == ReportMode::SignedAddition) {
      const auto *sp = f.getSubprogram();
      row["bug_class"] = "signed_add_overflow";
      row["file"] = sp ? sp->getFilename().str() : "";
      row["line"] = int64_t(sp ? sp->getLine() : 0);
      row["status"] = "unsupported";
    }
    outs() << formatv("{0}\n", json::Value(std::move(row)));
    return PreservedAnalyses::all();
  }
  State state;
  for (const Instruction &inst : f.getEntryBlock()) {
    auto *type = dyn_cast<IntegerType>(inst.getType());
    if (!type)
      continue;
    unsigned bits = type->getBitWidth();
    Interval result = Interval::top();
    json::Object row{{"function", f.getName()}, {"value", operandName(inst)},
                     {"opcode", inst.getOpcodeName()}, {"bits", int64_t(bits)}};
    if (bits <= 64) {
      if (const auto *binary = dyn_cast<BinaryOperator>(&inst))
        result = arithmetic(*binary, state, row, mode);
      else if (const auto *cast = dyn_cast<CastInst>(&inst))
        result = castRange(*cast, bits, state);
    }
    state[&inst] = result;
    if (mode == ReportMode::SignedAddition) {
      if (inst.getOpcode() != Instruction::Add)
        continue;
      auto loc = inst.getDebugLoc();
      row["file"] = loc ? loc->getFilename().str() : "";
      row["line"] = int64_t(loc ? loc.getLine() : 0);
      row["column"] = int64_t(loc ? loc.getCol() : 0);
      row["bug_class"] = "signed_add_overflow";
      if (!cast<BinaryOperator>(inst).hasNoSignedWrap() || bits > 64) {
        row["status"] = "unsupported";
        row["reason"] = bits > 64 ? "width exceeds 64 bits" : "no signed no-wrap contract";
      }
    }
    row["result"] = result.toString();
    outs() << formatv("{0}\n", json::Value(std::move(row)));
  }
  return PreservedAnalyses::all();
}
} // namespace interval
