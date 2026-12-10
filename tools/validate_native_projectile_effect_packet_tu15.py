#!/usr/bin/env python3
"""Compare the installed impact-effect packet with the original Xbox TU1.5."""

import argparse
import json
import os
from pathlib import Path
import struct

from native_projectile_effect_packet_replacements import DETAIL, PHASES, span
from validate_native_projectile_collision_step_tu15 import replay_authored
from validate_native_projectile_response_selector_tu15 import (
    GP, INITIAL_GP, INITIAL_XMM, NEW_DEFAULT, NEW_PIN, ROW, STACK, XMM,
    Xbe, create_hardware_probe, original_case, sha, verify_prepared,
)


FRAME, GAME = STACK + 0x800, ROW
CANDIDATE = 'src/gameplay/weapons/native_tu15_projectile_effect_packet.hpp'
INSTALLER = 'tools/native_projectile_effect_packet_replacements.py'


def snapshots(report, source):
    cases = {entry: [] for entry in PHASES}

    def capture(cpu, pc, rifle):
        gp = [cpu.reg_read(reg) for reg in GP]
        xmm = [list(struct.unpack('<4I', cpu.reg_read(reg).to_bytes(16, 'little'))) for reg in XMM]
        read = lambda address, size: bytes(cpu.mem_read(address, size))
        initial = [(FRAME, read(gp[4], 0x188))]
        if pc == 0x10083f:
            meta, = struct.unpack('<I', read(0x4f3218, 4))
            initial.append((GAME, read(meta, 0x10)))
        gp[4] = FRAME
        rows = cases[f'{pc:x}']
        rows.append((f'{rifle}_{len(rows)}', initial, gp, xmm))

    replay_authored(report, source, '  if a in (0x100803,0x10083f): capture_packet(g, a, rifle)',
                    {'capture_packet': capture})
    counts = [len(rows) for rows in cases.values()]
    assert counts == [12, 12], counts
    return cases


def controls():
    for index, (a, b, mode) in enumerate(((-1., 2., 1), (.25, .75, 4), (1.25, -.1, 4), (float('nan'), -0., 1))):
        gp = list(INITIAL_GP)
        gp[4] = FRAME
        xmm = [list(lanes) for lanes in INITIAL_XMM]
        xmm[3][0], xmm[4][0] = 0x00000000, 0x3f800000
        initial = [(FRAME + 0x1c, struct.pack('<f', a)), (FRAME + 0x34, struct.pack('<f', b)),
                   (GAME + 0xc, bytes([mode]))]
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
    constants = ((0x4f3218, struct.pack('<I', GAME)),)
    results = {}
    for entry, (end_pc, name, _, _, _) in PHASES.items():
        work = scratch / entry
        work.mkdir()
        start, end = int(entry, 16), int(end_pc, 16)
        exits = (end, 0x100902) if entry == '10083f' else (end,)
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
