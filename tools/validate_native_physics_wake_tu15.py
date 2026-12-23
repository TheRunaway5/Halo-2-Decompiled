#!/usr/bin/env python3
"""Compare TU1.5 object wake and component frames, including child calls and partial stores."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

import native_physics_wake_replacements as wake
import native_component_updates_tu15 as components

ROOT = Path(__file__).resolve().parents[1]
VEHICLE = ROOT / 'src/physics/vehicles/physics_vehicle_update_generated.cpp'
WORLD = ROOT / 'src/physics/runtime/physics_world_runtime_generated.cpp'
TEST = ROOT / 'tests/native_tu15_physics_wake_tests.cpp'
COMPONENTS = ROOT / 'tests/native_tu15_component_updates_tests.cpp'
INPUTS = [VEHICLE, WORLD, TEST, COMPONENTS, Path(__file__), Path(wake.__file__), Path(components.__file__),
          ROOT / 'tests/native_tu15_frame_misc_harness.hpp',
          ROOT / 'tests/native_tu15_observed_frame_cases.hpp',
          ROOT / 'src/physics/runtime/native_tu15_component_updates.hpp',
          ROOT / 'src/gameplay/objects/native_tu15_observed_wake_chain.hpp',
          ROOT / 'src/gameplay/objects/native_tu15_physics_wake.hpp',
          ROOT / 'src/physics/runtime/native_tu15_observed_contact_frame.hpp',
          ROOT / 'src/gameplay/objects/native_tu15_wake_tree_systems.hpp',
          ROOT / 'src/gameplay/objects/native_tu15_wake_chain_systems.hpp',
          ROOT / 'src/physics/vehicles/physics_vehicle_runtime_internal.hpp',
          ROOT / 'src/physics/runtime/physics_contact_runtime_internal.hpp',
          ROOT / 'src/physics/runtime/physics_world_runtime_internal.hpp']


def inputs():
    return {str(item.relative_to(ROOT)): hashlib.sha256(item.read_bytes()).hexdigest() for item in INPUTS}


def fixture(binding, adapt=None):
    content = []
    for source, state, name in ((VEHICLE, 'VehicleState', 'vehicle'), (WORLD, 'ObservedWorldState', 'world')):
        if state not in binding.UNITS:
            continue
        text = source.read_text()
        generated, entries = binding.install(text, text)
        assert entries == list(binding.UNITS[state][1]) and binding.install(text, generated) == (generated, [])
        content.append('namespace ' + name + ' {')
        if source == WORLD:
            content.append(re.search(r'^struct ObservedWorldState .*?^\}', text, re.M | re.S)[0] +
                           ';\n' + re.search(r'^std::uint32_t world_observation_pc\(.*?^\}', text, re.M | re.S)[0])
        route = re.search(r'^std::uint32_t selected\([^\n]+', text, re.M)[0]
        bodies = {entry: wake.body(text, state, entry)[0] for entry in entries}
        operands = sorted(set(re.findall(r'selected\(0x([a-f0-9]+)u', ''.join(bodies.values()))))
        cases = re.findall(r'case 0x(?:' + '|'.join(operands) + r')u:return 0x[a-f0-9]+u;', route)
        assert operands and len(cases) == len(operands)
        content.append('Word selected(Word p,SourcePhysicsContactImage) {switch(p){' +
                       ''.join(cases) + '} throw std::runtime_error("Unknown operand address");}')
        for entry, raw in sorted(bodies.items()):
            alias = binding.FUNCTIONS[entry]
            prefix = binding.prefix(state, entry)
            assert prefix in wake.body(generated, state, entry)[0]
            content += [adapt(entry, raw) if adapt else raw, f'void {alias}({state} &s) {{' + prefix +
                        '\nthrow std::runtime_error("Native frame was refused");\n}']
            changed = text.replace(raw, raw.replace('&s)', '&s )', 1))
            assert changed != text and binding.install(changed, changed) == (changed, [])
            assert binding.install(text, changed) == (changed, [])
        changed = text.replace(route, route + ' ', 1)
        assert binding.install(changed, changed) == (changed, [])
        content.append('}')
    return '\n'.join(content)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cases', type=int, default=4096)
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--components', action='store_true', help='Check velocity delivery, collision lists and shape queries')
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    before = inputs()
    flags = ['-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math']
    if args.sanitize:
        flags += ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as private:
        scratch = Path(private)
        cases = COMPONENTS if args.components else TEST
        (scratch / 'observed.inc').write_text(fixture(components if args.components else wake))
        binary = scratch / cases.stem
        subprocess.run(['c++', *flags, '-Iinclude', '-Isrc', '-I' + str(scratch), str(cases),
                        '-o', str(binary)], cwd=ROOT, check=True)
        result = json.loads(subprocess.check_output([str(binary), str(args.cases)], text=True, cwd=scratch))
    assert before == inputs()
    minimum = 11 if args.components else 6
    assert result['compared'] >= args.cases * minimum and result['faults'] and result['sites']
    if args.cases >= 128:
        assert result['sites'] == (114 + 2 * (52 + 12 + 50 + 54 + 48) if args.components else 3 * (59 + 26)), result
    if args.report:
        args.report.write_text(json.dumps(dict(inputs=before, cases=args.cases, components=args.components,
                                               flags=flags, result=result),
                                          indent=2) + '\n')
    print(result)


if __name__ == '__main__':
    main()
