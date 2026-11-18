# Array Bounds Checking and Evaluation

## Implemented behavior

The checker finds memory accesses that may extend beyond a fixed-size stack object.
It reads LLVM IR and:

1. Recovers object sizes from `alloca` instructions.
2. Follows directly resolvable GEP and bitcast pointer chains to calculate byte offsets.
3. Uses LLVM `DataLayout` for element sizes, layout and access widths.
4. Checks actual `load` and `store` instructions against the object's boundaries.
5. Reports the source file, line, column, bug class and access status as JSON.

For example, with 4-byte integers, `int a[4]` occupies 16 bytes. Reading `a[3]`
starts at byte 12 and reads 4 bytes, so it fits. Reading `a[4]` starts at byte 16
and extends past the object. Pointer offsets are accumulated: if `p = a + 2`,
then `p[2]` refers to `a[4]`.

The checker accepts an interval query for variable offsets and a reachability query
through `include/ArrayBounds.h`. The current registered pass supplies constant
ranges only; unknown variable offsets are handled conservatively.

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
python3 scripts/evaluate.py --plugin build/ArrayBoundsPass.so
```

Expected metric output for the current 20 labeled cases:

```json
{
  "array_bounds": {
    "tp": 10,
    "fp": 0,
    "fn": 0,
    "precision": 1.0,
    "recall": 1.0,
    "f1": 1.0
  }
}
```

The checker should find all 10 labeled bugs without warning on the 10 safe
counterparts. Clang may also print array-bounds warnings while compiling the
intentionally buggy cases; those warnings are not counted as checker alerts.
These scores describe this small suite, not accuracy on arbitrary C programs.

The script compiles each C file, runs the checker and matches alerts by
`(source basename, line, bug_class)`. Multiple alerts at the same site count once.
`tests/manifest.json` supplies the expected bug locations; update its line numbers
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
Validated 20 labeled cases with ASan/UBSan
```

This compiles and actually executes each labeled case with AddressSanitizer and
UndefinedBehaviorSanitizer. A generated entry point calls `example(1)`, taking the
conditional-access branch. Each buggy case must trigger a sanitizer diagnostic;
each safe case must exit successfully. This checks concrete test executions,
not all possible inputs.

### Inspect a single case

```sh
clang-14 -g -O0 -Xclang -disable-O0-optnone -S -emit-llvm tests/upper_read_bug.c -o /tmp/case.ll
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
Running the same commands with `tests/upper_read_safe.c` should report `safe` for
the line-4 read, with both offsets equal to 12. Additional records may describe
other modeled accesses in the function.

`-g` preserves source locations. `-O0` avoids normal optimization, which can remove
undefined accesses. `mem2reg` exposes eligible scalar values but does not calculate
intervals. The pass reports results without modifying the IR.

## What each C test checks

Each row below represents two files: `<name>_bug.c` and `<name>_safe.c`.
The array access marked `CHECK` is at line 4. Its expected checker status is
`definite` in the buggy file and `safe` in the safe file.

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

The branch and loop tests use constant array indices. They test access checking
inside those constructs, not branch refinement, widening or narrowing.

Two additional diagnostic cases are analyzed but excluded from precision/recall:

| File | Purpose | Expected status |
| --- | --- | --- |
| `unknown_index.c` | The object `a[4]` is known, but parameter `i` has no known range for `a[i]`. | `possible`, with reason `unknown offset` |
| `pointer_parameter.c` | Parameter `p` has no recoverable allocation size for `p[0]`. | `unsupported`, with reason `unresolved pointer target` |

Their manifest entries use `supported: false` to exclude them from scored cases;
this is an evaluation label, not a claim that both produce an `unsupported` status.

## Generated results

| Path | Contents |
| --- | --- |
| `results/summary.json` | Metrics, false positives/negatives, per-case times and excluded cases |
| `results/<case>.ll` | LLVM IR compiled from the C input |
| `results/<case>.jsonl` | Checker reports, one JSON object per line |
| `results/<case>.stderr` | Diagnostics from running `opt` |
| `results/witnesses/summary.json` | Per-case sanitizer validation outcomes |
| `results/witnesses/<case>.log` | Sanitizer execution diagnostics |

Scripts create these directories automatically. Re-running overwrites files at the
same paths. Use `--output <directory>` to preserve a separate run. Generated results
and build files are ignored by Git.

## Implementation files and lab reuse

| File | Implemented work |
| --- | --- |
| `include/ArrayBounds.h` | Offset-range and reachability query interfaces |
| `src/ArrayBounds.cpp` | Stack-object recovery, GEP/bitcast offset tracking, full-width memory-access checks and source-location JSON reporting |
| `src/Register.cpp` | Plugin registration and constant-only query adapter |
| `scripts/evaluate.py` | Compilation, analyzer execution, label matching, metrics and timing |
| `scripts/validate_witnesses.py` | Sanitizer execution and evidence collection |

Instruction traversal and DebugLoc reporting follow Lab 2's
`src/StaticAnalysisPass.cpp`. Plugin registration follows Lab 6's
`src/DivZeroAnalysis.cpp`. Lab 7's load/store modeling was reviewed, but its
zero/nonzero transfer implementation was not copied. GEP layout and type sizing
reuse LLVM's `collectOffset` and `DataLayout` directly.

## Current coverage

The checker models fixed-size stack objects, directly resolvable GEP/bitcast chains
and ordinary load/store accesses, using signed 64-bit offset ranges. It does not
implement interval propagation, branch refinement, widening/narrowing or overflow
checking. Unknown offsets in known objects produce conservative possible alerts.

Heap/global objects, pointer targets selected through loads/PHIs/selects, VLAs,
interprocedural memory effects and atomic RMW are not modeled. Memory intrinsics
such as `memcpy`/`memset` are not checked or reported as unsupported accesses.
The absence of an alert for those operations is not a safety result.

Checks apply to the whole allocation. For example, `a[0][3]` in `int a[2][3]`
violates an inner row boundary but is not detected if its access stays inside the
outer object. Illegal pointer arithmetic before an access is not fully checked.
