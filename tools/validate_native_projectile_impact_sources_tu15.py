#!/usr/bin/env python3
"""Compare prepared projectile ownership and linked effects with Xbox TU1.5."""

import argparse
import json
import os
from pathlib import Path
import struct

from native_projectile_impact_sources_replacements import DETAIL, PHASES, span
from validate_native_projectile_collision_step_tu15 import replay_authored
from validate_native_projectile_response_selector_tu15 import (
    GP, HEADERS, INITIAL_GP, INITIAL_XMM, NEW_DEFAULT, NEW_PIN, POOL, ROW, STACK, XMM,
    Xbe, create_hardware_probe, original_case, sha, verify_prepared,
)

BODY, FRAME = STACK + 0x1000, STACK + 0x800
CANDIDATE = 'src/gameplay/weapons/native_tu15_projectile_impact_sources.hpp'
INSTALLER = 'tools/native_projectile_impact_sources_replacements.py'
BOUNDS = {0xbe1c0: (0xbe1f2, 0xbe1f4), 0x102410: (0x10245b, 0x10245f)}


def word(value):
    return struct.pack('<I', value & 0xffffffff)


def backing(end, body, gp):
    gp[0], gp[4] = (gp[0] & 0xffff0000) | 3, FRAME
    return [(POOL + 0x44, word(HEADERS)), (HEADERS + 3 * 12 + 8, word(BODY)), (BODY, body),
            (FRAME, word(end))]


def capture_authored(report, source):
    cases = {entry: [] for entry in BOUNDS}

    def capture(cpu, pc, rifle):
        gp = [cpu.reg_read(register) for register in GP]
        xmm = [list(struct.unpack('<4I', cpu.reg_read(r).to_bytes(16, 'little'))) for r in XMM]
        read = lambda addr, count: bytes(cpu.mem_read(addr, count))
        raw_word = lambda addr: int.from_bytes(read(addr, 4), 'little')
        headers = raw_word(raw_word(0x4ecbd0) + 0x44)
        body = read(raw_word(headers + (gp[0] & 0xffff) * 12 + 8), 0x200)
        memory = backing(BOUNDS[pc][1], body, gp)
        if pc == 0xbe1c0:
            memory.append((ROW, read(gp[1], 10)))
            gp[1] = ROW
        records = cases[pc]
        records.append((f'{rifle}_{len(records)}', memory, gp, xmm))

    replay_authored(report, source, '  if a in (0xbe1c0,0x102410): capture_sources(g, a, rifle)',
                    {'capture_sources': capture})
    assert [len(cases[pc]) for pc in BOUNDS] == [4, 12]
    return cases


def controls(pc):
    if pc == 0xbe1c0:
        for index, owners in enumerate(((0xffff, -1, -1), (58, 9, 19), (0xffff, 0x830000ab, 25))):
            body = bytearray(0x200)
            struct.pack_into('<HII', body, 0xc2, owners[0], owners[1] & 0xffffffff, owners[2] & 0xffffffff)
            gp = list(INITIAL_GP)
            gp[1] = ROW
            yield f'owner_control_{index}', backing(BOUNDS[pc][1], bytes(body), gp), gp, INITIAL_XMM
    else:
        for index, kind, size in ((-1, 3, 16), (-2, 3, 16), (4, 3, 16), (0, 2, 16), (0, 3, 16), (1, 3, 16), (0, 3, 0)):
            body = bytearray(0x320)
            struct.pack_into('<HH', body, 0x11c, size, 0x300)
            struct.pack_into('<i', body, 0x14c, index)
            for row in range(2):
                struct.pack_into('<B3xI', body, 0x300 + row*8, kind, 0xa1e00000 + row)
            gp = list(INITIAL_GP)
            yield f'effect_control_{index}_{kind}_{size}', backing(BOUNDS[pc][1], bytes(body), gp), gp, INITIAL_XMM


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
    constants = ((0x4ecbd0, word(POOL)),)
    results = {}
    for start, (end, ret) in BOUNDS.items():
        entry = f'{start:x}'
        name = PHASES[entry][0]
        work = scratch / entry
        work.mkdir()
        commands = create_hardware_probe(image, work, start, end, (ret,), constants)
        cases = []
        for tag, initial, gp, xmm in [*authored[start], *controls(start)]:
            expected = original_case(image, work, initial, tag, start, end, (ret,), constants, gp, xmm)
            cases.append(dict(name=tag, initial=[(addr, list(raw)) for addr, raw in initial], gp=gp,
                              xmm=xmm, expected=expected))
        call = f'{DETAIL}::{name}(s);'
        probe = f'{call} return {ret:#x}u;'
        prepared = verify_prepared(work, cases, constants, CANDIDATE, INSTALLER, entry, span(entry), call,
                                   (ret,), prepared_dir=scratch, probe_branch=probe)
        prepared['commands'] = commands + prepared['commands']
        results[entry] = dict(original_range=[start, end], original_bytes_sha256=sha(image.read(start, end-start)),
                              cases=len(cases), authored_abi_samples=len(authored[start]),
                              instructions=sum(len(case['expected']['trace']) for case in cases),
                              stores=sum(len(case['expected']['stores']) for case in cases), **prepared)
    report = dict(passed=True, original_xbe_sha256=NEW_PIN, phases=results,
                  source_probe_sha256=sha(source.read_bytes()), exact_abi_and_memory=True,
                  no_instruction_patches=True, scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
