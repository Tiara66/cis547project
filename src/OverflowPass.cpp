#include "OverflowPass.h"
#include "IntervalCFG.h"
#include "llvm/IR/DebugInfoMetadata.h"
#include "llvm/IR/IntrinsicInst.h"
#include "llvm/Support/raw_ostream.h"

using namespace llvm;
namespace interval {
namespace {
void emit(const Instruction &inst, StringRef kind, json::Object row) {
  auto loc = inst.getDebugLoc();
  row["file"] = loc ? loc->getFilename().str() : "";
  row["line"] = int64_t(loc ? loc.getLine() : 0);
  row["column"] = int64_t(loc ? loc.getCol() : 0);
  row["function"] = inst.getFunction()->getName();
  row["bug_class"] = kind;
  outs() << formatv("{0}\n", json::Value(std::move(row)));
}
}

PreservedAnalyses OverflowPass::run(Function &f, FunctionAnalysisManager &) {
  if (f.isDeclaration())
    return PreservedAnalyses::all();
  IntervalCFG cfg;
  cfg.run(f, narrowing, refinement, widening);
  for (auto &block : f) {
    auto *entry = cfg.getInState(&block);
    if (!entry || !entry->reachable)
      continue;
    State state = entry->values;
    for (auto &inst : block) {
      if (isa<PHINode>(inst))
        continue; // Entry state already contains incoming PHI ranges.
      unsigned opcode = 0;
      bool unsignedOp = false;
      if (auto *op = dyn_cast<BinaryOperator>(&inst)) {
        if ((op->getOpcode() == Instruction::Add || op->getOpcode() == Instruction::Sub ||
             op->getOpcode() == Instruction::Mul) && op->getType()->isIntegerTy() &&
            op->hasNoSignedWrap())
          opcode = op->getOpcode();
      } else if (auto *call = dyn_cast<IntrinsicInst>(&inst)) {
        switch (call->getIntrinsicID()) {
        case Intrinsic::uadd_with_overflow: opcode = Instruction::Add; break;
        case Intrinsic::usub_with_overflow: opcode = Instruction::Sub; break;
        case Intrinsic::umul_with_overflow: opcode = Instruction::Mul; break;
        default: break;
        }
        unsignedOp = opcode != 0;
      }
      if ((opcode == Instruction::Add || opcode == Instruction::Sub || opcode == Instruction::Mul)
          && inst.getOperand(0)->getType()->isIntegerTy()) {
        const unsigned bits = inst.getOperand(0)->getType()->getIntegerBitWidth();
        json::Object row{{"opcode", Instruction::getOpcodeName(opcode)}, {"bits", int64_t(bits)}};
        if (bits <= 64) {
          checkArithmetic(opcode, bits, lookup(*inst.getOperand(0), state),
                          lookup(*inst.getOperand(1), state), unsignedOp, row);
        } else {
          row["status"] = "unsupported";
          row["reason"] = "integer width exceeds 64 bits";
        }
        emit(inst, unsignedOp ? "unsigned_wraparound" : "signed_overflow", std::move(row));
      }
      if (inst.getType()->isIntegerTy())
        state[&inst] = evaluateInstruction(inst, state);
    }
  }
  outs() << formatv("{0}\n", json::Value(json::Object{
      {"record_type","analysis_stats"}, {"function",f.getName()},
      {"worklist_visits",int64_t(cfg.visits)}, {"narrowing_sweeps",int64_t(cfg.sweeps)}}));
  return PreservedAnalyses::all();
}
}
