#!/usr/bin/env python3
"""Compare the installed direct projectile damage gates with Xbox TU1.5."""

import argparse
import json
import os
from pathlib import Path
import struct

from native_projectile_direct_damage_gate_replacements import DETAIL, PHASES, span
from validate_native_projectile_collision_step_tu15 import replay_authored
from validate_native_projectile_response_selector_tu15 import (
    GP, HEADERS, HIT, INITIAL_GP, INITIAL_XMM, NEW_DEFAULT, NEW_PIN, ROW, SEED, STACK, XMM,
    Xbe, create_hardware_probe, original_case, sha, verify_prepared,
)


FRAME, BODY, TARGET, GAME = STACK + 0x800, STACK + 0x1000, STACK + 0x1800, SEED
CANDIDATE = 'src/gameplay/weapons/native_tu15_projectile_direct_damage_gate.hpp'
INSTALLER = 'tools/native_projectile_direct_damage_gate_replacements.py'


def word(value):
    return struct.pack('<I', value & 0xffffffff)


def snapshots(report, source):
    cases = {entry: [] for entry in PHASES}

    def capture(cpu, pc, rifle):
        gp = [cpu.reg_read(reg) for reg in GP]
        xmm = [list(struct.unpack('<4I', cpu.reg_read(reg).to_bytes(16, 'little'))) for reg in XMM]
        read = lambda address, size: bytes(cpu.mem_read(address, size))
        game, = struct.unpack('<I', read(0x4f3218, 4))
        initial = [(HIT, read(gp[5], 0x5c)), (GAME, read(game, 0x10)),
                   (FRAME + 0x23c, read(gp[4] + 0x23c, 4)), (ROW + 0x14c, read(gp[7] + 0x14c, 4))]
        gp[4], gp[5], gp[7] = FRAME, HIT, ROW
        rows = cases[f'{pc:x}']
        rows.append((f'{rifle}_{len(rows)}', initial, gp, xmm))

    replay_authored(report, source, '  if a in (0xffc29,0xffca0): capture_gate(g, a, rifle)',
                    {'capture_gate': capture})
    counts = [len(rows) for rows in cases.values()]
    assert counts == [12, 12], counts
    return cases


def controls(entry):
    for index, (session, owner, object_type, tag, contact, flags, attached) in enumerate((
        (0xff, 1, 4, 1, 3, 0, 1), (6, 1, 4, 1, 3, 0, 1), (4, 2, 4, 1, 3, 0, 1),
        (4, 1, 1, 1, 3, 0, 1), (4, 1, 4, -1, 3, 0, 1), (4, 1, 4, 1, -1, 0, 1),
        (4, 1, 4, 1, 3, 0x2000, 1), (4, 1, 4, 1, 3, 0, -1),
        (1, 1, 4, 1, 3, 0, 1), (5, 1, 4, 1, 3, 0, 1),
    )):
        gp = list(INITIAL_GP)
        gp[1], gp[2] = HEADERS, 0x20 if index != 4 else 0
        gp[3:6], gp[7] = [BODY, FRAME, HIT], ROW
        initial = [(GAME + 0xc, bytes([session])), (FRAME + 0x23c, word(owner)), (HIT, word(object_type)),
                   (HIT + 0x40, word(0x12340000 | contact if contact >= 0 else contact)), (HIT + 0x46, b'\x03\xfa'),
                   (BODY + 0x12c, word(flags)), (HEADERS + 3*12 + 8, word(TARGET)),
                   (TARGET + 0xd4, word(attached)), (ROW + 0x14c, word(tag))]
        yield f'{entry}_control_{index}', initial, gp, INITIAL_XMM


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
    constants = ((0x4f3218, word(GAME)),)
    results = {}
    for entry, (end_pc, name, _, _) in PHASES.items():
        work = scratch / entry
        work.mkdir()
        start, end = int(entry, 16), int(end_pc, 16)
        exits = (end, 0xffd65, 0xffe83) if entry == 'ffca0' else (end, 0xffe83)
        commands = create_hardware_probe(image, work, start, end, exits, constants)
        cases = []
        for tag, initial, gp, xmm in [*authored[entry], *controls(entry)]:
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
