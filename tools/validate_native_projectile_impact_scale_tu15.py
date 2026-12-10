#!/usr/bin/env python3
"""Compare the installed TU1.5 authored projectile impact-effect scale."""

import argparse
import json
import os
from pathlib import Path
import struct

from native_projectile_impact_scale_replacements import DETAIL, ENTRY, SPAN
from validate_native_projectile_collision_step_tu15 import replay_authored
from validate_native_projectile_response_selector_tu15 import (
    GP, INITIAL_GP, INITIAL_XMM, NEW_DEFAULT, NEW_PIN, ROW, STACK, XMM,
    Xbe, create_hardware_probe, original_case, sha, verify_prepared,
)


FRAME = STACK + 0x800
START, END = int(ENTRY, 16), 0x100756
CANDIDATE = 'src/gameplay/weapons/native_tu15_projectile_impact_scale.hpp'
INSTALLER = 'tools/native_projectile_impact_scale_replacements.py'


def snapshots(report, source):
    cases = []

    def capture(cpu, rifle):
        gp = [cpu.reg_read(reg) for reg in GP]
        xmm = [list(struct.unpack('<4I', cpu.reg_read(reg).to_bytes(16, 'little'))) for reg in XMM]
        frame = bytearray(cpu.mem_read(gp[4], 0x30))
        row, = struct.unpack_from('<I', frame, 0x14)
        struct.pack_into('<I', frame, 0x14, ROW)
        initial = [(FRAME, bytes(frame)), (ROW + 0x34, bytes(cpu.mem_read(row + 0x34, 2)))]
        gp[4] = FRAME
        cases.append((f'{rifle}_{len(cases)}', initial, gp, xmm))

    replay_authored(report, source, '  if a==0x10070c: capture_scale(g, rifle)', {'capture_scale': capture})
    assert len(cases) == 12, len(cases)
    return cases


def controls():
    for index, (mode, variance, captured) in enumerate(((0, .25, .75), (1, -2., .2), (1, .5, .2), (1, 4., .2),
                                                         (1, float('nan'), .2), (2, 2., .2), (-1, .5, .5))):
        gp = list(INITIAL_GP)
        gp[4] = FRAME
        xmm = [list(lanes) for lanes in INITIAL_XMM]
        xmm[3][0], xmm[4][0] = 0x00000000, 0x3f800000
        initial = [(FRAME + 0x14, struct.pack('<I', ROW)), (ROW + 0x34, struct.pack('<h', mode)),
                   (FRAME + 0x20, struct.pack('<f', variance)), (FRAME + 0x28, struct.pack('<f', captured))]
        yield f'control_{index}', initial, gp, xmm


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--original-flight', type=Path, required=True)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    source = args.original_flight.with_name('original-flight-probe.py')
    image = Xbe(NEW_DEFAULT)
    assert sha(image.data) == NEW_PIN
    authored = snapshots(args.original_flight, source)
    constants = ((0x46a7d4, image.read(0x46a7d4, 4)),)
    commands = create_hardware_probe(image, scratch, START, END, (END,), constants)
    cases = []
    for tag, initial, gp, xmm in [*authored, *controls()]:
        expected = original_case(image, scratch, initial, tag, START, END, (END,), constants, gp, xmm)
        cases.append(dict(name=tag, initial=[(addr, list(raw)) for addr, raw in initial], gp=gp,
                          xmm=xmm, expected=expected))
    prepared = verify_prepared(scratch, cases, constants, CANDIDATE, INSTALLER, ENTRY, SPAN,
                               f'{DETAIL}::select(s)', (END,))
    prepared['commands'] = commands + prepared['commands']
    report = dict(passed=True, original_xbe_sha256=NEW_PIN, original_range=[START, END],
                  original_bytes_sha256=sha(image.read(START, END-START)), authored_abi_samples=len(authored),
                  cases=len(cases), instructions=sum(len(row['expected']['trace']) for row in cases),
                  stores=sum(len(row['expected']['stores']) for row in cases), source_probe_sha256=sha(source.read_bytes()),
                  exact_abi_and_memory=True, no_instruction_patches=True, scratch=str(scratch), retained_large_artifacts=[], **prepared)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
