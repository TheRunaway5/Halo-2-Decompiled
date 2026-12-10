#!/usr/bin/env python3
"""Compare native projectile impact presentation dispatch with Xbox TU1.5."""

import argparse
import json
import os
from pathlib import Path
import struct

from native_projectile_impact_presentation_replacements import DETAIL, ENTRY, SPAN
from validate_native_projectile_collision_step_tu15 import replay_authored
from validate_native_projectile_response_selector_tu15 import (
    GP, HEADERS, HIT, INITIAL_GP, INITIAL_XMM, NEW_DEFAULT, NEW_PIN, POOL, ROW, SEED, STACK, XMM,
    Xbe, create_hardware_probe, original_case, sha, verify_prepared,
)


FRAME, BODY, GAME = STACK + 0x800, STACK + 0x1000, SEED
START, END, RET, CHILD = int(ENTRY, 16), 0x1028a6, 0x1028a8, 0x18b1d0
CANDIDATE = 'src/gameplay/weapons/native_tu15_projectile_impact_presentation.hpp'
INSTALLER = 'tools/native_projectile_impact_presentation_replacements.py'


def word(value):
    return struct.pack('<I', value & 0xffffffff)


def backing(gp, frame, row, game, body):
    original = gp[0]
    gp[4] = FRAME
    if original != 0xffffffff:
        gp[0] = (original & 0xffff0000) | 3
    struct.pack_into('<I', frame, 0, RET)
    struct.pack_into('<I', frame, 8, ROW)
    return [(FRAME, bytes(frame)), (ROW, bytes(row)), (GAME, game), (BODY, bytes(body)),
            (POOL + 0x44, word(HEADERS)), (HEADERS + 3*12 + 8, word(BODY))]


def snapshots(report, source):
    cases = []

    def capture(cpu, rifle):
        gp = [cpu.reg_read(reg) for reg in GP]
        xmm = [list(struct.unpack('<4I', cpu.reg_read(reg).to_bytes(16, 'little'))) for reg in XMM]
        read = lambda address, size: bytes(cpu.mem_read(address, size))
        ptr = lambda address: int.from_bytes(read(address, 4), 'little')
        frame = bytearray(read(gp[4], 0x30))
        row = read(ptr(gp[4] + 8), 0x5c)
        game = read(ptr(0x4f3218), 0x10)
        body = bytes(0xd8)
        if gp[0] != 0xffffffff:
            header = ptr(ptr(0x4ecbd0) + 0x44) + (gp[0] & 0xffff)*12
            body = read(ptr(header + 8), len(body))
        cases.append((f'{rifle}_{len(cases)}', backing(gp, frame, row, game, body), gp, xmm))

    replay_authored(report, source, '  if a==0x1027d0: capture_presentation(g, rifle)',
                    {'capture_presentation': capture})
    assert len(cases) == 12
    return cases


def controls():
    for tag, owner, mode, session, attached, null_outputs in (
        (5, -1, 2, 1, -1, False), (6, 0x12340003, 0, 1, 0, False),
        (7, 0x12340003, 2, 4, 0, False), (8, 0x12340003, 2, 1, -1, False),
        (9, 0x12340003, 2, 1, 0, False), (-1, -1, 2, 1, -1, True),
        (-1, -1, 2, 1, -1, False),
    ):
        gp = list(INITIAL_GP)
        gp[0] = owner & 0xffffffff
        offsets = [0] * 6 if null_outputs else [HIT + i*8 for i in range(6)]
        gp[1], gp[2], gp[7] = offsets[:3]
        frame = bytearray(0x30)
        struct.pack_into('<III', frame, 0x14, *offsets[3:])
        row = bytearray(0x5c)
        struct.pack_into('<I', row, 0x58, tag & 0xffffffff)
        game = struct.pack('<III B3x', 0, 0, mode, session)
        body = bytearray(0xd8)
        struct.pack_into('<I', body, 0xd4, attached & 0xffffffff)
        yield f'control_{tag}_{null_outputs}', backing(gp, frame, row, game, body), gp, INITIAL_XMM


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
    constants = ((0x4ecbd0, word(POOL)), (0x4f3218, word(GAME)), (0x48a0b0, image.read(0x48a0b0, 2)))
    child_ret = image.read(0x18b3cf, 3)
    assert child_ret == b'\xc2\x30\x00'
    commands = create_hardware_probe(image, scratch, START, END, (RET,), constants, providers=((CHILD, child_ret),))
    cases = []
    for tag, initial, gp, xmm in [*authored, *controls()]:
        expected = original_case(image, scratch, initial, tag, START, END, (RET,), constants, gp, xmm,
                                 providers=((CHILD, child_ret),))
        cases.append(dict(name=tag, initial=[(addr, list(raw)) for addr, raw in initial], gp=gp,
                          xmm=xmm, expected=expected))
    callback = (f'{DETAIL}::run(s, [](WorldState &live) {{live.pop();live.gp[4] += 48u;}});\n'
                f'return {RET:#x}u;')
    prepared = verify_prepared(scratch, cases, constants, CANDIDATE, INSTALLER, ENTRY, SPAN,
                               f'{DETAIL}::run(s,', (RET,), probe_branch=callback)
    prepared['commands'] = commands + prepared['commands']
    report = dict(passed=True, original_xbe_sha256=NEW_PIN, cases=len(cases), authored_abi_samples=len(authored),
                  effect_dispatches=sum(0x102850 in case['expected']['trace'] for case in cases),
                  instructions=sum(len(case['expected']['trace']) for case in cases),
                  stores=sum(len(case['expected']['stores']) for case in cases),
                  original_range=[START, END], original_bytes_sha256=sha(image.read(START, END-START)),
                  source_probe_sha256=sha(source.read_bytes()), exact_abi_and_memory=True,
                  external_18b1d0_boundary='Authenticated RET 48 only. Production calls the original presentation provider at the same boundary.',
                  no_instruction_patches=True, scratch=str(scratch), retained_large_artifacts=[], **prepared)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
