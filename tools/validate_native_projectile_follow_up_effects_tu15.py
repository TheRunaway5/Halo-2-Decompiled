#!/usr/bin/env python3
"""Compare installed follow-up effect requests with original Xbox TU1.5."""

import argparse
import json
import os
from pathlib import Path
import struct

from native_projectile_follow_up_effects_replacements import DETAIL, PHASES, span
from validate_native_projectile_collision_step_tu15 import replay_authored
from validate_native_projectile_response_selector_tu15 import (
    GP, HEADERS, HIT, INITIAL_GP, INITIAL_XMM, NEW_DEFAULT, NEW_PIN, POOL, ROW, SEED, STACK, XMM,
    Xbe, create_hardware_probe, original_case, sha, verify_prepared,
)


FRAME, BODY, GAME = STACK + 0x800, STACK + 0x1000, SEED
CANDIDATE = 'src/gameplay/weapons/native_tu15_projectile_follow_up_effects.hpp'
INSTALLER = 'tools/native_projectile_follow_up_effects_replacements.py'
ALTERNATES = {'100a30': (0x100b25,), '100b25': (0x100a30, 0x100b85), '100b85': (0x100c21,)}


def word(value):
    return struct.pack('<I', value & 0xffffffff)


def backing(gp, frame, body, hit, game, tag):
    gp[4], gp[5] = FRAME, HIT
    struct.pack_into('<I', frame, 0x5c, BODY)
    struct.pack_into('<I', frame, 0x24, ROW)
    struct.pack_into('<I', frame, 0x2c, 3*12)
    return [(FRAME, bytes(frame)), (BODY, bytes(body)), (HIT, bytes(hit)), (GAME, bytes(game)),
            (ROW + 0xec, tag), (POOL + 0x44, word(HEADERS)), (HEADERS + 3*12 + 8, word(BODY))]


def snapshots(report, source):
    cases = {entry: [] for entry in PHASES}

    def capture(cpu, pc, rifle):
        gp = [cpu.reg_read(reg) for reg in GP]
        xmm = [list(struct.unpack('<4I', cpu.reg_read(reg).to_bytes(16, 'little'))) for reg in XMM]
        read = lambda address, size: bytes(cpu.mem_read(address, size))
        ptr = lambda address: int.from_bytes(read(address, 4), 'little')
        frame = bytearray(read(gp[4], 0x240))
        tag, = struct.unpack_from('<I', frame, 0x24)
        body, = struct.unpack_from('<I', frame, 0x5c)
        initial = backing(gp, frame, read(body, 0x132), read(gp[5], 0x5c),
                          read(ptr(0x4f3218), 0x10), read(tag + 0xec, 4))
        rows = cases[f'{pc:x}']
        rows.append((f'{rifle}_{len(rows)}', initial, gp, xmm))

    matches = ','.join('0x'+entry for entry in PHASES)
    replay_authored(report, source, f'  if a in ({matches}): capture_follow_up(g, a, rifle)',
                    {'capture_follow_up': capture})
    counts = [len(rows) for rows in cases.values()]
    assert counts == [12, 36, 36, 0, 12, 6], counts
    return cases


def controls():
    for index, (slot, slot_id, mode, attached, marker, zero, third, flag, response, kind) in enumerate((
        (0, -1, 1, -1, 0, 0, 0, 0, 5, 1), (1, 55, 1, -1, 0, 0, 0, 0x10, 5, 4),
        (2, -1, 1, 1, 1, 1, 0, 0x20, 3, 4), (2, 5, 4, 1, 1, 1, 0, 0, 0, 1),
        (2, 0, 1, 1, 0, 0, 1, 0x30, 4, 4), (2, -1, 1, 1, 1, 0, 1, 0, 3, 1),
    )):
        gp = list(INITIAL_GP)
        gp[3] = slot
        gp[0] &= 0xffffff00
        frame, body, hit, game = bytearray(0x240), bytearray(0x132), bytearray(0x5c), bytearray(0x10)
        struct.pack_into('<h', frame, 0x10, response)
        frame[0x1a], frame[0x1b], frame[0x20] = third, zero, marker
        struct.pack_into('<i', frame, 0xe8 + slot*4, slot_id)
        struct.pack_into('<I', frame, 0x22c, 0x16830221)
        struct.pack_into('<2f', frame, 0x1c, .375, .125)
        frame[0x20] = marker
        struct.pack_into('<IH', body, 0xc4, 0x12340101, 0x2234)
        struct.pack_into('<h', body, 0xc2, -3)
        struct.pack_into('<i', body, 0xd4, attached)
        struct.pack_into('<I', body, 0x12c, flag)
        struct.pack_into('<I', hit, 0, kind)
        struct.pack_into('<I', hit, 0x40, 0x23450002)
        struct.pack_into('<H', hit, 0x46, 0xc022)
        game[0xc] = mode
        yield f'control_{index}', backing(gp, frame, body, hit, game, word(0x95a07123)), gp, INITIAL_XMM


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
    constants = ((0x4f3218, word(GAME)), (0x4ecbd0, word(POOL)))
    results = {}
    for entry, (end_pc, name, _, _, _) in PHASES.items():
        work = scratch / entry
        work.mkdir()
        start, end = int(entry, 16), int(end_pc, 16)
        exits = (end, *ALTERNATES.get(entry, ()))
        commands = create_hardware_probe(image, work, start, end, exits, constants)
        cases = []
        for tag, initial, gp, xmm in [*authored[entry], *controls()]:
            expected = original_case(image, work, initial, tag, start, end, exits, constants, gp, xmm)
            cases.append(dict(name=tag, initial=[(addr, list(raw)) for addr, raw in initial], gp=gp,
                              xmm=xmm, expected=expected))
        prepared = verify_prepared(work, cases, constants, CANDIDATE, INSTALLER, entry, span(entry, end_pc),
                                   f'{DETAIL}::{name}(s)', exits, prepared_dir=scratch)
        prepared['commands'] = commands + prepared['commands']
        results[entry] = dict(original_range=[start, end], original_bytes_sha256=sha(image.read(start, end-start)),
                              cases=len(cases), authored_abi_samples=len(authored[entry]),
                              instructions=sum(len(case['expected']['trace']) for case in cases),
                              stores=sum(len(case['expected']['stores']) for case in cases),
                              exits=sorted({hex(case['expected']['route']) for case in cases}), **prepared)
    report = dict(passed=True, phases=results, original_xbe_sha256=NEW_PIN,
                  source_probe_sha256=sha(source.read_bytes()), exact_abi_and_memory=True,
                  no_instruction_patches=True, scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
