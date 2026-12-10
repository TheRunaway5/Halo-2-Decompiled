#!/usr/bin/env python3
"""Compare original and installed TU1.5 post-impact projectile speed checks."""

import argparse
import json
import os
from pathlib import Path
import struct

from native_projectile_contact_speed_replacements import DETAIL, ENTRY, SPAN
from validate_native_projectile_collision_step_tu15 import replay_authored
from validate_native_projectile_response_selector_tu15 import (
    GP, HEADERS, HIT, INITIAL_GP, INITIAL_XMM, NEW_DEFAULT, NEW_PIN, POOL, ROW, SEED, STACK, XMM,
    Xbe, create_hardware_probe, original_case, sha, verify_prepared,
)


FRAME, BODY = STACK + 0x800, STACK + 0x1000
START, END, EXITS = int(ENTRY, 16), 0x10066c, (0x10066c, 0x10070c)
CANDIDATE = 'src/gameplay/weapons/native_tu15_projectile_contact_speed.hpp'
INSTALLER = 'tools/native_projectile_contact_speed_replacements.py'


def word(value):
    return struct.pack('<I', value)


def backing(gp, response, body, contact, motion, minimum):
    gp[3:7] = BODY, FRAME, HIT, SEED
    return [(FRAME + 0x10, response), (FRAME + 0x24, word(ROW)), (FRAME + 0x2c, word(3*12)),
            (BODY, bytes(body)), (HIT, bytes(contact)), (SEED, motion), (ROW + 0xdc, minimum),
            (POOL + 0x44, word(HEADERS)), (HEADERS + 3*12 + 8, word(BODY))]


def snapshots(report, source):
    cases = []

    def capture(cpu, rifle):
        gp = [cpu.reg_read(reg) for reg in GP]
        xmm = [list(struct.unpack('<4I', cpu.reg_read(reg).to_bytes(16, 'little'))) for reg in XMM]
        read = lambda address, size: bytes(cpu.mem_read(address, size))
        tag, = struct.unpack('<I', read(gp[4] + 0x24, 4))
        packets = backing(gp, read(gp[4] + 0x10, 4), read(gp[3], 0x134), read(gp[5], 0x34),
                          read(gp[6], 12), read(tag + 0xdc, 4))
        cases.append((f'{rifle}_{len(cases)}', packets, gp, xmm))

    replay_authored(report, source, '  if a==0x1005c9: capture_speed(g, rifle)', {'capture_speed': capture})
    assert len(cases) == 12, len(cases)
    return cases


def controls():
    for i, (response, speed, minimum, slope, counter) in enumerate((
        (3, 0., 4., .75, 0), (4, 0., 4., .75, 0), (5, 0., 4., .1, -1), (5, .29, 4., .75, 2),
        (5, .3, .4, .3, 0), (5, .31, .3, .3, 1), (5, 4., .75, .75, 0),
        (5, 1., 1., .75, -2), (5, 0., 0., float('nan'), -32768),
    )):
        gp = list(INITIAL_GP)
        body = bytearray(0x134)
        contact = bytearray(0x34)
        struct.pack_into('<Ih', body, 0x12c, 0x200, counter)
        struct.pack_into('<f', contact, 0x30, slope)
        packets = backing(gp, word(response), body, contact, struct.pack('<3f', speed, 0., -0.),
                          struct.pack('<f', minimum))
        yield f'control_{i}', packets, gp, INITIAL_XMM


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
    constants = ((0x4ecbd0, word(POOL)),) + tuple((addr, image.read(addr, 4)) for addr in (0x46a0d0, 0x46a4c0, 0x456918))
    commands = create_hardware_probe(image, scratch, START, END, EXITS, constants)
    cases = []
    for tag, initial, gp, xmm in [*authored, *controls()]:
        expected = original_case(image, scratch, initial, tag, START, END, EXITS, constants, gp, xmm)
        cases.append(dict(name=tag, initial=[(addr, list(raw)) for addr, raw in initial], gp=gp,
                          xmm=xmm, expected=expected))
    result = verify_prepared(scratch, cases, constants, CANDIDATE, INSTALLER, ENTRY, SPAN,
                             f'{DETAIL}::needs_stop_check(s)', EXITS)
    result['commands'] = commands + result['commands']
    report = dict(passed=True, original_xbe_sha256=NEW_PIN, original_range=[START, END],
                  cases=len(cases), authored_abi_samples=len(authored), instructions=sum(len(row['expected']['trace']) for row in cases),
                  stores=sum(len(row['expected']['stores']) for row in cases),
                  exits=sorted({hex(row['expected']['route']) for row in cases}),
                  original_bytes_sha256=sha(image.read(START, END-START)), source_probe_sha256=sha(source.read_bytes()),
                  exact_abi_and_memory=True, no_instruction_patches=True, scratch=str(scratch), retained_large_artifacts=[], **result)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
