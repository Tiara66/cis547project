# Array Bounds Checking and Evaluation

## Implementation

The checker recovers fixed-size stack objects, tracks GEP/bitcast byte offsets,
and checks the full width of each load/store. JSON reports include source locations.

| Component | Function |
| --- | --- |
| `src/ArrayBounds.cpp` | Object sizes, pointer offsets, bounds checks and reports. |
| `src/ArrayRangeAdapter.cpp` | Access-point ranges and reachability from the shared CFG; preserves PHI ranges. |
| `src/Register.cpp` | Registers array analysis modes. |
| `scripts/evaluate.py` | Compiles inputs, runs analysis, matches labels and computes metrics. |
| `scripts/validate_witnesses.py` | Generates typed harnesses and checks sanitizer results. |

Headers are under `include/`. The adapter reuses the shared interval/CFG engine;
it does not implement its widening, narrowing or branch-refinement algorithms.

## Setup and build

The terminal opens inside the course container at `/CIS5470Project` as `root`.
No additional `docker build` or `docker run` command is needed in this terminal.
Run all commands below inside this container:

```sh
cd /CIS5470Project
cmake -S . -B build
cmake --build build -j2
```

If CMake reports that an existing cache was created at another path, such as
`/project`, rename the old build directory and rerun the two CMake commands:

```sh
mv build "build-old-$(date +%Y%m%d-%H%M%S)"
```

## Array benchmarks

`tests/arrays/manifest.json` contains 40 scored C cases: 20 buggy and 20 safe.
Pairs isolate boundaries and analysis features; labels follow manual reasoning
and concrete sanitizer witnesses. Two additional diagnostics are excluded from scores.

| Cases | What they test |
| --- | --- |
| `upper_read`, `negative_read`, `upper_write`, `negative_write` | Reads/writes beyond either boundary. |
| `byte_array`, `wide_array` | Different element sizes and access widths. |
| `pointer_offset`, `nested` | Accumulated pointer offsets and multidimensional layout. |
| `branch`, `loop` | Constant-index accesses inside branches/loops. |
| `range_read`, `range_write`, `signed_index`, `cross_block` | Variable ranges, casts, arithmetic and propagation. |
| `phi_index`, `guarded_index`, `dynamic_loop` | PHI merging, guards and variable loop indices. |
| `loop_exit`, `narrow_phi` | Narrowing at loop exits and PHIs. |
| `infeasible_path` | Impossible guard versus a reachable bad access at input 0. |
| `unknown_index`, `pointer_parameter` | Unscored `possible` and `unsupported` diagnostics. |

Each pair has `_bug.c` and `_safe.c` files. The manifest records exact bug locations,
expected reports and witness inputs.

```sh
python3 scripts/evaluate.py --plugin build/ArrayBoundsPass.so --verify-reports
python3 scripts/validate_witnesses.py
```

Expected: TP=20, FP=0, FN=0; precision/recall/F1=1.0;
`Report expectations: passed`; `Validated 40 labeled cases with ASan/UBSan`.
These scores describe this curated suite only. Witnesses validate specified runs,
not every possible input.

### Inspect one access

```sh
clang-14 -g -O0 -Xclang -disable-O0-optnone -S -emit-llvm tests/arrays/upper_read_bug.c -o /tmp/case.ll
opt-14 -load-pass-plugin=build/ArrayBoundsPass.so '-passes=function(mem2reg),array-bounds' -disable-output /tmp/case.ll
```

Expected at line 4: `definite`, object size 16 bytes, offset 16, access width 4.
The equivalent read in `upper_read_safe.c` has offset 12 and is `safe`.
`-g` retains locations; `mem2reg` promotes eligible scalars without computing intervals.

## Reading reports and metrics

For object size `S`, access width `W` and offset interval `[L,U]`:

| Status | Meaning |
| --- | --- |
| `safe` | `L >= 0` and `U + W <= S`. |
| `definite` | `U < 0` or `L + W > S`; all represented offsets violate bounds. |
| `possible` | Some offsets may violate bounds, or the offset is unknown in a known object. |
| `unsupported` | Object or access size cannot be modeled; does not mean safe. |

Only `possible` and `definite` count as alerts. Forming an address without a load/store
produces no access report. Clang warnings are saved separately and are not analyzer alerts.

Alerts match labels by case, source basename, line and bug class; repeated alerts
at one site count once. Unexpected unsupported accesses fail scored cases.

- TP: matched bug; FP: unmatched alert; FN: missed label.
- Precision = `TP/(TP+FP)`; recall = `TP/(TP+FN)`.
- F1 = `2*TP/(2*TP+FP+FN)`; undefined metrics are JSON `null`.

`--verify-reports` checks detailed fields/counts, including diagnostic cases;
it does not assert the metric scores themselves.

## IR integration checks

`tests/arrays/ir/` tests range propagation, PHIs, reachability, full-width accesses,
overflowing indices, loop guards and narrowing without Clang folding the inputs.

```sh
python3 scripts/evaluate.py --plugin build/ArrayBoundsPass.so --manifest tests/arrays/ir/array_integration_manifest.json --verify-reports --output results/ir
```

Expected: `{}` and `Report expectations: passed`. These cases are unscored.
The safe `post_test_loop` still reports `possible`: a documented precision limitation.

## Baseline and ablations

Run the same C inputs with full analysis, no narrowing, no branch refinement,
and a constant-only baseline:

```sh
for pass in array-bounds array-bounds-no-narrowing array-bounds-no-refinement array-bounds-constants; do
  python3 scripts/evaluate.py --plugin build/ArrayBoundsPass.so \
    --pipeline "function(mem2reg),$pass" --variant "$pass" --output "results/$pass"
done
```

| Mode | TP | FP | FN | Precision | Recall | F1 |
| --- | --- | --- | --- | --- | --- | --- |
| Full | 20 | 0 | 0 | 1.0 | 1.0 | 1.0 |
| No narrowing | 20 | 2 | 0 | 0.9091 | 1.0 | 0.9524 |
| No refinement | 20 | 4 | 0 | 0.8333 | 1.0 | 0.9091 |
| Constants only | 20 | 10 | 0 | 0.6667 | 1.0 | 0.8 |

Without narrowing, `loop_exit_safe` and `narrow_phi_safe` warn. Without refinement,
`dynamic_loop_safe`, `guarded_index_safe`, `infeasible_path_safe` and `loop_exit_safe`
warn. All CFG modes retain widening.

Verify variant-specific IR expectations:

```sh
for pass in array-bounds array-bounds-no-narrowing array-bounds-no-refinement; do
  python3 scripts/evaluate.py --plugin build/ArrayBoundsPass.so \
    --manifest tests/arrays/ir/array_integration_manifest.json \
    --pipeline "function(mem2reg),$pass" --variant "$pass" \
    --verify-reports --output "results/ir-$pass"
done
```

Expected: `{}` and `Report expectations: passed` for each mode. Do not apply the
full-mode C report expectations to ablations, which intentionally change reports.

## Juliet pilot

`tests/juliet/` contains ten wrappers (five bad/five good) around five original
Juliet 1.3 cases: CWE121 stack writes, CWE126 upper-bound reads and CWE127
lower-bound reads, including both constant-index and loop accesses.
Cases were selected for fixed stack objects and ordinary memory accesses, not as
a representative suite sample. Original case bodies are unchanged; wrappers select
good/bad entries and provide output helpers. `SOURCE.json` records pinned sources,
hashes, license and adaptations; upstream notices are retained.

| Wrapper pair | Scenario |
| --- | --- |
| `stack_write` | Index 10 writes beyond ten elements; good entry uses a valid index or guard. |
| `upper_read` | Index 10 reads beyond ten elements; good entry uses a valid index or guard. |
| `lower_read_loop` | Copy loop reads from a pointer eight bytes before a buffer. |
| `negative_read` | Index -5 passes an upper-only guard; good entry fixes the index or guard. |
| `upper_read_loop` | Copy length from `strlen(dest)` exceeds a 50-byte source; good source has 100 bytes. |

```sh
python3 scripts/evaluate.py --plugin build/ArrayBoundsPass.so --manifest tests/juliet/manifest.json --verify-reports --output results/juliet
python3 scripts/validate_witnesses.py --manifest tests/juliet/manifest.json --output results/juliet/witnesses
```

Expected: TP=5, FP=2, FN=0; precision=0.7143, recall=1.0, F1=0.8333;
report expectations pass; sanitizer validation reports 10 cases.

Both safe copy loops remain false alarms: unsigned loop guards are not refined,
and the new CWE126 loop also uses an unknown external `strlen` result. Same-line
load/store alerts count once. In the bad CWE127 loop, UBSan
stops at invalid pointer formation before the read; `witness_sites` permits that
original location while static labels still identify the access. Initialization
`memset` and external printing are not checked by the static model.

## SQLite function cases

`tests/real/` contains ten harnesses (five buggy/five safe) for SQLite 3.46.0's
`sqlite3Get4byte` and `sqlite3Put4byte`. These remain two original functions.
Portable bytewise logic
is preserved; `always_inline` exposes objects to intraprocedural analysis and
`#line` retains original locations. `SOURCE.json` records sources and adaptations.
These are caller-misuse demonstrations, not discovered SQLite vulnerabilities.

| Harness pair | Buggy / safe scenario |
| --- | --- |
| `sqlite_get`, `sqlite_put` | Direct four-byte operation in a 3-byte / 4-byte buffer. |
| `sqlite_get_offset`, `sqlite_put_offset` | Four-byte operation at offset 2 / 1 in a 5-byte buffer. |
| `sqlite_get_second_word` | Read at offset 4 in a 7-byte / 8-byte buffer. |

```sh
python3 scripts/evaluate.py --plugin build/ArrayBoundsPass.so --manifest tests/real/manifest.json --verify-reports --output results/real
python3 scripts/validate_witnesses.py --manifest tests/real/manifest.json --output results/real/witnesses
```

Expected: TP=5, FP=0, FN=0; report expectations pass; sanitizer validation reports
10 cases. Keep SQLite, Juliet and hand-written results as separate cohorts.

## Generated results

| Output | Contents |
| --- | --- |
| `results/summary.json` | Metrics, FP/FN locations, times, analysis statistics and excluded cases. |
| `results/<case>.ll` | Compiled LLVM IR. |
| `results/<case>.jsonl` | JSON reports, one object per line. |
| `results/<case>.compile.stderr`, `results/<case>.stderr` | Clang and opt diagnostics. |
| `results/witnesses/summary.json`, `results/witnesses/<case>.log` | Witness outcomes and runtime diagnostics. |

`--output` selects a separate directory; reruns overwrite matching files.
Build files and results are ignored by Git. Analysis time includes opt startup and
preprocessing, excludes Clang compilation, and varies by run.
`worklist_visits` counts ascending-phase block processing; `narrowing_sweeps`
counts attempted narrowing rounds, including rolled-back attempts. Constants mode
reports zero for both. Summary totals include excluded diagnostics.

## Limitations

Supported: fixed-size stack objects, directly resolvable GEP/bitcast chains,
ordinary loads/stores and signed 64-bit offset ranges. Unknown ranges can cause
conservative warnings, including the documented Juliet and post-test-loop cases.

Heap/global objects, VLAs, pointer targets through loads/PHIs/selects,
interprocedural memory effects and atomic RMW are not modeled. `memcpy`/`memset`
are neither checked nor reported as unsupported; silence is not a safety result.
Checks cover the whole allocation, so inner-row violations such as `a[0][3]` in
`int a[2][3]` may be missed. Invalid pointer arithmetic is not fully checked.
