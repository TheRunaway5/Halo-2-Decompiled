#!/usr/bin/env python3
"""Compare the exact 313BB0 live overlay and fallback, reusing the hardware fixture's children."""
import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

import native_solver_hull_owner_replacements as binding
import validate_native_solver_hull_facet_dispatch_tu15 as facets
import validate_native_solver_hull_owner_frame_tu15 as genuine

ROOT = facets.ROOT
TEST = ROOT / 'tests/native_tu15_solver_hull_owner_frame_tests.cpp'
FILES = (Path(__file__), Path(binding.__file__), Path(genuine.__file__), Path(facets.__file__), TEST,
         *sorted((ROOT / 'src/physics/runtime').glob('native_tu15_solver_hull_*.hpp')),
         *sorted((ROOT / 'include/halo2').glob('native_tu15_solver_hull_*_kernel.hpp')))


def inputs():
    return facets.inputs() | {str(p.relative_to(ROOT)): facets.digest(p.read_bytes()) for p in FILES}


def fixture(scratch):
    data = TEST.read_bytes()
    if facets.digest(data) != '0e99545555d48329770ee503a51936c95f0e504a7eb3fdd0072f66d0e9b649d6':
        raise ValueError('Review live search fixture after hardware children changed')
    code = data.decode()
    headers = code[:code.index('using namespace halo2;')]
    calls = code[code.index('    const auto enter='):code.index('    native_solver_hull_owner_detail::run_private_owner(')]
    # Both paths enter the same children, even while testing a trace
    # interrupt in the parent. Bypass only the probe's census admission.
    check = 'check(native_stack_probe_detail::run(s,before),"Real StackProbe refused full owner fixture");'
    assert calls.count(check) == 1
    calls = calls.replace(check, 'native_stack_probe_detail::run_admitted(s,before);')
    (scratch / 'search_headers.inc').write_text(headers)
    (scratch / 'search_children.inc').write_text(calls)

    source = facets.ORIGINAL.read_text()
    raw = binding.body(source, binding.ENTRY)[0]
    prepared = binding.prepared(raw)
    emitted, routes = binding.install(raw, prepared)
    assert routes == [binding.ENTRY] and binding.install(raw, emitted) == (emitted, [])
    assert binding.install(raw, raw) == (raw, [])
    assert binding.install(raw.replace('&s) {', '&s ) {'), prepared) == (prepared, [])
    changed = prepared.replace('&s) {', '&s ) {')
    assert binding.install(raw, changed) == (changed, [])
    branch = re.search(r'^std::uint32_t canonical_branch\(.*?$', source, re.M)[0]
    estimate = facets.tetra.exact_bodies()[3]
    wrappers = [branch, estimate, 'static void dispatch(WorldState& s, Word target, Word pc, bool) {s.child(s,target,pc);}']
    for name in sorted(set(re.findall(r'run_([0-9a-f]+)\(s\);', raw))):
        wrappers.append('static void run_' + name + '(WorldState& s) {s.child(s,0x' +
                        name + 'u,*s.services.instruction_cursor.position);}')
    program = '\n'.join(wrappers + ['namespace original {', raw, '}', 'namespace selected {',
                                    emitted.removeprefix(binding.INCLUDE), '}'])
    (scratch / 'search_dispatch.inc').write_text(program)
    return facets.digest(program.encode())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--sanitize', action='store_true')
    args = parser.parse_args()
    if 'HALO2_TEST_SCRATCH' not in os.environ:
        parser.error('Run through tools/run_test.py')
    if facets.digest(args.xbe.read_bytes()) != genuine.PIN:
        raise ValueError('Wrong actual TU1.5 image')
    before = inputs()
    rows = genuine.inputs(genuine.Xbe(args.xbe), False)
    for row in rows:
        row['entry'] = int(binding.ENTRY, 16)
    flags = ['-DHALO2_TEST_HULL_OWNER', '-std=c++20', '-O2', '-fno-fast-math',
             '-ffp-contract=off', '-frounding-math', '-Wno-ignored-attributes']
    if args.sanitize:
        flags += ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as private:
        scratch = Path(private)
        overlay = fixture(scratch)
        binary = scratch / 'hull'
        subprocess.run([args.compiler, *flags, '-Iinclude', '-Isrc', '-Itests', '-I' + str(scratch), str(facets.TEST),
                        '-o', str(binary)], cwd=ROOT, check=True)
        result = json.loads(subprocess.check_output([str(binary)], input=json.dumps(rows), text=True, cwd=scratch))
    assert inputs() == before and result['cases'] == len(rows) and result['native'] == 1
    assert result['resumed'] and result['rejected']
    args.report.write_text(json.dumps(dict(inputs=before, xbe=genuine.PIN, overlay=overlay,
                                           flags=flags, result=result), indent=2) + '\n')
    print(result)


if __name__ == '__main__':
    main()
