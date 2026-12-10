#!/usr/bin/env python3
"""Compare the installed projectile contact angle owner with Xbox TU1.5."""

import argparse
import json
import os
from pathlib import Path
import struct

from native_projectile_contact_angle_replacements import DETAIL, ENTRY, SPAN
from validate_native_projectile_collision_step_tu15 import replay_authored
from validate_native_projectile_response_selector_tu15 import (
    GP, HIT, INITIAL_GP, INITIAL_XMM, NEW_DEFAULT, NEW_PIN, SEED, STACK, XMM,
    Xbe, create_hardware_probe, original_case, sha, verify_prepared,
)


FRAME = STACK + 0x800
START, END, RET, CHILD = int(ENTRY, 16), 0x11f904, 0x11f906, 0x32ccd8
CANDIDATE = 'src/gameplay/weapons/native_tu15_projectile_contact_angle.hpp'
INSTALLER = 'tools/native_projectile_contact_angle_replacements.py'


def backing(gp, first, second):
    gp[1], gp[2], gp[4] = HIT, SEED, FRAME
    return [(FRAME, struct.pack('<I', RET)), (HIT, first), (SEED, second)]


def snapshots(report, source):
    cases = []

    def capture(cpu, rifle):
        gp = [cpu.reg_read(reg) for reg in GP]
        xmm = [list(struct.unpack('<4I', cpu.reg_read(reg).to_bytes(16, 'little'))) for reg in XMM]
        first, second = (bytes(cpu.mem_read(gp[reg], 12)) for reg in (1, 2))
        cases.append((f'{rifle}_{len(cases)}', backing(gp, first, second), gp, xmm))

    replay_authored(report, source, '  if a==0x11f7e0: capture_angle(g, rifle)', {'capture_angle': capture})
    assert len(cases) == 12
    return cases


def controls():
    for index, (a, b) in enumerate((
        ((1., 0., 0.), (1., 0., 0.)), ((1., 0., 0.), (-1., 0., 0.)),
        ((0., 0., 0.), (1., 3., 2.)), ((1., 3., 2.), (0., 0., 0.)),
        ((0., 0., 1.), (0., 1., 0.)), ((-.2, -.3, 0.), (.5, 5., .4)),
        ((.125, 3.2, 3.5), (.9, 2.25, -.11)),
        ((.125, -.1323, 10.36), (.125, -.1323, 10.36)),
    )):
        gp = list(INITIAL_GP)
        yield f'control_{index}', backing(gp, struct.pack('<3f', *a), struct.pack('<3f', *b)), gp, INITIAL_XMM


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
    constants = tuple((addr, image.read(addr, 4)) for addr in (0x46a0cc, 0x46a0d0, 0x46a0dc, 0x46a11c))
    assert image.read(0x381010, 8)[:4] == b'\xf3\x0f\x10\x05'
    crt_source, = struct.unpack('<I', image.read(0x381014, 4))
    constants += ((0x556554, image.read(crt_source, 4)),)
    child_ret = image.read(0x32cceb, 1)
    assert child_ret == b'\xc3'
    provider = ((CHILD, child_ret),)
    commands = create_hardware_probe(image, scratch, START, END, (RET,), constants, providers=provider)
    cases = []
    for tag, initial, gp, xmm in [*authored, *controls()]:
        expected = original_case(image, scratch, initial, tag, START, END, (RET,), constants, gp, xmm,
                                 providers=provider)
        cases.append(dict(name=tag, initial=[(addr, list(raw)) for addr, raw in initial], gp=gp,
                          xmm=xmm, expected=expected))
    callback = f'{DETAIL}::between(s, [](WorldState &live) {{live.pop();}});\nreturn {RET:#x}u;'
    result = verify_prepared(scratch, cases, constants, CANDIDATE, INSTALLER, ENTRY, SPAN,
                             f'{DETAIL}::between(s,', (RET,), probe_branch=callback)
    result['commands'] = commands + result['commands']
    report = dict(passed=True, original_xbe_sha256=NEW_PIN, original_range=[START, END],
                  original_bytes_sha256=sha(image.read(START, END-START)), cases=len(cases),
                  authored_abi_samples=len(authored), requested_acos=sum(0x11f8d2 in row['expected']['trace'] for row in cases),
                  instructions=sum(len(row['expected']['trace']) for row in cases),
                  stores=sum(len(row['expected']['stores']) for row in cases),
                  source_probe_sha256=sha(source.read_bytes()), exact_abi_and_memory=True,
                  external_32ccd8_boundary='Authenticated RET only. Production calls the same selected CRT with the source ST0 argument.',
                  no_instruction_patches=True, scratch=str(scratch), retained_large_artifacts=[], **result)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
