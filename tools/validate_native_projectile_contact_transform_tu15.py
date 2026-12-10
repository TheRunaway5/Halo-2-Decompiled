#!/usr/bin/env python3
"""Compare the installed six-record contact transform with original Xbox TU1.5."""

import argparse
import json
import os
from pathlib import Path
import struct

from native_projectile_contact_transform_replacements import DETAIL, ENTRY, SPAN
from validate_native_projectile_collision_step_tu15 import replay_authored
from validate_native_projectile_response_selector_tu15 import (
    GP, HIT, INITIAL_GP, INITIAL_XMM, NEW_DEFAULT, NEW_PIN, ROW, SEED, STACK, XMM,
    Xbe, create_hardware_probe, original_case, sha, verify_prepared,
)


FRAME, OUT = STACK + 0x800, STACK + 0x1000
START, END, RET = int(ENTRY, 16), 0x179466, 0x179468
CANDIDATE = 'src/gameplay/weapons/native_tu15_projectile_contact_transform.hpp'
INSTALLER = 'tools/native_projectile_contact_transform_replacements.py'
LENGTH = 'src/gameplay/weapons/native_tu15_projectile_length_measure.hpp'


def backing(gp, target, origin, direction, normal, alias=False):
    gp[0], gp[1], gp[2], gp[4] = OUT, OUT + 0x10 if alias else HIT, SEED, FRAME
    return [(OUT, target), (gp[1], origin), (SEED, direction), (ROW, normal),
            (FRAME, struct.pack('<II', RET, ROW))]


def snapshots(report, source):
    cases = []

    def capture(cpu, rifle):
        gp = [cpu.reg_read(reg) for reg in GP]
        xmm = [list(struct.unpack('<4I', cpu.reg_read(reg).to_bytes(16, 'little'))) for reg in XMM]
        read = lambda address, size: bytes(cpu.mem_read(address, size))
        normal, = struct.unpack('<I', read(gp[4] + 4, 4))
        packet = backing(gp, read(gp[0], 0xa8), read(gp[1], 12), read(gp[2], 12), read(normal, 12))
        cases.append((f'{rifle}_{len(cases)}', packet, gp, xmm))

    replay_authored(report, source, '  if a==0x179230: capture_transform(g, rifle)', {'capture_transform': capture})
    assert len(cases) == 12, len(cases)
    return cases


def controls():
    for index, (direction, normal) in enumerate((
        ((1., 0., 0.), (0., 1., 0.)), ((.1, 3., -4.), (.4, -.3, .7)),
        ((0., 0., 0.), (0., 0., 1.)), ((.00001, 0., 0.), (0., 1., 0.)),
        ((-12., 33., .5), (1., 0., 0.)), ((-.125, -.375, .25), (-.5, 1., .75)),
    )):
        gp = list(INITIAL_GP)
        target = bytes(range(0xa8))
        origin = struct.pack('<3f', -12.5, .36, 1.375)
        yield f'control_{index}', backing(gp, target, origin, struct.pack('<3f', *direction),
                                          struct.pack('<3f', *normal), index == 5), gp, INITIAL_XMM


def image_constants(image):
    constants = {addr: image.read(addr, 4) for addr in (0x46a0dc, 0x46a11c, 0x46a0ec, 0x46a0d0, 0x474d10, 0x474d1c)}
    for addr in (0x474d10, 0x474d1c):
        vector, = struct.unpack('<I', constants[addr])
        constants[vector] = image.read(vector, 12)
    return tuple(constants.items())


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
    constants = image_constants(image)
    commands = create_hardware_probe(image, scratch, START, END, (RET,), constants)
    cases = []
    for tag, initial, gp, xmm in [*authored, *controls()]:
        expected = original_case(image, scratch, initial, tag, START, END, (RET,), constants, gp, xmm,
                                 instruction_limit=256)
        cases.append(dict(name=tag, initial=[(addr, list(raw)) for addr, raw in initial], gp=gp,
                          xmm=xmm, expected=expected))
    call = f'{DETAIL}::build(s);'
    result = verify_prepared(scratch, cases, constants, CANDIDATE, INSTALLER, ENTRY, SPAN, call,
                             (RET,), probe_branch=f'{call}\nreturn {RET:#x}u;')
    result['commands'] = commands + result['commands']
    report = dict(passed=True, original_xbe_sha256=NEW_PIN, original_range=[START, END], cases=len(cases),
                  original_bytes_sha256=sha(image.read(START, END-START)), authored_abi_samples=len(authored),
                  normalized=sum(0x1793e6 in row['expected']['trace'] for row in cases),
                  instructions=sum(len(row['expected']['trace']) for row in cases),
                  stores=sum(len(row['expected']['stores']) for row in cases), source_probe_sha256=sha(source.read_bytes()),
                  normalization_sha256=sha(Path(LENGTH).read_bytes()), exact_abi_and_memory=True,
                  no_instruction_patches=True, scratch=str(scratch), retained_large_artifacts=[], **result)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
