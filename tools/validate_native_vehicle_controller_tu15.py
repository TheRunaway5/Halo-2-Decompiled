#!/usr/bin/env python3
"""Compare TU1.5 vehicle controls with their exact callback and stack contracts."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

import native_vehicle_controller_replacements as binding

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'src/physics/vehicles/physics_vehicle_runtime_generated.cpp'
TEST = ROOT / 'tests/native_tu15_vehicle_controller_tests.cpp'
INPUTS = [SOURCE, TEST, Path(__file__), Path(binding.__file__),
          ROOT / 'tests/native_tu15_frame_misc_harness.hpp',
          ROOT / 'src/physics/vehicles/native_tu15_vehicle_controller.hpp',
          ROOT / 'src/physics/vehicles/native_tu15_frame_steering_power.hpp',
          ROOT / 'src/physics/runtime/native_tu15_frame_tick.hpp',
          ROOT / 'src/physics/vehicles/native_tu15_vehicle_registers.hpp',
          ROOT / 'src/physics/vehicles/physics_vehicle_runtime_internal.hpp',
          ROOT / 'src/physics/runtime/physics_contact_runtime_internal.hpp',
          ROOT / 'src/physics/runtime/physics_world_runtime_internal.hpp',
          ROOT / 'src/physics/runtime/native_tu15_scalar_sse.hpp']


def inputs():
    return {str(item.relative_to(ROOT)): hashlib.sha256(item.read_bytes()).hexdigest() for item in INPUTS}


def fixture():
    text = SOURCE.read_text()
    generated, entries = binding.install(text, text)
    assert entries == list(binding.ENTRIES) and binding.install(text, generated) == (generated, [])
    content = []
    mutants = ['std::uint32_t selected(', 'canonical_branch(', 'static void dispatch(',
               'handoff_native_vehicle_flip(']
    calls = []
    sites = []
    for entry in entries:
        raw = binding.body(text, entry)[0]
        sites.extend(re.findall(r'services.instruction\((0x[a-f0-9]+)u\)', raw))
        mutants.append(raw)
        prefix = binding.prefix(entry)
        assert prefix in binding.body(generated, entry)[0]
        # Keep direct calls inside the body intact. The child's entry ABI
        # and return slot are collected by the same fixture as dispatch().
        content += [raw.replace('run_' + entry, 'reference_' + entry, 1),
                    f'static void native_{entry}(VehicleState &s) {{' + prefix +
                    '\nthrow std::runtime_error("Missing native dispatch");\n}']
        calls.append(f'{{0x{entry}u, reference_{entry}, native_{entry}}}')
    for member in mutants:
        mutation = text.replace(member, member.replace('(', '( ', 1), 1)
        assert mutation != text and binding.install(mutation, mutation) == (mutation, [])
    content += ['const Pair calls[] = {' + ','.join(calls) + '};']
    content += ['constexpr Word expected[] = {' + ','.join(sites) + '};']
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
        (scratch / 'vehicle-bodies.inc').write_text(fixture())
        table = binding.routes(SOURCE.read_text())
        (scratch / 'vehicle-map.inc').write_text(re.search(r'^std::uint32_t selected\([^\n]+\n[^\n]+', table, re.M)[0])
        binary = scratch / 'vehicle-control'
        subprocess.run(['c++', *flags, '-Iinclude', '-Isrc', '-I' + str(scratch), str(TEST),
                        '-o', str(binary)], cwd=ROOT, check=True)
        result = json.loads(subprocess.check_output([str(binary), str(args.cases)], text=True, cwd=scratch))
    assert before == inputs()
    assert result['compared'] >= args.cases * len(binding.ENTRIES) and result['faults'] and result['sites']
    if args.cases >= 1024:
        assert result['sites'] == 1405, result
    if args.report:
        args.report.write_text(json.dumps(dict(inputs=before, cases=args.cases, flags=flags, result=result),
                                          indent=2) + '\n')
    print(result)


if __name__ == '__main__':
    main()
