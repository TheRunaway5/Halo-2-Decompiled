#!/usr/bin/env python3
"""Compare the prepared hit-fraction update to unchanged Xbox TU1.5 code."""

import argparse
import json
import os
from pathlib import Path
import struct

from native_projectile_quiet_collision_step_replacements import ENTRY, SPAN
from validate_native_projectile_response_selector_tu15 import (
    GP, HIT, INITIAL_GP, INITIAL_XMM, NEW_DEFAULT, NEW_PIN, SEED, STACK, XMM,
    Xbe, create_hardware_probe, original_case, sha, verify_prepared,
)


START, END = 0xfe855, 0xfe8ee
CANDIDATE = 'src/gameplay/weapons/native_tu15_projectile_collision_step.hpp'
INSTALLER = 'tools/native_projectile_quiet_collision_step_replacements.py'


def replay_authored(report, source, at_instruction, bindings):
    proof = json.loads(report.read_text())
    raw = source.read_bytes()
    assert sha(raw) == proof['source_sha256'] and proof['original_xbe_sha256'] == NEW_PIN
    fixture, final = raw.decode().split('\nscenarios=', 1)
    witness = final[:final.index('\nreport=')]
    marker = '  trace.append(hex(a))'
    assert fixture.count(marker) == 1
    fixture = fixture.replace(marker, marker + '\n' + at_instruction)
    exec(compile(fixture + '\nscenarios=' + witness, str(source), 'exec'), bindings)


def capture_authored(report, source):
    cases = []

    def capture(cpu, tag):
        gp = [cpu.reg_read(reg) for reg in GP]
        xmm = [list(struct.unpack('<4I', cpu.reg_read(reg).to_bytes(16, 'little'))) for reg in XMM]
        initial = [
            (STACK + 0x10, bytes(cpu.mem_read(gp[4] + 0x10, 12))),
            (STACK + 0x20, bytes(cpu.mem_read(gp[4] + 0x20, 4))),
            (STACK + 0xd0, bytes(cpu.mem_read(gp[4] + 0xd0, 4))),
            (STACK + 0xfc, bytes(cpu.mem_read(gp[4] + 0xfc, 4))),
            (HIT + 0x12c, bytes(cpu.mem_read(gp[5] + 0x12c, 4))),
            (SEED, bytes(cpu.mem_read(gp[6], 12))),
        ]
        gp[4:7] = STACK, HIT, SEED
        cases.append((f'{tag}_{len(cases)}', initial, gp, xmm))

    replay_authored(report, source, '  if a==0xfe855: capture_hit_fraction(g, rifle)',
                    {'capture_hit_fraction': capture})
    assert len(cases) == 12
    return cases


def controls(image):
    threshold, = struct.unpack('<f', image.read(0x456918, 4))
    gp = list(INITIAL_GP)
    gp[6] = SEED
    for fraction, metric in ((0., threshold), (.125, 0.), (.25, 2.), (.5, 2.), (1., threshold), (-0., 2.),
                             (-.125, 2.), (1.25, 0.), (float('nan'), float('nan'))):
        initial = [
            (STACK + 0x10, struct.pack('<3f', -12.25, 10.75, 200.1)),
            (STACK + 0x20, struct.pack('<f', 0.33)),
            (STACK + 0xd0, struct.pack('<f', fraction)),
            (STACK + 0xfc, struct.pack('<f', metric)),
            (HIT + 0x12c, struct.pack('<I', 0x40002380)),
            (SEED, struct.pack('<3f', 5.75, -3.5, 66.6)),
        ]
        yield f'fraction_{fraction}_metric_{metric}', initial, gp, INITIAL_XMM


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--original-flight', type=Path, required=True)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    source = args.original_flight.with_name('original-flight-probe.py')
    image = Xbe(NEW_DEFAULT)
    assert sha(image.data) == NEW_PIN
    constants = [(address, image.read(address, 4)) for address in (0x456918, 0x46a0d0)]
    hardware_commands = create_hardware_probe(image, scratch, START, END, (END,), constants)
    authored = capture_authored(args.original_flight, source)
    cases = []
    for name, initial, gp, xmm in [*authored, *controls(image)]:
        expected = original_case(image, scratch, initial, name, START, END, (END,), constants, gp, xmm)
        cases.append(dict(name=name, initial=[(addr, list(raw)) for addr, raw in initial], gp=gp,
                          xmm=xmm, expected=expected))
    prepared = verify_prepared(scratch, cases, constants, CANDIDATE, INSTALLER, ENTRY, SPAN,
                               'native_projectile_collision_step::run(s)', (END,), allow_literal_fallback=True)
    prepared['commands'] = hardware_commands + prepared['commands']
    report = dict(passed=True, original_xbe_sha256=NEW_PIN,
                  original_branch_sha256=sha(image.read(START, END - START)), original_range=[START, END],
                  cases=len(cases), authored_abi_samples=len(authored), source_probe_sha256=sha(source.read_bytes()),
                  instructions=sum(len(case['expected']['trace']) for case in cases),
                  stores=sum(len(case['expected']['stores']) for case in cases),
                  physical_cpu_x87_mxcsr_gp_and_xmm=True, no_instruction_patches=True,
                  scratch=str(scratch), retained_large_artifacts=[], **prepared)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
