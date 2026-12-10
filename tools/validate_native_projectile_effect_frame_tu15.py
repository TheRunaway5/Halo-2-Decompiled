#!/usr/bin/env python3
"""Compare the installed TU1.5 projectile effect-frame requests with Xbox code."""

import argparse
import json
import os
from pathlib import Path
import struct

from native_projectile_effect_frame_replacements import DETAIL, PHASES, span
from validate_native_projectile_collision_step_tu15 import replay_authored
from validate_native_projectile_response_selector_tu15 import (
    GP, HEADERS, HIT, INITIAL_GP, INITIAL_XMM, NEW_DEFAULT, NEW_PIN, POOL, ROW, STACK, XMM,
    Xbe, create_hardware_probe, original_case, sha, verify_prepared,
)


FRAME, BODY, GAME = STACK + 0x800, STACK + 0x1000, ROW
CANDIDATE = 'src/gameplay/weapons/native_tu15_projectile_effect_frame.hpp'
INSTALLER = 'tools/native_projectile_effect_frame_replacements.py'


def word(value):
    return struct.pack('<I', value & 0xffffffff)


def snapshots(report, source):
    cases = {entry: [] for entry in PHASES}

    def capture(cpu, pc, rifle):
        gp = [cpu.reg_read(reg) for reg in GP]
        xmm = [list(struct.unpack('<4I', cpu.reg_read(reg).to_bytes(16, 'little'))) for reg in XMM]
        read = lambda address, size: bytes(cpu.mem_read(address, size))
        initial = [(FRAME, read(gp[4], 0x60))]
        if pc == 0x100756:
            game, = struct.unpack('<I', read(0x4f3218, 4))
            initial.append((GAME, read(game, 0x10)))
        if pc == 0x100798:
            initial.append((BODY + 0x12c, read(gp[3] + 0x12c, 4)))
            gp[3] = BODY
        gp[4], gp[5] = FRAME, HIT
        rows = cases[f'{pc:x}']
        rows.append((f'{rifle}_{len(rows)}', initial, gp, xmm))

    replay_authored(report, source, '  if a in (0x100756,0x100798,0x1007ec): capture_frame(g, a, rifle)',
                    {'capture_frame': capture})
    counts = [len(rows) for rows in cases.values()]
    assert counts == [12, 12, 12], counts
    return cases


def controls():
    for index, (session, attached, effect, response) in enumerate((
        (1, -1, 0, 0), (4, -1, 0, 3), (4, 1, 0x20, 3), (5, 0, 0x10, 4), (4, 1, 0x30, 5),
    )):
        gp = list(INITIAL_GP)
        gp[3:6] = BODY, FRAME, HIT
        initial = [(FRAME + 0x38, struct.pack('<3f', -1.2, 2.6, .3)), (FRAME + 0x2c, word(3*12)),
                   (GAME + 0xc, bytes([session])), (FRAME + 0x10, word(response)),
                   (POOL + 0x44, word(HEADERS)), (HEADERS + 3*12 + 8, word(BODY)),
                   (BODY + 0xd4, word(attached)), (BODY + 0x12c, word(effect))]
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
    constants = ((0x4ecbd0, word(POOL)), (0x4f3218, word(GAME)), (0x474d1c, image.read(0x474d1c, 4)))
    results = {}
    for entry, (end_pc, name, _, _, _) in PHASES.items():
        work = scratch / entry
        work.mkdir()
        start, end = int(entry, 16), int(end_pc, 16)
        commands = create_hardware_probe(image, work, start, end, (end,), constants)
        cases = []
        for tag, initial, gp, xmm in [*authored[entry], *controls()]:
            expected = original_case(image, work, initial, tag, start, end, (end,), constants, gp, xmm)
            cases.append(dict(name=tag, initial=[(addr, list(raw)) for addr, raw in initial], gp=gp,
                              xmm=xmm, expected=expected))
        prepared = verify_prepared(work, cases, constants, CANDIDATE, INSTALLER, entry, span(entry, end_pc, name),
                                   f'{DETAIL}::{name}(s)', (end,), prepared_dir=scratch)
        prepared['commands'] = commands + prepared['commands']
        results[entry] = dict(original_range=[start, end], original_bytes_sha256=sha(image.read(start, end-start)),
                              cases=len(cases), authored_abi_samples=len(authored[entry]),
                              instructions=sum(len(case['expected']['trace']) for case in cases),
                              stores=sum(len(case['expected']['stores']) for case in cases), **prepared)
    report = dict(passed=True, phases=results, original_xbe_sha256=NEW_PIN,
                  source_probe_sha256=sha(source.read_bytes()), exact_abi_and_memory=True,
                  no_instruction_patches=True, scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
