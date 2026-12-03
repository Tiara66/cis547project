# Array Bounds Checking and Evaluation

## Implemented behavior

The checker uses LLVM allocation sizes, GEP/bitcast offsets and access widths to
check loads and stores against fixed-size stack-object boundaries. Results are
reported as JSON with source locations.

For acyclic functions, `ArrayRangeAdapter` connects the existing shared interval
analysis to access-point range queries and skips structurally unreachable blocks.
Functions with cycles fall back to constant-only checking until widening is available.
Branch refinement and PHI evaluation are not supported. `array-bounds-constants`
provides the constant-only baseline for comparison.

## Report statuses

| Status | Meaning |
| --- | --- |
| `safe` | The complete access fits within the object for the supplied offset range. |
| `possible` | The range may go out of bounds, or the offset is unknown in a known object. |
| `definite` | Every offset in the supplied range is out of bounds if the access executes. |
| `unsupported` | The target object or allocation/access size cannot be modeled. |

For object size `S`, access width `W` and byte-offset interval `[L,U]`:

- Safe: `L >= 0` and `U + W <= S`.
- Definite violation: `U < 0` or `L + W > S`.
- Other supported ranges: possible violation.

Only `possible` and `definite` count as alerts. `safe` and `unsupported` records
are also printed for inspection. `unsupported` does not mean safe. A GEP that
only computes an address does not itself produce an access report.

## Test directories

All test inputs are under `tests/`, grouped by purpose:

```text
tests/
├── arrays/       # 28 labeled C cases, two diagnostics and their manifest
│   └── ir/       # Array integration IR and report expectations
├── signed_add/   # 10 signed-addition overflow cases and their manifest
├── real/         # SQLite function extracts, harnesses and source attribution
├── cfg/          # Shared CFG component tests
│   └── samples/  # CFG example C/IR inputs
├── interval/     # Shared interval-domain test and straight-line IR example
└── divzero/      # Original Lab 6 divide-by-zero tests and Makefile
```

The default evaluation and witness commands use `tests/arrays/manifest.json`.
The other groups use their explicit commands below. Original divide-by-zero tests
can be run with `make -C tests/divzero` after building `DivZeroPass`.

## Build and test commands

Run these commands from `/project` in the project container.

### Build the checker

```sh
cmake -S . -B build
cmake --build build -j2
```

Expected result: the build succeeds and produces `build/ArrayBoundsPass.so`.
This is the LLVM plugin used by the following tests.

### Run all labeled analysis cases

```sh
python3 scripts/evaluate.py --plugin build/ArrayBoundsPass.so --verify-reports
```

Expected metric output for the current 28 labeled cases:

```json
{
  "array_bounds": {
    "tp": 14,
    "fp": 0,
    "fn": 0,
    "precision": 1.0,
    "recall": 1.0,
    "f1": 1.0
  }
}
```

The checker should find all 14 labeled bugs without warning on the 14 safe
counterparts. Clang diagnostics are saved as `<case>.compile.stderr`; those warnings are not
counted as checker alerts.
These scores describe this small suite, not accuracy on arbitrary C programs.

The script compiles each C file, runs the checker and matches alerts by
`(case, source basename, line, bug_class)`. Multiple alerts at the same site
within a case count once. Case identity prevents an alert in a safe harness from
being matched against a buggy harness that includes the same upstream source line.
`tests/arrays/manifest.json` supplies the expected bug locations; update its line numbers
if a test's access moves. Unexpected unsupported accesses in labeled cases fail
the evaluation instead of silently being counted as safe.

- TP: a correctly matched bug.
- FP: an alert without a matching bug label.
- FN: a bug label without a matching alert.
- Precision: `TP / (TP + FP)`; recall: `TP / (TP + FN)`.
- F1: `2 * TP / (2 * TP + FP + FN)`.

Undefined metrics are JSON `null`. Recorded analysis time includes `opt` startup.

### Validate executable bug witnesses

```sh
python3 scripts/validate_witnesses.py
```

Expected output:

```text
Validated 28 labeled cases with ASan/UBSan
```

This compiles and actually executes each labeled case with AddressSanitizer and
UndefinedBehaviorSanitizer. A generated entry point uses the prototype and witness input in the manifest
(default `int example(int)` and input 1). For variable-index boundaries, inputs
such as 255 or -128 reach the labeled bug. Each buggy case must produce a sanitizer
diagnostic at a labeled source location; each safe case must exit successfully. This checks concrete test executions,
not all possible inputs.

### Inspect a single case

```sh
clang-14 -g -O0 -Xclang -disable-O0-optnone -S -emit-llvm tests/arrays/upper_read_bug.c -o /tmp/case.ll
opt-14 -load-pass-plugin=build/ArrayBoundsPass.so '-passes=function(mem2reg),array-bounds' -disable-output /tmp/case.ll
```

Expected: the report for the array read at line 4 contains these fields
(field order and other fields may vary):

```json
{
  "bug_class": "array_bounds",
  "line": 4,
  "status": "definite",
  "object_bytes": 16,
  "access_bytes": 4,
  "offset_lower": 16,
  "offset_upper": 16
}
```

The read starts at the end of the 16-byte object and tries to read four more bytes.
Running the same commands with `tests/arrays/upper_read_safe.c` should report `safe` for
the line-4 read, with both offsets equal to 12. Additional records may describe
other modeled accesses in the function.

`-g` preserves source locations. `-O0` avoids normal optimization, which can remove
undefined accesses. `mem2reg` exposes eligible scalar values but does not calculate
intervals. The pass reports results without modifying the IR. It also emits `analysis_stats`
records with the engine mode, reachable-block count, cached instruction-state count
and an unavailable (`null`) convergence-iteration count.

## What each C test checks

Each row below represents two files: `<name>_bug.c` and `<name>_safe.c`.
In the original ten pairs, the access marked `CHECK` is at line 4: expected status
`definite` in the buggy file and `safe` in the safe file. New variable-index cases
have their own line numbers and expected statuses in the manifest.

| Name | Problem being tested | Buggy access | Safe access |
| --- | --- | --- | --- |
| `upper_read` | Reading past a four-element array's upper bound | Read `a[4]` | Read `a[3]` |
| `negative_read` | Reading before an array's beginning | Read `a[-1]` | Read `a[0]` |
| `upper_write` | Writing past a four-element array's upper bound | Write `a[4] = 1` | Write `a[3] = 1` |
| `negative_write` | Writing before an array's beginning | Write `a[-1] = 1` | Write `a[0] = 1` |
| `byte_array` | Correct offsets and widths for `char a[4]` | Read `a[4]` | Read `a[3]` |
| `wide_array` | Correct offsets and widths for `long long a[4]` | Read `a[4]` | Read `a[3]` |
| `pointer_offset` | Accumulating offsets after `int *p = a + 2` | Read `p[2]`, equivalent to `a[4]` | Read `p[1]`, equivalent to `a[3]` |
| `nested` | Object size and row stride for `int a[2][3]` | Read `a[2][0]`, beyond the whole object | Read `a[1][0]` |
| `branch` | Finding an access inside `if (flag)` | Read `a[4]` when the branch executes | Read `a[3]` |
| `loop` | Finding an access inside a loop body | Write `a[4] = i` | Write `a[3] = i` |

Four additional pairs exercise inferred variable ranges, not direct constant GEPs:

| Name | Buggy case | Safe case | Expected bug status |
| --- | --- | --- | --- |
| `range_read` | Unsigned-byte input + 256 indexes a 256-byte array | Input alone is in `[0,255]` | `definite` |
| `range_write` | Input + 1 may reach index 256 | Input alone stays within 256 bytes | `possible` |
| `signed_index` | Signed-byte input + 127 may reach -1 | Adding 128 gives `[0,255]` | `possible` |
| `cross_block` | Input * 2 + 1 may reach 511 in a 511-byte array | Input * 2 is in `[0,510]` | `possible` |

These use parameter type ranges, supported casts/arithmetic, and cross-block
propagation. They do not rely on an `if` condition being refined.

The original branch and loop tests use constant array indices. They test access checking
inside those constructs, not branch refinement, widening or narrowing.

Two additional diagnostic cases are analyzed but excluded from precision/recall:

| File | Purpose | Expected status |
| --- | --- | --- |
| `unknown_index.c` | The object `a[4]` is known, but parameter `i` has no useful index restriction for `a[i]`. | `possible`; supported casts may infer the full signed type range |
| `pointer_parameter.c` | Parameter `p` has no recoverable allocation size for `p[0]`. | `unsupported`, with reason `unresolved pointer target` |

Their manifest entries use `supported: false` to exclude them from scored cases;
this is an evaluation label, not a claim that both produce an `unsupported` status.

## Integration regression tests

```sh
python3 scripts/evaluate.py --plugin build/ArrayBoundsPass.so --manifest tests/arrays/ir/array_integration_manifest.json --verify-reports --output results/ir
```

Expected: `{}` followed by `Report expectations: passed`. These IR-only tests
are not included in C benchmark metrics. They preserve real instructions that
Clang might otherwise fold into constants.

| IR function | What is checked |
| --- | --- |
| `range_safe` | Unknown i8 input zero-extended to `[0,255]`, safe for 256 bytes |
| `range_partial` | Same index range, possible violation for 128 bytes |
| `cross_block` | A computed `[3,3]` index propagates into a successor block |
| `unreachable_access` | No record for an access in a structurally unreachable block |
| `one_past_pointer` | No record when a one-past pointer is formed but not dereferenced |
| `wide_access` | An 8-byte read starting at byte 14 exceeds a 16-byte object |
| `overflow_index` | An overflowing calculation does not become a proven-safe index |
| `cycle_fallback` | A loop terminates analysis with `possible`; stats explicitly identify fallback |

`--verify-reports` asserts expected statuses/fields and record counts, including
unscored diagnostic cases. Without it, evaluation measures alerts but does not
assert every detailed report. It does not assert the precision/recall score itself.

## Signed-addition evaluation

```sh
python3 scripts/evaluate.py --plugin build/ArrayBoundsPass.so --manifest tests/signed_add/manifest.json --pipeline 'function(mem2reg),signed-add-overflow' --output results/signed-add
python3 scripts/validate_witnesses.py --manifest tests/signed_add/manifest.json --output results/signed-add/witnesses
```

Expected: `signed_add_overflow` has TP=5, FP=0, FN=0, P/R/F1=1.0; sanitizer validation
reports 10 labeled cases. This reuses the existing signed-addition checker and
extends evaluation; it does not add subtraction/multiplication overflow checking.

| Pair | Boundary being tested |
| --- | --- |
| `add_upper` | `INT_MAX + 1` versus `INT_MAX` |
| `add_lower` | `INT_MIN - 1` versus `INT_MIN` |
| `add_wide` | The 64-bit signed upper boundary |
| `add_range` | An unsigned-byte input contributes `[0,510]`; witness input 255 reaches overflow |
| `add_chain` | A prior addition produces the operand of a second checked addition |

Witness metadata preserves the actual argument and return types (including
`long long`), so harness declarations match the test definitions.

## Two real-function case studies

`tests/real/sqlite_bytes.h` contains SQLite 3.46.0's `sqlite3Get4byte` and
`sqlite3Put4byte`, with the original portable bytewise logic preserved.
`tests/real/SOURCE.json` records the upstream URL, exact downloaded source checksum,
line numbers and adaptations. The code is public domain under its upstream disclaimer.

The four harnesses pass either a valid 4-byte stack buffer or an intentionally
short 3-byte buffer. Short buffers deliberately violate the functions' precondition:
these are caller-misuse demonstrations, not discovered SQLite vulnerabilities.
The functions use `always_inline` solely to expose stack-object identities to this
intraprocedural checker. `#line` preserves upstream locations (`sqlite_util.c`).
The native optimized memcpy/bswap branches and the full SQLite program are not evaluated.

```sh
python3 scripts/evaluate.py --plugin build/ArrayBoundsPass.so --manifest tests/real/manifest.json --verify-reports --output results/real
python3 scripts/validate_witnesses.py --manifest tests/real/manifest.json --output results/real/witnesses
```

Expected: separate harness metrics TP=2, FP=0, FN=0; report expectations pass;
sanitizer validation reports 4 cases. For reads, all four byte accesses share one
upstream line and are matched at line/class granularity. These results are kept
separate from synthetic C benchmark metrics.

## Compare range integration

Run each experiment with the individual commands in the sections above.
Array results use `results/summary.json`; signed-addition, IR and real-function
results use their respective output directories. Run the constant baseline with
the command below and compare its summary against the integrated array results.

Expected comparison on the 28 labeled array cases:

| Mode | TP | FP | FN | Precision | Recall | F1 |
| --- | --- | --- | --- | --- | --- | --- |
| Constant-only baseline | 14 | 4 | 0 | 0.7778 | 1.0 | 0.875 |
| Shared interval integration | 14 | 0 | 0 | 1.0 | 1.0 | 1.0 |

The four removed false alarms are safe variable-index cases. This is a comparison
of range integration against the actual constant-only pass, not an ablation of
narrowing or branch refinement. Those algorithms are not present yet, so their
ablations cannot be claimed. Likewise, CFG convergence iteration counts remain
JSON `null`; reachable-block and instruction-state counts are not iteration counts.

To run only the baseline:

```sh
python3 scripts/evaluate.py --plugin build/ArrayBoundsPass.so --pipeline 'function(mem2reg),array-bounds-constants' --variant constants --output results/constants
```

The existing shared-domain/CFG tests remain available with:

```sh
ctest --test-dir build --output-on-failure
```

Expected: 3 tests pass. These are the existing component tests; accuracy is measured
by the labeled benchmark commands above.

## Generated results

| Path | Contents |
| --- | --- |
| `results/summary.json` | Metrics, false positives/negatives, per-case times and excluded cases |
| `results/<case>.ll` | LLVM IR compiled from the C input |
| `results/<case>.jsonl` | Checker reports, one JSON object per line |
| `results/<case>.stderr` | Diagnostics from running `opt` |
| `results/<case>.compile.stderr` | Clang warnings/errors |
| `results/witnesses/summary.json` | Per-case sanitizer validation outcomes |
| `results/witnesses/<case>.log` | Sanitizer execution diagnostics |

Scripts create these directories automatically. Re-running overwrites files at the
same paths. Use `--output <directory>` to preserve a separate run. Generated results
and build files are ignored by Git.

## Implemented components

| Component | Responsibility |
| --- | --- |
| Array object modeling | Recovers fixed-size stack objects and tracks byte offsets through GEP and bitcast instructions. |
| Bounds checking | Checks the full width of each load/store against object boundaries and classifies the access as safe, possible, definite or unsupported. |
| Interval integration | Connects shared CFG/transfer results to access-point range queries, skips structurally unreachable blocks and uses constant-only fallback for cyclic functions. |
| Pass registration | Exposes the integrated array checker and constant-only baseline through LLVM's pass interface, alongside the existing interval/overflow passes. |
| Source-location reporting | Emits JSON records with the source location, access status, object size and available offset bounds. |
| Evaluation automation | Compiles test inputs, runs the analyzer, verifies expected reports and calculates per-class precision, recall, F1 and analysis time. |
| Sanitizer validation | Generates typed harnesses with specified inputs and checks runtime diagnostics against labeled bug locations. |
| Test development | Adds variable-index cases, IR integration checks, a chained-addition pair and SQLite buffer-access harnesses. |

## Current coverage

The checker models fixed-size stack objects, directly resolvable GEP/bitcast chains
and ordinary load/store accesses, using signed 64-bit offset ranges. It reuses shared interval propagation for acyclic functions. It does not add
PHI semantics, branch refinement, widening/narrowing or overflow-checker algorithms.
Cyclic functions use a constant-only fallback until shared loop analysis is available. Unknown offsets in known objects produce conservative possible alerts.

Heap/global objects, pointer targets selected through loads/PHIs/selects, VLAs,
interprocedural memory effects and atomic RMW are not modeled. Memory intrinsics
such as `memcpy`/`memset` are not checked or reported as unsupported accesses.
The absence of an alert for those operations is not a safety result.

Checks apply to the whole allocation. For example, `a[0][3]` in `int a[2][3]`
violates an inner row boundary but is not detected if its access stays inside the
outer object. Illegal pointer arithmetic before an access is not fully checked.

## Interval domain foundation

`include/Interval.h` and `src/Interval.cpp` provide an LLVM-independent interval
domain in namespace `interval`. CMake builds it as the `IntervalDomain` library.
This foundation is now connected to the registered array-bounds pass through
`ArrayRangeAdapter`, which reads shared CFG/transfer results for acyclic functions.

An interval denotes a convex set of mathematical integers with inclusive bounds:

| API | Meaning |
| --- | --- |
| `Interval::bottom()` or `Interval{}` | Empty set / unreachable state |
| `Interval::top()` | All integers / unknown value |
| `Interval::constant(3)` | Singleton `[3, 3]` |
| `Interval::closed(1, 5)` | Finite interval `[1, 5]` |
| `Interval::fromBounds(0, std::nullopt)` | `[0, +inf]` |
| `Interval::fromBounds(std::nullopt, 5)` | `[-inf, 5]` |
| `x.contains(v)` | Whether integer `v` belongs to `x` |
| `x.isSubsetOf(y)` | Whether every value in `x` belongs to `y` |
| `x.join(y)` | Smallest interval containing both inputs |
| `x.meet(y)` | Intersection, or bottom when disjoint |
| `x.toString()` / `stream << x` | Debug output |

Reversed finite bounds normalize to bottom. Bottom and top are distinct: a
default-constructed value is unreachable, while an unknown parameter needs top.
Join includes gaps: `[1, 3]` joined with `[5, 7]` gives `[1, 7]`.

Finite endpoints use `int64_t`, while absent endpoints explicitly denote
infinity. `[INT64_MIN, INT64_MAX]` is therefore bounded and is not top. Check
`isBottom()` before interpreting endpoint getters: bottom has no endpoints.
`isBounded()` is true only for nonempty intervals with two finite endpoints.
The separate interval-ranges pass below performs signed arithmetic propagation. Widening/narrowing and CFG
propagation are also not implemented by this module.

For integration with `bounds::RangeQuery`, a bounded interval supplies
its two endpoints as `bounds::Range`. Top and one-sided unbounded intervals
must conservatively produce `std::nullopt` with the current bounds interface.
Unreachable states must be handled through the reachability predicate; do not
interpret bottom as a safe range. This module does not change that interface.

### Run interval-domain tests

After the usual CMake configure and build commands, run:

```sh
ctest --test-dir build --output-on-failure
```

The `interval_domain` test checks concrete-set behavior on small finite ranges,
lattice laws, unknown/unreachable states, unbounded intervals, extreme endpoints,
and debug output. Checks remain enabled in Release builds. The library itself
has no LLVM dependency, so its tests can also be built on their own with a C++17
compiler:

```sh
c++ -std=c++17 -Wall -Wextra -Werror -Iinclude src/Interval.cpp tests/interval/interval_domain_test.cpp -o /tmp/interval_domain_test
/tmp/interval_domain_test
```

## Straight-line integer ranges

Run the example from the repository root after building:

```sh
opt-14 -load-pass-plugin=build/ArrayBoundsPass.so -passes=interval-ranges -disable-output tests/interval/interval_straight_line.ll
```

For C inputs use the existing Clang flags above and the pipeline
`function(mem2reg),interval-ranges` to promote eligible local variables to SSA.
The pass visits single-block functions in instruction order. Each JSON line names
the SSA value, operation, bit width and propagated result. For add, sub and mul,
the line also shows both input ranges and the mathematical result endpoints as
decimal strings. The example goes from [0, 255] to [2, 257], then [-252, 3]
and finally [-6, 504].

The trace uses signed interpretations of scalar integers of 1–64 bits. Unknown
operands can use the full range of their type. Endpoints are calculated in 128
bits. If a mathematical result can exceed the signed destination range, the
next instruction receives top. This is a value-range trace, independent of bug
reporting and source signedness. It handles sign extension, zero extension and
simple truncations. Other integer instructions produce top, including unmodeled
loads. Multi-block functions produce a skip record.

## Integer overflow on the CFG

Build the LLVM 14 plugin as above. Run all three variants on the same labeled C
inputs from the repository root:

```sh
for pass in integer-overflow integer-overflow-no-narrowing integer-overflow-no-refinement; do
  python3 scripts/evaluate.py --plugin build/ArrayBoundsPass.so --unsigned-ir \
    --pipeline "function(mem2reg),$pass" --manifest tests/overflow/manifest.json \
    --variant "$pass" --output "results/$pass"
done
python3 scripts/validate_witnesses.py --manifest tests/overflow/manifest.json \
  --output results/overflow-witnesses
```

The pass checks reachable scalar add/sub/mul sites up to 64 bits after the CFG
reaches a fixpoint. Signed operations use the Clang signed no-wrap contract.
For the C benchmarks, --unsigned-ir asks Clang to preserve unsigned arithmetic
as explicit overflow intrinsics using its unsigned-overflow sanitizer lowering.
The pass compares static operand ranges and mathematical endpoints; runtime
diagnostics are used separately for witness validation. Untagged arithmetic
in arbitrary IR has ambiguous signedness and falls outside this check.
Wrapped results propagate as unknown. LLVM optimizations or C integer promotions
can change which operations are present and their widths.

Both endpoints and type limits appear in each report. Manifest entries can mark
intentional_wrap_lines: the operation is still reported, but its wrap is
excluded from predicted bug sites. Missing or spurious alerts at other sites are
scored normally. Hand-written examples cover signed lower bounds, 32/64-bit
products, guarded multiplication, loop exits, unsigned add/sub/mul and an
intentional counter rollover. Full-mode report_checks can also be checked with
--verify-reports. Each summary.json contains per-class metrics, opt runtime,
worklist block visits and attempted narrowing sweeps per function.
