#!/usr/bin/env python3
"""compare.py — Diff C test JSON output vs Excel reader JSON output.

Usage:
    python3 compare.py --c c_result.json --xl xl_result.json [--module TOP]

Exit code: 0 = all pass, 1 = any fail.
"""
import argparse, json, sys

# ─── Recursive comparison ──────────────────────────────────────────────
def diff(c_val, xl_val, path, results, tol=1e-6):
    """Compare two values recursively, collecting per-field results."""
    if isinstance(xl_val, dict):
        if not isinstance(c_val, dict):
            results.append((path, c_val, xl_val, 'TYPE_MISMATCH'))
            return
        for key in xl_val:
            child_path = f'{path}.{key}'
            if key not in c_val:
                results.append((child_path, None, xl_val[key], 'MISSING_IN_C'))
            else:
                diff(c_val[key], xl_val[key], child_path, results, tol)
        return

    if isinstance(xl_val, list):
        if not isinstance(c_val, list):
            results.append((path, c_val, xl_val, 'TYPE_MISMATCH'))
            return
        for i, (cv, xv) in enumerate(zip(c_val, xl_val)):
            diff(cv, xv, f'{path}[{i}]', results, tol)
        if len(c_val) != len(xl_val):
            results.append((f'{path}.length', len(c_val), len(xl_val), 'LENGTH_MISMATCH'))
        return

    # Scalar comparison
    if xl_val is None and c_val is None:
        return
    if xl_val is None:
        results.append((path, c_val, xl_val, 'XL_NULL'))
        return
    if c_val is None:
        results.append((path, c_val, xl_val, 'C_NULL'))
        return

    try:
        cv = float(c_val); xv = float(xl_val)
        if abs(cv - xv) <= tol:
            results.append((path, cv, xv, 'PASS'))
        else:
            results.append((path, cv, xv, 'FAIL'))
    except (TypeError, ValueError):
        if str(c_val) == str(xl_val):
            results.append((path, c_val, xl_val, 'PASS'))
        else:
            results.append((path, c_val, xl_val, 'FAIL'))


def run(c_path, xl_path, module=None):
    with open(c_path) as f:
        c_data = json.load(f)
    with open(xl_path) as f:
        xl_data = json.load(f)

    results = []
    if module:
        if module not in xl_data:
            print(f'Module {module} not found in Excel result', file=sys.stderr)
            return 1
        diff(c_data.get(module), xl_data[module], module, results)
    else:
        diff(c_data, xl_data, '', results)

    # ─── Report ─────────────────────────────────────────────────────────
    passed = [r for r in results if r[3] == 'PASS']
    failed = [r for r in results if r[3] not in ('PASS',)]

    if failed:
        print(f'\n  FAILURES ({len(failed)}/{len(results)} fields):')
        for path, cv, xv, status in failed:
            print(f'  [{status}] {path}:  C={cv!r}  XL={xv!r}')

    print(f'\n  RESULT: {len(passed)} PASS / {len(failed)} FAIL')
    return 0 if not failed else 1


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description='Compare C test vs Excel reader JSON')
    parser.add_argument('--c', required=True, help='C test result JSON')
    parser.add_argument('--xl', required=True, help='Excel reader result JSON')
    parser.add_argument('--module', default=None, help='Module to compare (TOP, DRC, etc.)')
    args = parser.parse_args()
    sys.exit(run(args.c, args.xl, args.module))
