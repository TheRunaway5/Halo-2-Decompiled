#!/usr/bin/env python3
"""Compare the prepared impact speed and direction with Xbox TU1.5."""

import argparse
import json
import os
from pathlib import Path
import struct

from native_projectile_incident_vector_replacements import ENTRY, SPAN
from validate_native_projectile_collision_step_tu15 import replay_authored
from validate_native_projectile_response_selector_tu15 import (
    GP, INITIAL_GP, INITIAL_XMM, NEW_DEFAULT, NEW_PIN, SEED, STACK, XMM,
    Xbe, create_hardware_probe, original_case, sha, verify_prepared,
)


START, END = 0xffabb, 0xffb58
CANDIDATE = 'src/gameplay/weapons/native_tu15_projectile_incident_vector.hpp'
INSTALLER = 'tools/native_projectile_incident_vector_replacements.py'


def snapshots(report, probe):
    cases = []

    def capture(cpu, rifle):
        gp = [cpu.reg_read(reg) for reg in GP]
        xmm = [list(struct.unpack('<4I', cpu.reg_read(reg).to_bytes(16, 'little'))) for reg in XMM]
        input_memory = [(STACK, bytes(cpu.mem_read(gp[4], 0x100))), (SEED, bytes(cpu.mem_read(gp[0], 12)))]
        gp[0], gp[4] = SEED, STACK
        cases.append((f'{rifle}_{len(cases)}', input_memory, gp, xmm))

    replay_authored(report, probe, '  if a==0xffabb: capture_incident(g, rifle)', {'capture_incident': capture})
    assert len(cases) == 12
    return cases


def controls(image):
    cut, = struct.unpack('<f', image.read(0x46a0ec, 4))
    gp = list(INITIAL_GP)
    gp[0] = SEED
    for index, velocity in enumerate(((0., 0., 0.), (-0., 0., -0.), (cut/2, 0., 0.), (cut, 0., 0.),
                                      (2*cut, 0., 0.), (960., 720., 0.), (-800.125, 800., -400.),
                                      (1e-20, -1e-30, 0.), (32000.2, -14400.1, 60000.))):
        initial = [(STACK + 0x38, struct.pack('<f', velocity[0])), (SEED, struct.pack('<3f', *velocity))]
        yield f'control_{index}', initial, gp, INITIAL_XMM


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--original-flight', type=Path, required=True)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    source = args.original_flight.with_name('original-flight-probe.py')
    image = Xbe(NEW_DEFAULT)
    assert sha(image.data) == NEW_PIN
    constants = ((0x46a0d0, image.read(0x46a0d0, 0x20)),)
    commands = create_hardware_probe(image, scratch, START, END, (END,), constants)
    authored = snapshots(args.original_flight, source)
    cases = []
    for name, initial, gp, xmm in [*authored, *controls(image)]:
        expected = original_case(image, scratch, initial, name, START, END, (END,), constants, gp, xmm)
        cases.append(dict(name=name, initial=[(addr, list(raw)) for addr, raw in initial], gp=gp,
                          xmm=xmm, expected=expected))
    prepared = verify_prepared(scratch, cases, constants, CANDIDATE, INSTALLER, ENTRY, SPAN, '::normalize(s)', (END,))
    prepared['commands'] = commands + prepared['commands']
    report = dict(passed=True, original_xbe_sha256=NEW_PIN, original_range=[START, END],
                  original_bytes_sha256=sha(image.read(START, END-START)), cases=len(cases),
                  authored_abi_samples=len(authored), source_probe_sha256=sha(source.read_bytes()),
                  instructions=sum(len(case['expected']['trace']) for case in cases),
                  stores=sum(len(case['expected']['stores']) for case in cases),
                  exact_abi_and_memory=True, physically_compared_x87=True,
                  no_instruction_patches=True, scratch=str(scratch), retained_large_artifacts=[], **prepared)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
