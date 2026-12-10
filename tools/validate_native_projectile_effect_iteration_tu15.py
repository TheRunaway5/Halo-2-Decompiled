#!/usr/bin/env python3
"""Compare the installed projectile impact effect iteration with Xbox TU1.5."""

import argparse
import json
import os
from pathlib import Path
import struct

from native_projectile_effect_iteration_replacements import DETAIL, PHASES, span
from validate_native_projectile_collision_step_tu15 import replay_authored
from validate_native_projectile_response_selector_tu15 import (
    GP, INITIAL_GP, INITIAL_XMM, NEW_DEFAULT, NEW_PIN, ROW, STACK, XMM,
    Xbe, create_hardware_probe, original_case, sha, verify_prepared,
)


FRAME = STACK + 0x800
CANDIDATE = 'src/gameplay/weapons/native_tu15_projectile_effect_iteration.hpp'
INSTALLER = 'tools/native_projectile_effect_iteration_replacements.py'
ALTERNATES = {'1008e2': (0x100c21,), '100902': (0x100b85,), '100922': (0x100996,),
              '100996': (0x100922, 0x100a20)}


def word(value):
    return struct.pack('<I', value & 0xffffffff)


def snapshots(report, source):
    cases = {entry: [] for entry in PHASES}

    def capture(cpu, pc, rifle):
        gp = [cpu.reg_read(reg) for reg in GP]
        xmm = [list(struct.unpack('<4I', cpu.reg_read(reg).to_bytes(16, 'little'))) for reg in XMM]
        frame = bytearray(cpu.mem_read(gp[4], 0x100))
        extra = []
        if pc == 0x100996:
            tag, = struct.unpack_from('<I', frame, 0x24)
            struct.pack_into('<I', frame, 0x24, ROW)
            extra.append((ROW + 0x144, bytes(cpu.mem_read(tag + 0x144, 4))))
        gp[4] = FRAME
        rows = cases[f'{pc:x}']
        rows.append((f'{rifle}_{len(rows)}', [(FRAME, bytes(frame)), *extra], gp, xmm))

    replay_authored(report, source, '  if a in (0x1008e2,0x100902,0x100922,0x100996): capture_iteration(g, a, rifle)',
                    {'capture_iteration': capture})
    counts = [len(rows) for rows in cases.values()]
    assert counts == [0, 12, 36, 36], counts
    return cases


def controls():
    for index, (session, zero, adhere, angle, effect, slot, secondary) in enumerate((
        (0, 0, 0, .35, -1, 0, 10), (0, 1, 1, -.1, 5, 1, 11), (1, 1, 0, .0, -1, 2, 9),
        (0, 0, 1, float('nan'), 2, 2, -1), (1, 0, 0, 1.0, 4, 0, -1),
    )):
        gp = list(INITIAL_GP)
        gp[4], gp[7] = FRAME, slot
        initial = [(FRAME + 0x33, bytes([session])), (FRAME + 0x1b, bytes([zero])),
                   (FRAME + 0x1a, bytes([adhere])), (FRAME + 0x58, struct.pack('<f', angle)),
                   (FRAME + 0x2c, word(36)), (FRAME + 0xf4 + slot*4, word(effect)),
                   (FRAME + 0x24, word(ROW)), (ROW + 0x144, word(secondary))]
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
    authored = snapshots(args.original_flight, source)
    constants = ((0x46a130, image.read(0x46a130, 4)),)
    results = {}
    for entry, (end_pc, name, _, _) in PHASES.items():
        work = scratch / entry
        work.mkdir()
        start, end = int(entry, 16), int(end_pc, 16)
        exits = (end, *ALTERNATES[entry])
        commands = create_hardware_probe(image, work, start, end, exits, constants)
        cases = []
        for tag, initial, gp, xmm in [*authored[entry], *controls()]:
            expected = original_case(image, work, initial, tag, start, end, exits, constants, gp, xmm)
            cases.append(dict(name=tag, initial=[(addr, list(raw)) for addr, raw in initial], gp=gp,
                              xmm=xmm, expected=expected))
        prepared = verify_prepared(work, cases, constants, CANDIDATE, INSTALLER, entry, span(entry, end_pc, name),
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
