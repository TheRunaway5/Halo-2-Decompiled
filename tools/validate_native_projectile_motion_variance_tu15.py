#!/usr/bin/env python3
"""Compare the installed TU1.5 projectile motion-variance gates."""

import argparse
import json
import os
from pathlib import Path
import struct

from native_projectile_motion_variance_replacements import DETAIL, PHASES, span
from validate_native_projectile_collision_step_tu15 import replay_authored
from validate_native_projectile_response_selector_tu15 import (
    GP, HIT, INITIAL_GP, INITIAL_XMM, NEW_DEFAULT, NEW_PIN, ROW, SEED, STACK, XMM,
    Xbe, create_hardware_probe, original_case, sha, verify_prepared,
)


FRAME = STACK + 0x800
CANDIDATE = 'src/gameplay/weapons/native_tu15_projectile_motion_variance.hpp'
INSTALLER = 'tools/native_projectile_motion_variance_replacements.py'


def snapshots(report, source):
    cases = {entry: [] for entry in PHASES}

    def capture(cpu, pc, rifle):
        gp = [cpu.reg_read(reg) for reg in GP]
        xmm = [list(struct.unpack('<4I', cpu.reg_read(reg).to_bytes(16, 'little'))) for reg in XMM]
        word = bytes(cpu.mem_read(gp[4] + 0x14, 4))
        row, = struct.unpack('<I', word)
        initial = [(FRAME + 0x14, struct.pack('<I', ROW)), (ROW + 0x38, bytes(cpu.mem_read(row + 0x38, 8)))]
        if pc == 0x1006af:
            initial.append((HIT, bytes(cpu.mem_read(gp[6], 12))))
            gp[6] = HIT
        gp[4] = FRAME
        rows = cases[f'{pc:x}']
        rows.append((f'{rifle}_{len(rows)}', initial, gp, xmm))

    replay_authored(report, source, '  if a in (0x10050b,0x100533,0x1006af): capture_variance(g, a, rifle)',
                    {'capture_variance': capture})
    counts = [len(rows) for rows in cases.values()]
    assert counts == [12, 12, 6], counts
    return cases


def controls(entry):
    for index, amount in enumerate((0., .25, -.25, float('nan'), -0.)):
        gp = list(INITIAL_GP)
        gp[4] = FRAME
        xmm = [list(lanes) for lanes in INITIAL_XMM]
        xmm[5] = [0, 0, 0, 0]
        initial = [(FRAME + 0x14, struct.pack('<I', ROW)), (ROW + 0x38, struct.pack('<2f', amount, amount))]
        if entry == '1006af':
            gp[6] = HIT
            initial.append((HIT, struct.pack('<3f', amount, 12.5, -.625)))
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
    default = image.read(0x474d04, 4)
    default_ptr, = struct.unpack('<I', default)
    constants = ((0x4f3cd8, struct.pack('<I', SEED)), (0x474d04, default), (default_ptr, image.read(default_ptr, 12)))
    child_ret = image.read(0x14903f, 3)
    assert child_ret == b'\xc2\x08\x00'
    results = {}
    for entry, (end_pc, name, _, _) in PHASES.items():
        work = scratch / entry
        work.mkdir()
        start, end = int(entry, 16), int(end_pc, 16)
        alternate = {'100533': 0x1005c9, '1006af': 0x10050b}.get(entry)
        exits = (end, alternate) if alternate else (end,)
        provider = ((0x148e20, child_ret),) if entry == '10050b' else ()
        commands = create_hardware_probe(image, work, start, end, exits, constants, providers=provider)
        cases = []
        for tag, initial, gp, xmm in [*authored[entry], *controls(entry)]:
            expected = original_case(image, work, initial, tag, start, end, exits, constants, gp, xmm,
                                     providers=provider)
            cases.append(dict(name=tag, initial=[(addr, list(raw)) for addr, raw in initial], gp=gp,
                              xmm=xmm, expected=expected))
        callback = (f'{DETAIL}::{name}(s, [](WorldState &live) {{live.pop();live.gp[4] += 8u;}});\n'
                    f'return {end:#x}u;') if provider else None
        prepared = verify_prepared(work, cases, constants, CANDIDATE, INSTALLER, entry, span(entry, end_pc),
                                   f'{DETAIL}::{name}(s', exits, prepared_dir=scratch, probe_branch=callback)
        prepared['commands'] = commands + prepared['commands']
        results[entry] = dict(original_range=[start, end], original_bytes_sha256=sha(image.read(start, end-start)),
                              cases=len(cases), authored_abi_samples=len(authored[entry]),
                              instructions=sum(len(case['expected']['trace']) for case in cases),
                              stores=sum(len(case['expected']['stores']) for case in cases),
                              rotation_calls=sum(0x10052b in case['expected']['trace'] for case in cases),
                              exits=sorted({hex(case['expected']['route']) for case in cases}), **prepared)
    report = dict(passed=True, phases=results, original_xbe_sha256=NEW_PIN,
                  source_probe_sha256=sha(source.read_bytes()), exact_abi_and_memory=True,
                  external_148e20_boundary='Authenticated RET 8 only. Production calls the same selected rotation provider.',
                  no_instruction_patches=True, scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
