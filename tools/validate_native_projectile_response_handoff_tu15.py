#!/usr/bin/env python3
"""Compare post-response event and point publication against Xbox TU1.5."""

import argparse
import json
import os
from pathlib import Path
import struct

from native_projectile_response_handoff_replacements import DETAIL, PHASES, span
from validate_native_projectile_collision_step_tu15 import replay_authored
from validate_native_projectile_response_selector_tu15 import (
    GP, HIT, INITIAL_GP, INITIAL_XMM, NEW_DEFAULT, NEW_PIN, ROW, SEED, STACK, XMM,
    Xbe, create_hardware_probe, original_case, sha, verify_prepared,
)


FRAME, GAME, RESULT = STACK + 0x800, ROW, SEED
CANDIDATE = 'src/gameplay/weapons/native_tu15_projectile_response_handoff.hpp'
INSTALLER = 'tools/native_projectile_response_handoff_replacements.py'


def word(value):
    return struct.pack('<I', value)


def snapshots(report, source):
    cases = {entry: [] for entry in PHASES}

    def capture(cpu, pc, rifle):
        gp = [cpu.reg_read(reg) for reg in GP]
        xmm = [list(struct.unpack('<4I', cpu.reg_read(reg).to_bytes(16, 'little'))) for reg in XMM]
        read = lambda address, size: bytes(cpu.mem_read(address, size))
        initial = [(HIT, read(gp[5], 0x5c))]
        if pc == 0x100192:
            game, = struct.unpack('<I', read(0x4f3218, 4))
            initial.append((GAME, read(game, 0x14)))
        else:
            destination, = struct.unpack('<I', read(gp[4] + 0x234, 4))
            initial.extend([(FRAME + 0x10, read(gp[4] + 0x10, 4)), (FRAME + 0x234, word(RESULT)),
                            (RESULT, read(destination, 12))])
        gp[4], gp[5] = FRAME, HIT
        rows = cases[f'{pc:x}']
        rows.append((f'{rifle}_{len(rows)}', initial, gp, xmm))

    replay_authored(report, source, '  if a in (0x100192,0x1002c1): capture_handoff(g, a, rifle)',
                    {'capture_handoff': capture})
    assert [len(rows) for rows in cases.values()] == [12, 12]
    return cases


def controls(entry):
    gp = list(INITIAL_GP)
    gp[4], gp[5] = FRAME, HIT
    if entry == '100192':
        for mode, kind, bits in ((4, 1, 8), (1, 1, 8), (1, 3, 8), (1, 4, 8), (1, 3, 0), (1, 1, 0)):
            initial = [(GAME + 0xc, bytes((mode,))), (HIT, word(kind)), (HIT + 0x58, bytes((bits,)))]
            yield f'control_{mode}_{kind}_{bits}', initial, gp, INITIAL_XMM
    else:
        for response in (2, 4, 5, 0xfff10002):
            initial = [(FRAME + 0x234, word(RESULT)), (FRAME + 0x10, word(response)),
                       (HIT + 8, struct.pack('<3f', -1.05, .625, 15.125))]
            yield f'control_{response}', initial, gp, INITIAL_XMM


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
    for entry, (end_pc, alternate, name, _, _, _) in PHASES.items():
        work = scratch / entry
        work.mkdir()
        start, end = int(entry, 16), int(end_pc, 16)
        exits = (end, int(alternate, 16))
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
