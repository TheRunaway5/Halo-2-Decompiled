#!/usr/bin/env python3
"""Compare native projectile material publication and incidence with Xbox TU1.5."""

import argparse
import json
import os
from pathlib import Path
import struct

from native_projectile_contact_material_replacements import DETAIL, PHASES, span
from validate_native_projectile_collision_step_tu15 import replay_authored
from validate_native_projectile_response_selector_tu15 import (
    GP, HIT, INITIAL_GP, INITIAL_XMM, NEW_DEFAULT, NEW_PIN, ROW, SEED, STACK, XMM,
    Xbe, create_hardware_probe, original_case, sha, verify_prepared,
)


BODY, FRAME = STACK + 0x1000, STACK + 0x800
CANDIDATE = 'src/gameplay/weapons/native_tu15_projectile_contact_material.hpp'
INSTALLER = 'tools/native_projectile_contact_material_replacements.py'


def snapshots(report, source):
    cases = {entry: [] for entry in PHASES}

    def capture(cpu, pc, rifle):
        gp = [cpu.reg_read(reg) for reg in GP]
        xmm = [list(struct.unpack('<4I', cpu.reg_read(reg).to_bytes(16, 'little'))) for reg in XMM]
        initial = [(FRAME, bytes(cpu.mem_read(gp[4], 0x100)))]
        gp[4] = FRAME
        if pc == 0xffe83:
            initial.extend([(BODY, bytes(cpu.mem_read(gp[3], 0x180))),
                            (HIT, bytes(cpu.mem_read(gp[5], 0x5c)))])
            gp[3], gp[5] = BODY, HIT
        if pc == 0xffeb9:
            initial.extend([(ROW, bytes(cpu.mem_read(gp[0], 0x40))),
                            (SEED, bytes(cpu.mem_read(gp[6], 12))),
                            (HIT + 0x28, bytes(cpu.mem_read(gp[7], 12)))])
            gp[0], gp[6], gp[7] = ROW, SEED, HIT + 0x28
        if pc == 0xfff39:
            gp[7] = HIT + 0x28
        if pc == 0xfff44:
            row, = struct.unpack_from('<I', initial[0][1], 0x14)
            initial[0] = (FRAME, initial[0][1][:0x14] + struct.pack('<I', ROW) + initial[0][1][0x18:])
            initial.append((ROW + 0x38, bytes(cpu.mem_read(row + 0x38, 4))))
        rows = cases[f'{pc:x}']
        rows.append((f'{rifle}_{len(rows)}', initial, gp, xmm))

    replay_authored(report, source, '  if a in (0xffe71,0xffe7d,0xffe83,0xffeb9,0xfff39,0xfff44): capture_material(g, a, rifle)',
                    {'capture_material': capture})
    counts = [len(cases[pc]) for pc in PHASES]
    assert counts == [4, 4, 12, 12, 12, 12], counts
    return cases


def controls(entry):
    for index, angular_noise in enumerate((-0., .11, -1.0, float('nan'))):
        gp = list(INITIAL_GP)
        gp[4] = FRAME
        initial = [(FRAME + 0xd8, struct.pack('<f', angular_noise))]
        xmm = [list(row) for row in INITIAL_XMM]
        xmm[1] = [0] * 4
        if entry == 'ffe83':
            gp[3], gp[5] = BODY, HIT
            initial.extend([(FRAME + 0x44, struct.pack('<I', 0x9180ffff + index)),
                            (FRAME + 0x24, struct.pack('<I', 0x1240f000 + index)),
                            (HIT + 0x28, struct.pack('<3f', -.125, .9, -3.5))])
        if entry == 'ffeb9':
            gp[0], gp[6], gp[7] = ROW, SEED, HIT + 0x28
            initial.extend([(ROW + 0x3c, struct.pack('<f', angular_noise)),
                            (SEED, struct.pack('<3f', -.25, 3.2, 1.625)),
                            (HIT + 0x28, struct.pack('<3f', -.125, .9, -3.5))])
        if entry == 'fff44':
            initial.extend([(FRAME + 0x14, struct.pack('<I', ROW)),
                            (ROW + 0x38, struct.pack('<f', angular_noise))])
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
    results = {}
    for entry, (end_pc, name, _, _) in PHASES.items():
        work = scratch / entry
        work.mkdir()
        start, end = int(entry, 16), int(end_pc, 16)
        extra_exit = {'ffeb9': 0xfff39, 'fff44': 0xfffb0}.get(entry)
        exits = (end, extra_exit) if extra_exit else (end,)
        constants = tuple((address, image.read(address, 4)) for address in (0x41c4cc, 0x46a0e8)) if entry == 'fff44' else ()
        commands = create_hardware_probe(image, work, start, end, exits, constants)
        cases = []
        for tag, initial, gp, xmm in [*authored[entry], *controls(entry)]:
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
                  scope='Contact material and normal publication, original lookup arguments and incidence through the angle-jitter gate.',
                  no_instruction_patches=True, scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
