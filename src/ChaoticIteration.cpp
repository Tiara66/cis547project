#include "DivZeroAnalysis.h"
#include "Utils.h"

namespace dataflow {

/**
 * @brief Get the Predecessors of a given instruction in the control-flow graph.
 *
 * @param Inst The instruction to get the predecessors of.
 * @return Vector of all predecessors of Inst.
 */
std::vector<Instruction *> getPredecessors(Instruction *Inst) {
  std::vector<Instruction *> Ret;
  auto Block = Inst->getParent();
  for (auto Iter = Block->rbegin(), End = Block->rend(); Iter != End; ++Iter) {
    if (&(*Iter) == Inst) {
      ++Iter;
      if (Iter != End) {
        Ret.push_back(&(*Iter));
        return Ret;
      }
      for (auto Pre = pred_begin(Block), BE = pred_end(Block); Pre != BE; ++Pre) {
        Ret.push_back(&(*((*Pre)->rbegin())));
      }
      return Ret;
    }
  }
  return Ret;
}

/**
 * @brief Get the successors of a given instruction in the control-flow graph.
 *
 * @param Inst The instruction to get the successors of.
 * @return Vector of all successors of Inst.
 */
std::vector<Instruction *> getSuccessors(Instruction *Inst) {
  std::vector<Instruction *> Ret;
  auto Block = Inst->getParent();
  for (auto Iter = Block->begin(), End = Block->end(); Iter != End; ++Iter) {
    if (&(*Iter) == Inst) {
      ++Iter;
      if (Iter != End) {
        Ret.push_back(&(*Iter));
        return Ret;
      }
      for (auto Succ = succ_begin(Block), BS = succ_end(Block); Succ != BS; ++Succ) {
        Ret.push_back(&(*((*Succ)->begin())));
      }
      return Ret;
    }
  }
  return Ret;
}

/**
 * @brief Joins two Memory objects (Mem1 and Mem2), accounting for Domain
 * values.
 *
 * @param Mem1 First memory.
 * @param Mem2 Second memory.
 * @return The joined memory.
 */
Memory *join(Memory *Mem1, Memory *Mem2) {
  /**
   * TODO: Write your code that joins two memories.
   *
   * If some instruction with domain D is either in Mem1 or Mem2, but not in
   *   both, add it with domain D to the Result.
   * If some instruction is present in Mem1 with domain D1 and in Mem2 with
   *   domain D2, then Domain::join D1 and D2 to find the new domain D,
   *   and add instruction I with domain D to the Result.
   */
  Memory *Result = new Memory;

  for (auto &Entry : *Mem1) {
    (*Result)[Entry.first] = new Domain(Entry.second->Value);
  }

  for (auto &Entry : *Mem2) {
    auto It = Result->find(Entry.first);
    if (It != Result->end()) {
      Domain *Joined = Domain::join(It->second, Entry.second);
      delete It->second;
      It->second = Joined;
    } else {
      (*Result)[Entry.first] = new Domain(Entry.second->Value);
    }
  }

  return Result;
}

static bool isBlockEntry(Instruction *Inst) {
  return Inst == &Inst->getParent()->front();
}

void DivZeroAnalysis::flowIn(Instruction *Inst, Memory *InMem) {
  /**
   * TODO: Write your code to implement flowIn.
   *
   * For each predecessor Pred of instruction Inst, do the following:
   *   + Get the Out Memory of Pred using OutMap.
   *   + Join the Out Memory with InMem.
   */
  if (isBlockEntry(Inst)) {
    errs() << "CFG entry: ";
    Inst->getParent()->printAsOperand(errs(), false);
    errs() << "\n";

    for (auto *Pred : getPredecessors(Inst)) {
      errs() << "  predecessor: ";
      Pred->getParent()->printAsOperand(errs(), false);
      errs() << "\n";
    }
  }
  
  for (auto *Pred : getPredecessors(Inst)) {
    Memory *Joined = join(InMem, OutMap[Pred]);
    for (auto &Entry : *InMem) {
      delete Entry.second;
    }
    *InMem = std::move(*Joined);
    delete Joined;
  }
}

/**
 * @brief This function returns true if the two memories Mem1 and Mem2 are
 * equal.
 *
 * @param Mem1 First memory
 * @param Mem2 Second memory
 * @return true if the two memories are equal, false otherwise.
 */
bool equal(Memory *Mem1, Memory *Mem2) {
  /**
   * TODO: Write your code to implement check for equality of two memories.
   *
   * If any instruction I is present in one of Mem1 or Mem2,
   *   but not in both and the Domain of I is not UnInit, the memories are
   *   unequal.
   * If any instruction I is present in Mem1 with domain D1 and in Mem2
   *   with domain D2, if D1 and D2 are unequal, then the memories are unequal.
   */
  for (auto &Entry : *Mem1) {

    auto It = Mem2->find(Entry.first);
    if (It == Mem2->end()) {
      if (Entry.second->Value!=Domain::Uninit)
        return false;
    } else {
      if (!Domain::equal(*Entry.second, *It->second))
        return false;
    }
  }

  for (auto &Entry : *Mem2) {
    if (Mem1->find(Entry.first)==Mem1->end()) {
      if (Entry.second->Value!=Domain::Uninit)
        return false;
    }
  }

  return true;
}

void DivZeroAnalysis::flowOut(
    Instruction *Inst, Memory *Pre, Memory *Post, SetVector<Instruction *> &WorkSet) {
  /**
   * TODO: Write your code to implement flowOut.
   *
   * For each given instruction, merge abstract domain from pre-transfer memory
   * and post-transfer memory, and update the OutMap.
   * If the OutMap changed then also update the WorkSet.
   */

  Memory *NewOut = join(Pre, Post);

  if (!equal(OutMap[Inst], NewOut)) {
    for (auto &Entry : *OutMap[Inst]) {
      delete Entry.second;
    }
    delete OutMap[Inst];
    OutMap[Inst] = NewOut;
    for (auto *Succ : getSuccessors(Inst)) {
      WorkSet.insert(Succ);
    }
  } else {
    for (auto &Entry : *NewOut) {
      delete Entry.second;
    }
    delete NewOut;
  }
}

void DivZeroAnalysis::doAnalysis(Function &F) {
  SetVector<Instruction *> WorkSet;
  /**
   * TODO: Write your code to implement the chaotic iteration algorithm
   * for the analysis.
   *
   * Initialize the WorkSet with all the instructions in the function.
   *
   * While the WorkSet is not empty:
   * - Pop an instruction from the WorkSet.
   * - Construct it's Incoming Memory using flowIn.
   * - Evaluate the instruction using transfer and create the OutMemory.
   * - Use flowOut along with the previous Out memory and the current Out
   *   memory, to check if there is a difference between the two to update the
   *   OutMap and add all successors to WorkSet.
   */

  for (inst_iterator Iter = inst_begin(F), End = inst_end(F);
       Iter != End; ++Iter) {
    WorkSet.insert(&(*Iter));
  }

  while (!WorkSet.empty()) {
    Instruction *Inst = WorkSet.pop_back_val();

    Memory *InMem = new Memory;
    flowIn(Inst, InMem);

    for (auto &Entry : *InMap[Inst]) {
      delete Entry.second;
    }
    delete InMap[Inst];
    InMap[Inst] = InMem;

    Memory *Post = new Memory;
    transfer(Inst, InMem, *Post);

    flowOut(Inst, InMem, Post, WorkSet);

    for (auto &Entry : *Post) {
      delete Entry.second;
    }
    delete Post;
  }
}

}  // namespace dataflow
