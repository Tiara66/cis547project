#!/usr/bin/env python3
"""Execute hand-written labels under ASan/UBSan; preserve evidence logs."""
import argparse, json, pathlib, subprocess
ap=argparse.ArgumentParser(); ap.add_argument('--clang',default='clang-14'); ap.add_argument('--output',default='results/witnesses'); args=ap.parse_args()
root=pathlib.Path(__file__).resolve().parents[1]; out=pathlib.Path(args.output).resolve(); out.mkdir(parents=True,exist_ok=True)
harness=out/'main.c'; harness.write_text('int example(int); int main(void) { (void)example(1); return 0; }\n')
results=[]
for case in json.loads((root/'tests/manifest.json').read_text()):
    if not case.get('supported',True): continue
    exe=out/pathlib.Path(case['file']).stem
    subprocess.run([args.clang,'-g','-O0','-fsanitize=address,undefined','-fno-sanitize-recover=all',str(root/'tests'/case['file']),str(harness),'-o',str(exe)],check=True,capture_output=True)
    run=subprocess.run([str(exe)],capture_output=True,text=True)
    (out/(exe.name+'.log')).write_text(run.stdout+run.stderr)
    detected=run.returncode!=0 and ('runtime error:' in run.stderr or 'ERROR: AddressSanitizer' in run.stderr)
    assert detected==bool(case['bug_lines']), (case,run.returncode,run.stderr)
    assert case['bug_lines'] or run.returncode==0, (case,run.stderr)
    results.append({'file':case['file'],'bug_witness':detected,'returncode':run.returncode})
(out/'summary.json').write_text(json.dumps(results,indent=2)+'\n')
print(f'Validated {len(results)} labeled cases with ASan/UBSan')
