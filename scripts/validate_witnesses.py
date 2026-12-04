#!/usr/bin/env python3
"""Check concrete test witnesses, including diagnostic source locations."""
import argparse
import json
import pathlib
import subprocess


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--clang', default='clang-14')
    parser.add_argument('--output', default='results/witnesses')
    parser.add_argument('--manifest')
    parser.add_argument('--timeout', type=float, default=10)
    args = parser.parse_args()
    root = pathlib.Path(__file__).resolve().parents[1]
    manifest = pathlib.Path(args.manifest).resolve() if args.manifest else root/'tests/arrays/manifest.json'
    out = pathlib.Path(args.output).resolve()
    out.mkdir(parents=True, exist_ok=True)
    results = []
    types = {'int', 'unsigned int', 'long long', 'unsigned long long', 'unsigned char', 'signed char'}
    for case in json.loads(manifest.read_text()):
        if not case.get('supported', True) or pathlib.Path(case['file']).suffix != '.c':
            continue
        src = manifest.parent / case['file']
        exe = out / src.stem
        ret, param = case.get('return_type', 'int'), case.get('parameter_type', 'int')
        if ret not in types or param not in types:
            raise ValueError('Unsupported witness prototype')
        value = int(case.get('witness_input', 1))
        harness = out / (src.stem + '.main.c')
        harness.write_text(f'{ret} example({param}); int main(void) {{ (void)example({value}); return 0; }}\n')
        compile_cmd = [args.clang, '-g', '-O0', '-fsanitize=address,undefined',
                       '-fno-sanitize-recover=all', str(src), str(harness), '-o', str(exe)]
        if case.get('bug_class') == 'unsigned_wraparound':
            compile_cmd.insert(1, '-fsanitize=unsigned-integer-overflow')
        compiled = subprocess.run(compile_cmd, capture_output=True, text=True, timeout=args.timeout)
        (out / (src.stem + '.compile.stderr')).write_text(compiled.stderr)
        if compiled.returncode:
            raise RuntimeError(f'Witness compilation failed: {compiled.stderr}')
        run = subprocess.run([str(exe)], capture_output=True, text=True, timeout=args.timeout)
        (out / (src.stem + '.log')).write_text(run.stdout + run.stderr)
        detected = run.returncode != 0 and ('runtime error:' in run.stderr or 'ERROR: AddressSanitizer' in run.stderr)
        sites = case.get('bug_sites', [dict(file=src.name, line=line) for line in case['bug_lines']])
        sites = list(sites) + [dict(file=src.name, line=line)
                               for line in case.get('intentional_wrap_lines', [])]
        # A sanitizer may stop at an earlier invalid pointer formation before
        # the statically checked memory access. Such locations must be explicit.
        witness_sites = case.get('witness_sites', sites)
        location_matched = any(f"{pathlib.Path(s['file']).name}:{s['line']}:" in run.stderr
                               for s in witness_sites)
        passed = detected and location_matched if sites else run.returncode == 0 and not detected
        results.append(dict(file=case['file'], witness_input=value, bug_witness=detected,
                            location_matched=location_matched, witness_sites=witness_sites,
                            returncode=run.returncode, passed=passed))
        if not passed:
            (out/'summary.json').write_text(json.dumps(results, indent=2) + '\n')
            raise RuntimeError(f'Witness does not match label: {src}\n{run.stderr}')
    (out/'summary.json').write_text(json.dumps(results, indent=2) + '\n')
    print(f'Validated {len(results)} labeled cases with ASan/UBSan')


if __name__ == '__main__':
    main()
