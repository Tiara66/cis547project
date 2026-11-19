#!/usr/bin/env python3
"""Compile labeled cases; match alerts by basename, line and bug class."""
import argparse, json, pathlib, subprocess, time

def score(expected, predicted):
    tp, fp, fn = len(expected & predicted), len(predicted - expected), len(expected - predicted)
    p = tp / (tp + fp) if tp + fp else None
    r = tp / (tp + fn) if tp + fn else None
    f = 2 * tp / (2 * tp + fp + fn) if 2 * tp + fp + fn else None
    return dict(tp=tp, fp=fp, fn=fn, precision=p, recall=r, f1=f)

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--plugin', required=True)
    ap.add_argument('--clang', default='clang-14')
    ap.add_argument('--opt', default='opt-14')
    ap.add_argument('--output', default='results')
    ap.add_argument('--manifest', help='Alternate manifest, including teammate overflow cases')
    ap.add_argument('--pipeline', default='function(mem2reg),array-bounds')
    ap.add_argument('--variant', default='standalone', help='Experiment label; pipeline controls actual ablations')
    args = ap.parse_args()
    root = pathlib.Path(__file__).resolve().parents[1]
    out = pathlib.Path(args.output).resolve(); out.mkdir(parents=True, exist_ok=True)
    manifest_path = pathlib.Path(args.manifest).resolve() if args.manifest else root/'tests/manifest.json'
    manifest = json.loads(manifest_path.read_text())
    stats = {}
    expected, predicted, unsupported, runtimes = set(), set(), [], {}
    for case in manifest:
        src = manifest_path.parent/case['file']; ir = out/(src.stem+'.ll')
        subprocess.run([args.clang,'-g','-O0','-Xclang','-disable-O0-optnone',
                        '-S','-emit-llvm',str(src),'-o',str(ir)],check=True)
        t = time.perf_counter()
        run = subprocess.run([args.opt,'-load-pass-plugin='+str(pathlib.Path(args.plugin).resolve()),
                              '-passes='+args.pipeline,'-disable-output',str(ir)],
                             text=True,capture_output=True,check=True)
        runtimes[case['file']] = time.perf_counter()-t
        (out/(src.stem+'.jsonl')).write_text(run.stdout)
        (out/(src.stem+'.stderr')).write_text(run.stderr)
        records = [json.loads(line) for line in run.stdout.splitlines() if line.strip()]
        stats[case['file']] = [r for r in records if r.get('record_type')=='analysis_stats']
        records = [r for r in records if r.get('record_type')!='analysis_stats']
        # Unsupported benchmarks are excluded explicitly, never treated as safe.
        if not case.get('supported',True):
            unsupported.append({'file':case['file'],'records':records}); continue
        unsupported_sites = {(pathlib.Path(r['file']).name,r['line'],r['bug_class'])
                             for r in records if r['status']=='unsupported'}
        if unsupported_sites:
            raise RuntimeError(f"Unexpected unsupported accesses in labeled case {case['file']}")
        for line in case['bug_lines']:
            expected.add((src.name,line,case['bug_class']))
        for r in records:
            if r['status'] in ('definite','possible'):
                predicted.add((pathlib.Path(r['file']).name,r['line'],r['bug_class']))
    classes = {c['bug_class'] for c in manifest if c.get('supported',True)}
    report = {kind:score({s for s in expected if s[2]==kind}, {s for s in predicted if s[2]==kind}) for kind in classes | {s[2] for s in predicted}}
    report.update({'variant':args.variant, 'pipeline':args.pipeline,
              'false_positives':sorted(predicted-expected),'false_negatives':sorted(expected-predicted),
              'analysis_seconds':runtimes,'unsupported':unsupported,
              'analysis_stats':stats,
              'notes':'Runtime includes opt startup; standalone adapter has no fixpoint engine.'})
    (out/'summary.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:report[k] for k in sorted(classes)},indent=2))

if __name__=='__main__': main()
