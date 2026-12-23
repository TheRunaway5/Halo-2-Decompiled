#!/usr/bin/env python3
"""Compare WORLD and vehicle FP control owners with their exact callback and stack contracts."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

import native_world_float_control_replacements as binding

ROOT = Path(__file__).resolve().parents[1]
SOURCES = {'world': ROOT / 'src/physics/runtime/physics_world_runtime_generated.cpp',
           'math': ROOT / 'src/physics/vehicles/physics_vehicle_motion_math_generated.cpp'}
TEST = ROOT / 'tests/native_tu15_world_float_controls_tests.cpp'
INPUTS = [*SOURCES.values(), TEST, Path(__file__), Path(binding.__file__),
          ROOT / 'tests/native_tu15_frame_misc_harness.hpp',
          ROOT / 'src/physics/runtime/native_tu15_world_float_controls.hpp',
          ROOT / 'src/physics/runtime/physics_contact_runtime_internal.hpp',
          ROOT / 'src/physics/vehicles/physics_vehicle_motion_math_internal.hpp',
          ROOT / 'src/platform/native_mappack11_crt_float_initialize.hpp',
          ROOT / 'src/platform/native_tu15_crt_float_formatters.hpp']


def inputs():
    return {str(item.relative_to(ROOT)): hashlib.sha256(item.read_bytes()).hexdigest() for item in INPUTS}


def fixture(unit):
    text = SOURCES[unit].read_text()
    state = binding.STATES[unit]
    generated, entries = binding.install(text, text)
    assert entries == list(binding.ENTRIES) and binding.install(text, generated) == (generated, [])
    selector = re.search(r'^std::uint32_t selected\([^\n]+', text, re.M)[0]
    content = [f'namespace {unit}_test {{',
               'using namespace halo2::physics_' + ('world_runtime_detail;' if unit == 'world'
                                                   else 'vehicle_motion_math_detail;'), selector]
    mutants = [selector]
    if unit == 'world':
        content += [text[text.index('struct ObservedWorldState'):text.index('// END authenticated physics world')]]
        for name in ('source_control_word', 'source_load_control_word', 'source_wait', 'source_clear_exceptions'):
            content += [re.search(r'^(?:std::uint16_t|void) ' + name + r'\(.*?\n\}', text, re.M | re.S)[0]]
        mutants.append(binding.OBSERVATION)
    calls = []
    for entry in entries:
        raw = binding.body(text, unit, entry)[0]
        mutants.append(raw)
        prefix = binding.prefix(unit, entry)
        assert prefix in binding.body(generated, unit, entry)[0]
        content += [raw, f'static void native_{entry}({state} &s) {{' + prefix +
                    '\nthrow std::runtime_error("Missing native dispatch");\n}']
        calls.append(f'{{0x{entry}u, run_{entry}, native_{entry}}}')
    for member in mutants:
        mutation = text.replace(member, member.replace('(', '( ', 1), 1)
        assert mutation != text and binding.install(mutation, mutation) == (mutation, [])
    content += [f'const Pair<{state}> calls[]={{' + ','.join(calls) + '};', '}']
    return '\n'.join(content)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cases', type=int, default=4096)
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    before = inputs()
    flags = ['-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math']
    if args.sanitize:
        flags += ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as private:
        scratch = Path(private)
        (scratch / 'fp-bodies.inc').write_text('\n'.join(fixture(unit) for unit in SOURCES))
        binary = scratch / 'float-control'
        subprocess.run(['c++', *flags, '-Iinclude', '-Isrc', '-I' + str(scratch), str(TEST),
                        '-o', str(binary)], cwd=ROOT, check=True)
        result = json.loads(subprocess.check_output([str(binary), str(args.cases)], text=True, cwd=scratch))
    assert before == inputs()
    assert result['compared'] >= args.cases * 15 and result['faults'] and result['sites'] == 3 * 156
    if args.report:
        args.report.write_text(json.dumps(dict(inputs=before, cases=args.cases, flags=flags, result=result),
                                          indent=2) + '\n')
    print(result)


if __name__ == '__main__':
    main()
