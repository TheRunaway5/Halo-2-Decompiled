#!/usr/bin/env python3
"""Compare the native primary projectile ray boundary with Xbox TU1.5."""

import argparse
import json
import os
from pathlib import Path
import struct

from native_projectile_ray_query_replacements import BOUND, DETAIL, span
from validate_native_projectile_collision_step_tu15 import replay_authored
from validate_native_projectile_response_selector_tu15 import (
    GP, HEADERS, HIT, INITIAL_GP, INITIAL_XMM, NEW_DEFAULT, NEW_PIN, POOL, ROW, SEED, STACK, XMM,
    Xbe, create_hardware_probe, original_case, sha, verify_prepared,
)


ENTRY_STACK, BODY = STACK + 0x800, STACK + 0x1000
CANDIDATE = 'src/gameplay/weapons/native_tu15_projectile_ray_query.hpp'
INSTALLER = 'tools/native_projectile_ray_query_replacements.py'
CAPTURE_SITES = (0x101030, 0x1010ab, 0x1010b0, 0x1010b4, 0x101319)
RAY, AUXILIARY, MISSED, HIT_RETURN, MISS_RETURN = 0x16c620, 0x1010e1, 0x101319, 0x1010bf, 0x101330


def word(value):
    return struct.pack('<I', value)


def capture_authored(report, source):
    cases = {pc: [] for pc in CAPTURE_SITES}

    def capture(cpu, pc, rifle):
        gp = [cpu.reg_read(reg) for reg in GP]
        xmm = [list(struct.unpack('<4I', cpu.reg_read(reg).to_bytes(16, 'little'))) for reg in XMM]
        read = lambda address, size: bytes(cpu.mem_read(address, size))
        read_word = lambda address: int.from_bytes(read(address, 4), 'little')
        stack = gp[4]
        if pc == 0x101030:
            pool = read_word(0x4ecbd0)
            headers = read_word(pool + 0x44)
            body = read_word(headers + (gp[1] & 0xffff) * 12 + 8)
            tag = (read_word(body) & 0xffff0000) | 2
            initial = [
                (ENTRY_STACK - 0x60, read(stack - 0x60, 0x68)), (ENTRY_STACK + 4, word(HIT)),
                (POOL + 0x44, word(HEADERS)), (HEADERS + 3 * 12 + 8, word(BODY)), (BODY, word(tag)),
                (ROW + 2 * 16 + 8, word(ROW + 0x300)), (BODY + 0x64, read(body + 0x64, 12)),
                (BODY + 0x140, read(body + 0x140, 4)), (SEED, read(gp[7], 12)),
            ]
            gp[1] = (gp[1] & 0xffff0000) | 3
            gp[7] = SEED
        elif pc == 0x1010ab:
            initial = [(ENTRY_STACK - 4, read(stack - 4, 4))]
        elif pc == 0x1010b0:
            radius = read(gp[5] + 0xc8, 4)
            assert radius == word(0), 'Authored sniper no longer has the measured zero-radius route'
            initial = [(ROW + 0xc8, radius), (BODY + 0xc4, read(gp[3] + 0xc4, 4))]
            gp[5], gp[3] = ROW, BODY
        else:
            return_pc = HIT_RETURN if pc == 0x1010b4 else MISS_RETURN
            initial = [(ENTRY_STACK, read(stack, 0x48)), (ENTRY_STACK + 0x40, word(return_pc))]
        gp[4] = ENTRY_STACK
        rows = cases[pc]
        rows.append((f'{rifle}_{len(rows)}', initial, gp, xmm))

    sites = ','.join(f'{pc:#x}' for pc in CAPTURE_SITES)
    replay_authored(report, source, f'  if a in ({sites}): capture_ray(g, a, rifle)', {'capture_ray': capture})
    assert [len(cases[pc]) for pc in CAPTURE_SITES] == [14, 14, 14, 12, 2]
    return cases


def route_controls():
    for result, radius, owner in ((0, 0., -1), (1, 0., -1), (0, 2., -1), (0, 2., 3), (0, float('nan'), 3)):
        gp = list(INITIAL_GP)
        gp[0], gp[3], gp[4], gp[5] = result, BODY, ENTRY_STACK, ROW
        initial = [(ROW + 0xc8, struct.pack('<f', radius)), (BODY + 0xc4, word(owner & 0xffffffff))]
        yield f'result_{result}_radius_{radius}_owner_{owner}', initial, gp, INITIAL_XMM


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--original-flight', type=Path, required=True)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    source = args.original_flight.with_name('original-flight-probe.py')
    image = Xbe(NEW_DEFAULT)
    assert sha(image.data) == NEW_PIN
    auth = capture_authored(args.original_flight, source)
    prologue_constants = ((0x4ecbd0, word(POOL)), (0x4f0414, word(ROW)))
    route_constants = ((0x46a0ec, image.read(0x46a0ec, 4)),)
    call_probe = BOUND['1010ab'].replace('run_16c620(live);', '++called; (void)live;').replace('[](WorldState', '[&](WorldState')
    call_probe = '    unsigned called = 0;\n' + call_probe + f'    return called == 1 ? {RAY:#x}u : 0u;\n'
    phases = {
        0x101030: (0x1010ab, '101030', '::prepare(s)', (0x1010ab,), prologue_constants, None, None),
        0x1010ab: (0x1010b0, '1010ab', '::invoke_primary(s', (RAY,), (), None, call_probe),
        0x1010b0: (AUXILIARY, '1010b0', '::route(s)', (0x1010b4, AUXILIARY, MISSED), route_constants,
                   ((0x1010b0, 0x1010b4), (0x1010bf, AUXILIARY)), f'return {DETAIL}::route(s);'),
        0x1010b4: (HIT_RETURN, '1010b0', '::finish<true>(s)', (HIT_RETURN,), (), None,
                   f'{DETAIL}::finish<true>(s); return {HIT_RETURN:#x}u;'),
        0x101319: (0x101324, '101319', '::finish<false>(s)', (MISS_RETURN,), (), None,
                   f'{DETAIL}::finish<false>(s); return {MISS_RETURN:#x}u;'),
    }
    results = {}
    for start, (end, entry, call, exits, constants, parts, probe) in phases.items():
        work = scratch / f'{start:x}'
        work.mkdir()
        commands = create_hardware_probe(image, work, start, end, exits, constants, parts)
        fixtures = auth[start] + (list(route_controls()) if start == 0x1010b0 else [])
        cases = []
        for tag, initial, gp, xmm in fixtures:
            expected = original_case(image, work, initial, tag, start, end, exits, constants, gp, xmm,
                                     emulated_undefined_flags=0x10 if start == 0x101030 else 0)
            cases.append(dict(name=tag, initial=[(addr, list(raw)) for addr, raw in initial], gp=gp,
                              xmm=xmm, expected=expected))
        # All same-owner subphases belong to the receipt's single partial entry.
        # The pattern still selects the exact installed call or return block.
        prepared = verify_prepared(work, cases, constants, CANDIDATE, INSTALLER, '101030', span(entry), call,
                                   exits, prepared_dir=scratch, receipt_key='native_partial_frame_owners',
                                   probe_branch=probe)
        prepared['commands'] = commands + prepared['commands']
        ranges = parts or ((start, end),)
        results[f'{start:x}'] = dict(original_ranges=ranges,
                                     original_bytes_sha256=sha(b''.join(image.read(a, b-a) for a, b in ranges)),
                                     cases=len(cases), authored_abi_samples=len(auth[start]),
                                     instructions=sum(len(case['expected']['trace']) for case in cases),
                                     stores=sum(len(case['expected']['stores']) for case in cases),
                                     exits=sorted({hex(case['expected']['route']) for case in cases}), **prepared)
    report = dict(passed=True, phases=results, original_xbe_sha256=NEW_PIN,
                  source_probe_sha256=sha(source.read_bytes()), exact_abi_and_memory=True,
                  primary_collision_provider='16c620', original_auxiliary_body_retained=True,
                  declared_exits_and_fake_return_frames_are_outside_scoped_source=True,
                  no_instruction_patches=True, scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
