#!/usr/bin/env python3
"""Compare the two prepared impact-context phases with Xbox TU1.5."""

import argparse
import json
import os
from pathlib import Path
import struct

from native_projectile_impact_context_replacements import PHASES, span
from validate_native_projectile_collision_step_tu15 import replay_authored
from validate_native_projectile_response_selector_tu15 import (
    GP, HEADERS, HIT, INITIAL_GP, INITIAL_XMM, NEW_DEFAULT, NEW_PIN, POOL, ROW, SEED, STACK, XMM,
    Xbe, create_hardware_probe, original_case, sha, verify_prepared,
)


ENTRY_STACK, BODY = STACK + 0x800, STACK + 0x1000
CANDIDATE = 'src/gameplay/weapons/native_tu15_projectile_impact_context.hpp'
INSTALLER = 'tools/native_projectile_impact_context_replacements.py'


def u32(value):
    return struct.pack('<I', value)


def entry_fixture(gp, frame, object_id, tag, material, incident):
    gp[0], gp[4] = SEED, ENTRY_STACK
    object_id = (object_id & 0xffff0000) | 3
    tag = (tag & 0xffff0000) | 2
    return [
        (ENTRY_STACK - 0x228, frame), (ENTRY_STACK + 4, u32(object_id)), (ENTRY_STACK + 8, u32(HIT)),
        (POOL + 0x44, u32(HEADERS)), (HEADERS + 3 * 12 + 8, u32(BODY)),
        (BODY, u32(tag)), (ROW + 2 * 16 + 8, u32(ROW + 0x300)),
        (HIT + 0x24, material), (SEED, incident),
    ]


def capture_authored(report, source):
    cases = {entry: [] for entry in PHASES}

    def capture(cpu, pc, rifle):
        gp = [cpu.reg_read(reg) for reg in GP]
        xmm = [list(struct.unpack('<4I', cpu.reg_read(reg).to_bytes(16, 'little'))) for reg in XMM]
        if pc == 0xffa60:
            frame = bytes(cpu.mem_read(gp[4] - 0x228, 0x230))
            object_id, hit = struct.unpack('<2I', cpu.mem_read(gp[4] + 4, 8))
            pool, = struct.unpack('<I', cpu.mem_read(0x4ecbd0, 4))
            headers, = struct.unpack('<I', cpu.mem_read(pool + 0x44, 4))
            body, = struct.unpack('<I', cpu.mem_read(headers + (object_id & 0xffff) * 12 + 8, 4))
            tag, = struct.unpack('<I', cpu.mem_read(body, 4))
            material = bytes(cpu.mem_read(hit + 0x24, 2))
            incident = bytes(cpu.mem_read(gp[0], 12))
            initial = entry_fixture(gp, frame, object_id, tag, material, incident)
        else:
            initial = [(STACK, bytes(cpu.mem_read(gp[4], 0x100)))]
            gp[4] = STACK
            if pc == 0xffbae:
                scale = bytes(cpu.mem_read(gp[3] + 0x188, 4))
                projectile_flags = bytes(cpu.mem_read(gp[7] + 0xbc, 4))
                initial.extend(((BODY + 0x188, scale), (ROW + 0xbc, projectile_flags)))
                assert int.from_bytes(projectile_flags, 'little') & 0x10 == 0
                gp[3], gp[7] = BODY, ROW
        rows = cases[f'{pc:x}']
        rows.append((f'{rifle}_{len(rows)}', initial, gp, xmm))

    replay_authored(report, source, '  if a in (0xffa60,0xffb58,0xffbae,0xffc23): capture_impact(g, a, rifle)',
                    {'capture_impact': capture})
    assert set(map(len, cases.values())) == {12}
    return cases


def controls(entry):
    if entry == 'ffa60':
        for value in (1200., -0., float('nan')):
            gp = list(INITIAL_GP)
            material = struct.pack('<h', -1)
            initial = entry_fixture(gp, bytes(0x230), 0x8a320003, 0xc0280002, material, struct.pack('<3f', value, 0., 1.))
            yield f'incident_x_{value}', initial, gp, INITIAL_XMM
    elif entry == 'ffb58':
        xmm = [list(lanes) for lanes in INITIAL_XMM]
        xmm[1] = [0] * 4
        for speed in (0., -0., 1., -1., float('nan'), float('inf')):
            initial = [(STACK + 0x10, struct.pack('<f', speed)), (SEED, struct.pack('<3f', 1., -2., 3.))]
            yield f'speed_{speed}', initial, INITIAL_GP, xmm
    elif entry == 'ffbae':
        gp = list(INITIAL_GP)
        gp[3], gp[7] = BODY, ROW
        for flags, scale in ((0x20, 0.), (0x30, 1.), (0x10, -.25), (0x20, float('nan'))):
            initial = [(BODY + 0x188, struct.pack('<f', scale)), (ROW + 0xbc, u32(flags))]
            yield f'damage_scale_{scale}_flags_{flags}', initial, gp, INITIAL_XMM
    else:
        for value in (0., -.0, .75):
            xmm = [list(lanes) for lanes in INITIAL_XMM]
            xmm[0][0], = struct.unpack('<I', struct.pack('<f', value))
            yield f'scaled_damage_{value}', [], INITIAL_GP, xmm


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--original-flight', type=Path, required=True)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    source = args.original_flight.with_name('original-flight-probe.py')
    image = Xbe(NEW_DEFAULT)
    assert sha(image.data) == NEW_PIN
    authored = capture_authored(args.original_flight, source)
    results = {}
    for entry, (end_pc, name, _, _) in PHASES.items():
        work = scratch / entry
        work.mkdir()
        start, end = int(entry, 16), int(end_pc, 16)
        constants = {
            'ffa60': ((0x4ecbd0, u32(POOL)), (0x4f0414, u32(ROW))),
            'ffb58': ((0x474d10, u32(SEED)),),
        }.get(entry, ())
        exits = (end, 0xffc23) if entry == 'ffbae' else (end,)
        hardware_commands = create_hardware_probe(image, work, start, end, exits, constants)
        cases = []
        for tag, initial, gp, xmm in [*authored[entry], *controls(entry)]:
            # Architecturally undefined AF after the prologue's integer shift
            # differs between Unicorn and the original host IA-32 run.
            expected = original_case(image, work, initial, tag, start, end, exits, constants, gp, xmm,
                                     emulated_undefined_flags=0x10 if entry == 'ffa60' else 0)
            cases.append(dict(name=tag, initial=[(addr, list(raw)) for addr, raw in initial], gp=gp,
                              xmm=xmm, expected=expected))
        prepared = verify_prepared(work, cases, constants, CANDIDATE, INSTALLER, entry, span(entry, end_pc, name),
                                   f'native_projectile_impact_context::{name}(s)', exits, prepared_dir=scratch)
        prepared['commands'] = hardware_commands + prepared['commands']
        results[entry] = dict(original_branch_sha256=sha(image.read(start, end-start)), original_range=[start, end],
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
