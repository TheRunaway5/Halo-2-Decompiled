#!/usr/bin/env python3
"""Compare installed FFA60 contact finalization with original Xbox TU1.5."""

import argparse
import json
import os
from pathlib import Path
import struct

from native_projectile_contact_finalization_replacements import DETAIL, ENTRY, SPAN
from validate_native_projectile_collision_step_tu15 import replay_authored
from validate_native_projectile_response_selector_tu15 import (
    GP, HEADERS, HIT, INITIAL_GP, INITIAL_XMM, NEW_DEFAULT, NEW_PIN, POOL, ROW, SEED, STACK, XMM,
    Xbe, create_hardware_probe, original_case, sha, verify_prepared,
)


FRAME, BODY, GAME = STACK + 0x800, STACK + 0x1000, SEED
START, END, RET, ATTACH = int(ENTRY, 16), 0x100d03, 0x100d08, 0x102560
CANDIDATE = 'src/gameplay/weapons/native_tu15_projectile_contact_finalization.hpp'
INSTALLER = 'tools/native_projectile_contact_finalization_replacements.py'


def word(value):
    return struct.pack('<I', value & 0xffffffff)


def backing(gp, frame, hit, body, game):
    gp[4], gp[5] = FRAME, HIT
    struct.pack_into('<I', frame, 0x2c, 3*12)
    struct.pack_into('<I', frame, 0x228, RET)
    struct.pack_into('<I', frame, 0x234, ROW)
    return [(FRAME, bytes(frame)), (HIT, bytes(hit)), (BODY, bytes(body)), (GAME, bytes(game)),
            (POOL + 0x44, word(HEADERS)), (HEADERS + 3*12 + 8, word(BODY))]


def snapshots(report, source):
    cases = []

    def capture(cpu, rifle):
        gp = [cpu.reg_read(reg) for reg in GP]
        xmm = [list(struct.unpack('<4I', cpu.reg_read(reg).to_bytes(16, 'little'))) for reg in XMM]
        read = lambda address, size: bytes(cpu.mem_read(address, size))
        ptr = lambda address: int.from_bytes(read(address, 4), 'little')
        frame = bytearray(read(gp[4], 0x248))
        headers = ptr(ptr(0x4ecbd0) + 0x44)
        index, = struct.unpack_from('<I', frame, 0x2c)
        body = read(ptr(headers + index + 8), 0x132)
        initial = backing(gp, frame, read(gp[5], 0x5c), body, read(ptr(0x4f3218), 0x10))
        cases.append((f'{rifle}_{len(cases)}', initial, gp, xmm))

    replay_authored(report, source, '  if a==0x100c21: capture_finalization(g, rifle)',
                    {'capture_finalization': capture})
    assert len(cases) == 12, len(cases)
    return cases


def controls():
    for index, (response, counter, session, attached, hit_kind) in enumerate((
        (-1, 0, 1, -1, 1), (7, 0, 1, -1, 1), (0, 0, 1, -1, 1), (0, 2, 1, -1, 1),
        (1, -1, 1, -1, 1), (1, 2, 1, -1, 1), (6, 0, 1, -1, 1), (6, 6, 1, -1, 1),
        (3, 0, 4, 1, 4), (3, 0, 4, -1, 4), (3, 0, 1, 1, 1), (3, 0, 1, 1, 4),
        (2, 0, 1, -1, 1), (4, 0, 1, -1, 1), (5, 0, 1, -1, 1),
    )):
        gp = list(INITIAL_GP)
        frame, body, hit, game = bytearray(0x248), bytearray(0x132), bytearray(0x5c), bytearray(0x10)
        frame[:0x10] = struct.pack('<4I', 9, 0xdeadcafe, 13, 16)
        struct.pack_into('<h', frame, 0x10, response)
        struct.pack_into('<I', frame, 0x23c, 0x70f00003)
        struct.pack_into('<i', body, 0xd4, attached)
        struct.pack_into('<h', body, 0x130, counter)
        struct.pack_into('<I', hit, 0, hit_kind)
        struct.pack_into('<I', hit, 0x40, 0x12340003)
        struct.pack_into('<H', hit, 0x46, 0xf203)
        game[0xc] = session
        yield f'control_{index}', backing(gp, frame, hit, body, game), gp, INITIAL_XMM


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
    constants = ((0x4ecbd0, word(POOL)), (0x4f3218, word(GAME)), (0x100d20, image.read(0x100d20, 28)))
    ret = image.read(0x102732, 3)
    assert ret == b'\xc2\x10\x00'
    providers = ((ATTACH, ret),)
    commands = create_hardware_probe(image, scratch, START, END, (RET,), constants, providers=providers)
    cases = []
    for tag, initial, gp, xmm in [*authored, *controls()]:
        expected = original_case(image, scratch, initial, tag, START, END, (RET,), constants, gp, xmm,
                                 providers=providers)
        cases.append(dict(name=tag, initial=[(addr, list(raw)) for addr, raw in initial], gp=gp,
                          xmm=xmm, expected=expected))
    call = f'{DETAIL}::complete(s,'
    callback = (call + ' [](auto target) { return target; }, '
                '[](WorldState &live) { live.pop(); live.gp[4] += 16u; });\n' + f'return {RET:#x}u;')
    result = verify_prepared(scratch, cases, constants, CANDIDATE, INSTALLER, ENTRY, SPAN, call,
                             (RET,), probe_branch=callback)
    result['commands'] = commands + result['commands']
    report = dict(passed=True, original_xbe_sha256=NEW_PIN, original_range=[START, END], cases=len(cases),
                  original_bytes_sha256=sha(image.read(START, END-START)), authored_abi_samples=len(authored),
                  child_calls=sum(0x100cf1 in row['expected']['trace'] for row in cases),
                  instructions=sum(len(row['expected']['trace']) for row in cases),
                  stores=sum(len(row['expected']['stores']) for row in cases), source_probe_sha256=sha(source.read_bytes()),
                  external_102560_boundary='Authenticated RET 16 only. Production calls the actual selected attach helper.',
                  exact_abi_and_memory=True, no_instruction_patches=True, scratch=str(scratch), retained_large_artifacts=[], **result)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
