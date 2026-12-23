#!/usr/bin/env python3
"""Authenticated pose-axis and character result differentials in managed scratch."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

import native_frame_misc_replacements as binding
import native_frame_update_axes as axes


ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'src/physics/physics_live_support_tu15_generated.cpp'
TEST = ROOT / 'tests/native_tu15_update_axes_tests.cpp'
HEADER = ROOT / 'src/physics/runtime/native_tu15_update_axes.hpp'
HELPERS = ('native_fldpi', 'native_extended_load', 'native_read64', 'native_double_spill',
           'native_control_word', 'native_load_control_word', 'native_fpatan', 'native_fsin', 'native_fcos')
CHILDREN = ('332047', '3320b0', '332099', '33210c', '332122', '33212f', '32ccf5', '32ccd8', '30bd0')


def literal(text):
    return re.sub(r'if\(s\.services\.instruction\)\{s\.services\.instruction\((0x[a-f0-9]+u)\);\}',
                  r's.instruction_literal(\1);', text)


def fixtures(work):
    source = SOURCE.read_text()
    owners = axes.owners()
    installed, names = binding.install(source, source, list(owners))
    if names != list(owners):
        raise ValueError(f'Missing update-axis owners {names}')
    code = [next(line for line in source.splitlines() if line.startswith('std::uint32_t canonical_branch('))]
    for helper in HELPERS:
        body = re.search(r'^(?:long double|std::uint(?:64|16)_t|void) ' + helper + r'\(.*?\n\}', source, re.M | re.S)
        if not body:
            raise ValueError(f'Missing TU1.5 helper {helper}')
        code.append(body[0])
    for key in CHILDREN:
        child = binding.body(source, key)[0]
        # Use the ordinary literal cursor lowering on these genuine child
        # bodies, so both nested normalization and CRT execution are live.
        child = literal(child)
        if key in ('30bd0', '32ccd8'):
            child = child.replace('WorldState &s) {', f'WorldState &s) {{\n    math_entry(s, 0x{key});', 1)
        code.append(child)
    external = {k for owner in owners.values() for k in owner['direct']} - set(owners) - set(CHILDREN)
    for key in sorted(external):
        code.append(f'void run_{key}(WorldState &s) {{ child(s, 0x{key}u); }}')
    for key, owner in owners.items():
        original = binding.body(source, key)
        candidate = binding.body(installed, key)[0]
        if not binding.admitted(source, key) or binding.OWNERS[key] != owner:
            raise ValueError(f'Missing authenticated owner {key}')
        if binding.admitted(source.replace(original[0], ''), key):
            raise ValueError(f'Accepted missing owner {key}')
        for target in owner['direct']:
            if binding.admitted(source.replace(binding.body(source, target)[0], ''), key):
                raise ValueError(f'Accepted missing child {target}')
        replay = binding.reference(key, original)
        if replay not in installed or binding.prefix(key, original) not in candidate:
            raise ValueError(f'Missing installed prefix or replay {key}')
        code.append(replay)
    code.append('namespace original {')
    for key in owners:
        code.append(binding.body(source, key)[0])
    code.append('}\nnamespace candidate {')
    for key, owner in owners.items():
        candidate = literal(binding.body(installed, key)[0]).replace('static void run_', 'static bool run_', 1)
        candidate = candidate.replace('return;', 'return true;')
        # Keep the original body for traced nested calls. Only surface an
        # entry refusal for the owner currently under comparison.
        if owner['continuations']:
            candidate = candidate.replace('case 0xffffffffu:break;',
                                          f'case 0xffffffffu:if(root_owner==0x{key}u)return false;break;')
        else:
            candidate = candidate.replace('==0)return true;',
                                          f'==0)return true;else if(root_owner==0x{key}u)return false;')
        code.append(candidate)
    code.append('}')
    (work / 'update_axes.inc').write_text('\n'.join(code))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cases', type=int, default=512)
    parser.add_argument('--report', type=Path)
    parser.add_argument('--sanitize', action='store_true')
    args = parser.parse_args()
    if not os.environ.get('HALO2_TEST_SCRATCH') or args.cases < 32:
        parser.error('Run through tools/run_test.py with at least 32 cases')
    inputs = (SOURCE, HEADER, TEST, ROOT / 'src/physics/runtime/native_tu15_move_queries.hpp',
              Path(binding.__file__), Path(axes.__file__), Path(__file__), ROOT / 'tests/native_tu15_frame_misc_harness.hpp')
    hashes = {str(path.relative_to(ROOT)): hashlib.sha256(path.read_bytes()).hexdigest() for path in inputs}
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as scratch:
        work = Path(scratch)
        fixtures(work)
        binary = work / 'update_axes'
        flags = [os.environ.get('CXX', 'c++'), '-std=c++20', '-O2', '-fno-fast-math',
                 '-ffp-contract=off', '-frounding-math', '-Iinclude', '-Isrc']
        if args.sanitize:
            flags += ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
        subprocess.run([*flags, '-I' + scratch, TEST, '-o', binary], cwd=ROOT, check=True)
        env = os.environ.copy()
        for key in ('HALO2_REFERENCE_UPDATE_AXES', 'HALO2_VERIFY_UPDATE_AXES', 'HALO2_CENSUS_NATIVE_BRIDGES'):
            env.pop(key, None)
        results = {}
        for mode in ('normal', 'verify', 'census', 'reference'):
            output = subprocess.run([binary, str(args.cases), mode], cwd=work, env=env,
                                    text=True, stdout=subprocess.PIPE, check=True).stdout
            results[mode] = json.loads(output)
            print(mode, output.strip())
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(dict(flags=flags, sha256=hashes, cases=args.cases, results=results),
                                          indent=2, sort_keys=True) + '\n')


if __name__ == '__main__':
    main()
