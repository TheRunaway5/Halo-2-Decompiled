#!/usr/bin/env python3
"""Compare the selected TU1.5 damage-material lookup with Xbox code."""

import argparse
import json
import os
from pathlib import Path
import re
import struct
import subprocess

from native_model_marker_lookup_replacements import function
from validate_native_projectile_collision_step_tu15 import replay_authored
from validate_native_projectile_response_selector_tu15 import (
    CANDIDATE, CPP, INITIAL_GP, INITIAL_XMM, NEW_DEFAULT, NEW_PIN, ROW, STACK,
    Xbe, create_hardware_probe, original_case, sha,
)


FRAME = STACK + 0x800
START, END, RET, GLOBAL = 0x18b480, 0x18b4b9, 0x18b4c0, 0x4ecc1c
OWNER = 'src/gameplay/units/source_damage_delivery_runtime_generated.cpp'
HEADER = 'src/gameplay/units/native_tu15_damage_material_lookup.hpp'


def setup_case(material, count, rows):
    gp = list(INITIAL_GP)
    gp[4] = FRAME
    initial = [(FRAME, struct.pack('<II', RET, material & 0xffffffff)),
               (ROW + 0x150, struct.pack('<iI', count, rows))]
    return initial, gp


def authored_packets(report, source):
    packets = []

    def capture(cpu, stack_register):
        address = cpu.reg_read(stack_register) + 4
        material, = struct.unpack('<I', bytes(cpu.mem_read(address, 4)))
        packets.append(material)

    replay_authored(report, source, '  if a==0x18b480: capture_lookup(g, UC_X86_REG_ESP)',
                    {'capture_lookup': capture})
    assert packets == [0xffffffff]*4
    return packets


def native_probe(canonical):
    owner = function(canonical, 'run_18a0c0')
    resolver = function(canonical, 'damage_observation_pc').replace('ObservedDamageState', 'WorldState')
    selected = function(canonical, 'selected')
    address, = re.findall(r'case 0x4e791cu:return (0x[0-9a-f]+u);', selected)
    assert int(address.removesuffix('u'), 16) == GLOBAL
    callback = (f'const auto selected = [](auto, auto) {{ return {address}; }};\n'
                + owner[owner.index('{') + 1:-1] + f'\nreturn {RET:#x}u;')
    source = CPP.replace(CANDIDATE.removeprefix('src/'), HEADER.removeprefix('src/'))
    source = source.replace('    using halo2::physics_world_runtime_detail::WorldState::WorldState;\n};',
                            '    using halo2::physics_world_runtime_detail::WorldState::WorldState;\n'
                            '    bool selected_observation_pcs{};\n};\n' + resolver)
    source = source.replace('    state.load(seed);',
                            '    state.load(seed);\n    state.selected_observation_pcs = row.at("selected_pcs").get<bool>();')
    return source.replace('@BOUND@', callback).replace('@EXITS@', ''), sha(owner.encode())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--original-flight', type=Path, required=True)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    source = args.original_flight.with_name('original-flight-probe.py')
    image = Xbe(NEW_DEFAULT)
    assert sha(image.data) == NEW_PIN and image.read(0x18b493, 4) == struct.pack('<I', GLOBAL)
    packets = authored_packets(args.original_flight, source)
    constants = ((GLOBAL, struct.pack('<I', ROW)),)
    commands = create_hardware_probe(image, scratch, START, END, (RET,), constants)
    controls = [(-1, 0), (-2, 1), (0xf0008000, 4), (0x7fff, 4), (0, 0), (0, 1), (1, 1),
                (1, 3), (2, 3), (3, 3), (0x1a100002, 4), (0, -1)]
    inputs = [(material, 0) for material in packets] + controls
    cases = []
    for index, (material, count) in enumerate(inputs):
        initial, gp = setup_case(material, count, 0x91aa0230 if index != 12 else 0xfffffff0)
        native = original_case(image, scratch, initial, f'case_{index}', START, END, (RET,), constants, gp, INITIAL_XMM)
        for selected in (True, False):
            expected = native if selected else {**native, 'trace': [pc-0x3c0 for pc in native['trace']],
                                                 'stores': [[store[0]-0x3c0, *store[1:]] for store in native['stores']]}
            cases.append(dict(name=f'case_{index}_selected_{selected}', initial=[(addr, list(raw)) for addr, raw in initial],
                              gp=gp, xmm=INITIAL_XMM, selected_pcs=selected, expected=expected))
    pins = {path: sha(Path(path).read_bytes()) for path in (OWNER, HEADER)}
    probe, owner_pin = native_probe(Path(OWNER).read_text())
    cpp, binary, data = (scratch / name for name in ('verify.cpp', 'verify', 'cases.json'))
    cpp.write_text(probe)
    data.write_text(json.dumps(dict(cases=cases, constants=[(addr, list(raw)) for addr, raw in constants])))
    compile_command = ['c++', '-std=c++20', '-O2', '-frounding-math', '-ffp-contract=off', '-Iinclude', '-Isrc', str(cpp), '-o', str(binary)]
    exec_command = [str(binary), str(data)]
    subprocess.run(compile_command, check=True)
    subprocess.run(exec_command, check=True)
    assert all(sha(Path(path).read_bytes()) == pin for path, pin in pins.items())
    report = dict(passed=True, original_xbe_sha256=NEW_PIN, original_range=[START, END],
                  original_bytes_sha256=sha(image.read(START, END-START)), case_inputs=len(inputs),
                  authored_abi_samples=len(packets), cases=len(cases), chosen_profiles=['TU1.5 selected PC', 'canonical PC'],
                  instructions=sum(len(row['expected']['trace']) for row in cases),
                  stores=sum(len(row['expected']['stores']) for row in cases), source_probe_sha256=sha(source.read_bytes()),
                  source_sha256=pins, owner_sha256=owner_pin, exact_abi_and_memory=True, no_instruction_patches=True,
                  commands=commands + [compile_command, exec_command], scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
