# CFG Interval Propagation

## Implemented behavior

This branch extends the CFG/dataflow ideas from Lab 6 to propagate Yini's interval abstract values between LLVM basic blocks. It currently:

1. Represents a program point with a `BlockState` object containing a reachability flag and a mapping from LLVM `Value*` to `interval::Interval`.
2. Computes basic-block IN states by joining the OUT states of all predecessors of current instruction.
3. Processes integer-producing instructions within each reachable block using shared interval transfer functions for arithmetic and supported casts.
4. Propagates changed OUT states to successor blocks through a worklist.
5. Exposes IN and OUT states for inspection with `getInState()` and `getOutState()`.

This is **basic-block CFG propagation**, not yet branch-sensitive interval analysis. All structurally reachable successors of a conditional branch are currently considered reachable.

## Analysis architecture

The implementation uses LLVM 14 and shares the `interval::Interval` domain with Yini's analysis.

- **Abstract state:** `State = llvm::DenseMap<const llvm::Value*, Interval>`. Each entry records an inferred interval for an LLVM SSA value.
- **Reachability:** `BlockState` stores `bool reachable` separately from the value map. An empty map can still describe a reachable block.
- **Unknown values:** A missing value-map entry is interpreted as `Interval::top()` (unknown), not as zero or bottom.
- **Unreachable blocks:** A block state with `reachable == false` contributes no feasible information when joined.
- **Interval operations:** `Interval::join()`, `Interval::top()`, `Interval::bottom()`, and interval arithmetic rely on the imported interval implementation rather than a second domain implementation.

For a basic block `B`, the intended dataflow equations are:

```text
IN[B]  = join(OUT[P] for each predecessor P of B)
OUT[B] = transferBlock(B, IN[B])
```

The entry block is initialized as reachable; other blocks begin unreachable. The worklist starts at the entry block, and successors are scheduled when a block's OUT state changes. The current transfer loop begins from the complete incoming state and evaluates supported integer instructions sequentially.

### State-level join and equality

`joinState()` and `equalState()` operate on whole `BlockState` objects:

```text
State A: x -> [1, 5]
State B: x -> [3, 10]
Joined:  x -> [1, 10]
```

The implementation treats an omitted value as top, so merging a known value with a reachable state that omits it yields top. Explicit top entries can be omitted for a more compact state. `equalState()` compares semantic state equality rather than just the number of map entries.

## Shared instruction evaluation

The project refactors Yini's straight-line arithmetic helpers into a reusable `IntervalTransfer` library.

- `lookup()` resolves integer constants or an existing abstract interval, defaulting to top for unknown values.
- `arithmetic()` evaluates supported LLVM `add`, `sub`, and `mul` operations using the original mathematical-bound calculations.
- `castRange()` handles supported integer casts according to the original implementation.
- `evaluateInstruction()` selects arithmetic or cast evaluation for an integer-producing instruction; unsupported instructions conservatively return top.

`StraightLineRanges.cpp` now calls the shared arithmetic and cast functions so that both the straight-line analyzer and CFG engine can use the same semantics. The original signed-addition diagnostic functionality remains in the shared arithmetic helper; the CFG engine does **not** yet emit signed-overflow reports.

For supported arithmetic, values that may overflow the signed result type are conservatively propagated as top, following Yini's current transfer semantics.

## Build and test commands

Run from the repository root inside the CIS 5470 LLVM 14 development container (`/CIS5470Project`):

```bash
cmake -S . -B build
cmake --build build -j2
ctest --test-dir build --output-on-failure
```

The current CMake configuration retains the original `DivZeroPass` and builds the shared `IntervalDomain` and `IntervalTransfer` libraries alongside the CFG test executables.

To run the tests directly:

```bash
./build/cfg_state_test
./build/cfg_worklist_test
```

### Verified test results

The latest reported CTest run passed both registered CFG tests:

```text
Start 1: cfg_state
1/2 Test #1: cfg_state ......................... Passed
Start 2: cfg_worklist
2/2 Test #2: cfg_worklist ...................... Passed

100% tests passed, 0 tests failed out of 2
```

The reported direct `cfg_worklist_test` output after integrating instruction evaluation was:

```text
PASS: block entry is reachable
PASS: block then is reachable
PASS: block else is reachable
PASS: block merge is reachable
PASS: x = [8,8] propagated to next block
PASS: y = [10,10] calculated correctly
CFG worklist tests passed
```

These are **unit-test results**, not precision/recall measurements for a bug checker.

## What each CFG test checks

| Test | Coverage | Expected result |
| --- | --- | --- |
| `cfg_state_test.cpp` | Joining two reachable states | `[1,5]` joined with `[3,10]` becomes `[1,10]` |
| `cfg_worklist_test.cpp`: `branch_test` | Worklist propagation across a diamond-shaped CFG | `entry`, `then`, `else`, and `merge` all become reachable |
| `cfg_worklist_test.cpp`: `arithmetic_test` | Arithmetic evaluation and propagation across two blocks | `%x = 5 + 3` yields `[8,8]`; `%y = %x + 2` yields `[10,10]` |

The arithmetic test uses the following structure:

```llvm
define i32 @arithmetic_test() {
entry:
    %x = add nsw i32 5, 3
    br label %next
next:
    %y = add nsw i32 %x, 2
    ret i32 %y
}
```

At the end of `entry`, the abstract state contains `%x -> [8,8]`. At the beginning of `next`, `%x -> [8,8]` is preserved, and the OUT state of `next` includes `%y -> [10,10]`. This exercises both instruction transfer and inter-block state propagation.

## Implementation files and lab reuse

| File | Purpose |
| --- | --- |
| `include/IntervalCFG.h` | Defines `BlockState`, state join/equality declarations, and the CFG analysis interface |
| `src/IntervalCFG.cpp` | Implements state merging/comparison, IN/OUT queries, and the basic-block worklist |
| `include/IntervalTransfer.h` | Declares shared instruction and arithmetic-evaluation functions |
| `src/IntervalTransfer.cpp` | Houses the arithmetic/cast logic extracted from Yini's straight-line analyzer and the common instruction dispatcher |
| `include/Interval.h`, `src/Interval.cpp` | Yini's interval domain, reused without a separate interval implementation |
| `include/StraightLineRanges.h`, `src/StraightLineRanges.cpp` | Yini's original straight-line pass, refactored to use the shared transfer functions |
| `tests/cfg/cfg_state_test.cpp` | Abstract-state join unit test |
| `tests/cfg/cfg_worklist_test.cpp` | CFG reachability and two-block interval-propagation tests |
| `CMakeLists.txt` | Builds the interval libraries, test targets, and existing Lab 6 pass |

The original Lab 6 `ChaoticIteration.cpp` provided the conceptual basis for predecessor/successor traversal, IN/OUT state maps, iterative worklist scheduling, and fixed-point checking. The new component uses `interval::Interval` instead of the older zero/nonzero `Domain` and separates block reachability from abstract values.

## Current limitations

- **No PHI evaluation yet.** An integer PHI currently falls through to top, so a merge such as `[5,5]` from one predecessor and `[10,10]` from another has not yet been demonstrated as `[5,10]` for the PHI result. PHI operands need predecessor-specific evaluation.
- **No branch-specific refinement.** The engine does not intersect intervals with true/false branch conditions; both edges are conservatively considered reachable.
- **No widening or narrowing.** Simple tests have passed, but convergence and efficiency on arbitrary loops are not established. The worklist should not be considered ready for general loops.
- **Limited instruction semantics.** Arithmetic and supported integer casts are evaluated; unsupported integer instructions and unmodeled loads yield top.
- **No direct bug reports from this component.** Integer-overflow reporting belongs to Yini's checker, and array-bounds reporting belongs to Tianyun's checker. The CFG engine currently supplies propagated range information only.
- **No full team integration yet.** The CFG engine has not been connected to the registered signed-overflow or array-bounds passes. In particular, Tianyun's variable-offset and reachability queries are not yet supplied from this CFG analysis.
- **Limited evaluation.** Current evidence consists of two passing CFG unit tests and a direct arithmetic-propagation test output, not an extensive CFG benchmark or bug-detection accuracy measurements.

## Next milestones

1. Add a branching interval test with different values along each path and implement predecessor-aware PHI evaluation, expecting `[5,10]` at the merge.
2. Test state joining within the worklist, including unreachable predecessors and missing/top values.
3. Add branch-specific interval refinement for supported `icmp` conditions.
4. Implement loop-header widening and bounded narrowing; add loop convergence and precision tests.
5. Expose instruction-level intervals/reachability to the signed-overflow and array-bounds checkers, including variable GEP offsets.
6. Run integrated benchmarks and ablation experiments for branch refinement and narrowing.

## TA check-in summary

**Completed:** A basic-block CFG worklist, abstract-state join/equality, reachability propagation, shared interval transfer library, and a passing two-block arithmetic propagation example.

**Demonstration:** Run `./build/cfg_worklist_test` and show the propagation assertions and the CFG worklist source.

**Remaining integration work:** PHI evaluation, richer CFG tests, branch refinement, widening/narrowing, checker queries, and combined evaluation. These are planned for the final project rather than claimed as completed at check-in.
