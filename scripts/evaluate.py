#!/usr/bin/env python3
"""Compile C/IR cases, match source/class labels, and retain reproducible evidence."""
import argparse
import json
import pathlib
import subprocess
import sys
import time


def score(expected, predicted):
    tp, fp, fn = len(expected & predicted), len(predicted - expected), len(expected - predicted)
    return dict(tp=tp, fp=fp, fn=fn,
                precision=tp / (tp + fp) if tp + fp else None,
                recall=tp / (tp + fn) if tp + fn else None,
                f1=2 * tp / (2 * tp + fp + fn) if 2 * tp + fp + fn else None)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--plugin', required=True)
    parser.add_argument('--clang', default='clang-14')
    parser.add_argument('--opt', default='opt-14')
    parser.add_argument('--output', default='results')
    parser.add_argument('--manifest')
    parser.add_argument('--pipeline', default='function(mem2reg),array-bounds')
    parser.add_argument('--variant', default='shared-cfg')
    parser.add_argument('--verify-reports', action='store_true',
                        help='Also assert manifest report_checks, including unscored diagnostics')
    parser.add_argument('--unsigned-ir', action='store_true', help='Preserve unsigned operations using Clang overflow intrinsics')
    parser.add_argument('--timeout', type=float, default=30)
    args = parser.parse_args()
    root = pathlib.Path(__file__).resolve().parents[1]
    manifest_path = pathlib.Path(args.manifest).resolve() if args.manifest else root/'tests/arrays/manifest.json'
    manifest = json.loads(manifest_path.read_text())
    out = pathlib.Path(args.output).resolve()
    out.mkdir(parents=True, exist_ok=True)
    stems = [pathlib.Path(c['file']).stem for c in manifest]
    if len(stems) != len(set(stems)):
        raise ValueError('Case basenames must be unique within a manifest')
    expected, predicted = set(), set()
    stats, runtimes, excluded, failures, classes = {}, {}, [], [], set()
    timed_out = []
    for case in manifest:
        src = manifest_path.parent / case['file']
        ir = out / (src.stem + '.ll')
        if src.suffix == '.ll':
            ir.write_text(src.read_text())
        else:
            compile_cmd = [args.clang, '-g', '-O0', '-Xclang', '-disable-O0-optnone',
                           '-S', '-emit-llvm', str(src), '-o', str(ir)]
            if args.unsigned_ir:
                compile_cmd.insert(1, "-fsanitize=unsigned-integer-overflow")
            compiled = subprocess.run(compile_cmd, capture_output=True, text=True, timeout=args.timeout)
            (out / (src.stem + '.compile.stderr')).write_text(compiled.stderr)
            if compiled.returncode:
                raise RuntimeError(f'Compilation failed for {src}: {compiled.stderr}')
        command = [args.opt, '-load-pass-plugin=' + str(pathlib.Path(args.plugin).resolve()),
                   '-passes=' + args.pipeline, '-disable-output', str(ir)]
        start = time.perf_counter()
        try:
            run = subprocess.run(command, capture_output=True, text=True, timeout=args.timeout)
        except subprocess.TimeoutExpired:
            runtimes[case['file']] = time.perf_counter() - start
            timed_out.append(case['file'])
            print(f"Timeout: {case['file']}")
            continue
        runtimes[case['file']] = time.perf_counter() - start
        (out / (src.stem + '.jsonl')).write_text(run.stdout)
        (out / (src.stem + '.stderr')).write_text(run.stderr)
        if run.returncode:
            raise RuntimeError(f'Analysis failed for {src}: {run.stderr}')
        records = [json.loads(line) for line in run.stdout.splitlines() if line.strip()]
        stats[case['file']] = [r for r in records if r.get('record_type') == 'analysis_stats']
        records = [r for r in records if r.get('record_type') != 'analysis_stats']
        if args.verify_reports:
            for field, rows in (('report_checks', records), ('stats_checks', stats[case['file']])):
                for check in case.get(field + '_by_variant', {}).get(args.variant, case.get(field, [])):
                    count = sum(all(r.get(key) == value for key, value in check.items() if key != 'count')
                                for r in rows)
                    wanted = check.get('count', 1)
                    if count != wanted:
                        failures.append(dict(file=case['file'], section=field, check=check, actual_count=count))
        if not case.get('supported', True):
            excluded.append(dict(file=case['file'], reason=case.get('exclusion_reason', 'unscored diagnostic'),
                                 records=records))
            continue
        unexpected = [r for r in records if r.get('status') == 'unsupported']
        if unexpected:
            raise RuntimeError(f'Unexpected unsupported accesses in labeled case {src}: {unexpected}')
        classes.add(case['bug_class'])
        sites = case.get('bug_sites', [dict(file=src.name, line=line) for line in case['bug_lines']])
        for site in sites:
            expected.add((case['file'], pathlib.Path(site['file']).name, site['line'], case['bug_class']))
        for row in records:
            if row.get('status') in ('possible', 'definite'):
                # Explicitly labeled intentional wraps remain visible in the raw report.
                if (row['bug_class'] == 'unsigned_wraparound' and
                    pathlib.Path(row['file']).name == src.name and
                    row['line'] in case.get('intentional_wrap_lines', [])):
                    continue
                predicted.add((case['file'], pathlib.Path(row['file']).name, row['line'], row['bug_class']))
    classes |= {site[3] for site in predicted}
    report = {kind: score({s for s in expected if s[3] == kind}, {s for s in predicted if s[3] == kind})
              for kind in sorted(classes)}
    all_stats = [row for rows in stats.values() for row in rows]
    totals = dict(
        case_count=len(manifest),
        completed_case_count=len(manifest) - len(timed_out),
        scored_case_count=sum(
            c.get('supported', True) and c['file'] not in timed_out
            for c in manifest
        ),
        timeout_count=len(timed_out),
        completion_rate=(len(manifest) - len(timed_out)) / len(manifest)
                        if manifest else None,
        analysis_seconds=sum(runtimes.values())
    )
    for key in ('worklist_visits', 'narrowing_sweeps'):
        values = [row[key] for row in all_stats if isinstance(row.get(key), int)]
        totals[key] = sum(values) if values else None
    report.update(variant=args.variant, pipeline=args.pipeline,
                  false_positives=sorted(predicted - expected), false_negatives=sorted(expected - predicted),
                  analysis_seconds=runtimes, excluded_cases=excluded, analysis_stats=stats,
                  report_check_failures=failures, totals=totals,
                  unsigned_ir=args.unsigned_ir,
                  timeout_limit_seconds=args.timeout,
                  timed_out_cases=timed_out,
                  notes='Accuracy metrics exclude timed-out cases and unscored diagnostics. '
                        'Analysis time includes opt startup, preprocessing, and time spent on timed-out analyses. '
                        'Worklist visits and narrowing sweeps include only completed analyses.')
    (out / 'summary.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps({kind: report[kind] for kind in sorted(classes)}, indent=2))
    if args.verify_reports:
        status = (
            "FAILED" if failures else
            "INCOMPLETE (timeouts)" if timed_out else
            "passed"
        )
        print(f"Report expectations: {status}")
    if failures:
        print(json.dumps(failures, indent=2), file=sys.stderr)
        raise SystemExit(1)


if __name__ == '__main__':
    main()
