#!/usr/bin/env python3
"""Compare the installed 122B60 direction basis with original Xbox TU1.5."""

import argparse
import json
import os
from pathlib import Path
import struct

from native_projectile_direction_basis_replacements import DETAIL, ENTRY, SPAN
from validate_native_projectile_collision_step_tu15 import replay_authored
from validate_native_projectile_response_selector_tu15 import (
    GP, HIT, INITIAL_GP, INITIAL_XMM, NEW_DEFAULT, NEW_PIN, ROW, STACK, XMM,
    Xbe, create_hardware_probe, original_case, sha, verify_prepared,
)


FRAME = STACK + 0x800
START, END, RET = int(ENTRY, 16), 0x122bdd, 0x122be0
CANDIDATE = 'src/gameplay/weapons/native_tu15_projectile_direction_basis.hpp'
INSTALLER = 'tools/native_projectile_direction_basis_replacements.py'


def backing(gp, direction, default, alias=False):
    gp[0], gp[1], gp[4] = HIT, HIT if alias else ROW, FRAME
    return [(FRAME, struct.pack('<I', RET)), (HIT, direction), (ROW, default)]


def snapshots(report, source):
    cases = []

    def capture(cpu, rifle):
        gp = [cpu.reg_read(reg) for reg in GP]
        xmm = [list(struct.unpack('<4I', cpu.reg_read(reg).to_bytes(16, 'little'))) for reg in XMM]
        direction, default = (bytes(cpu.mem_read(gp[r], 12)) for r in (0, 1))
        cases.append((f'{rifle}_{len(cases)}', backing(gp, direction, default, gp[0] == gp[1]), gp, xmm))

    replay_authored(report, source, '  if a==0x122b60: capture_basis(g, rifle)', {'capture_basis': capture})
    assert len(cases) == 12, len(cases)
    return cases


def controls(image):
    epsilon, = struct.unpack('<f', image.read(0x46a0ec, 4))
    vectors = ((1., 0., 0.), (-4., 3., 8.), (0., 0., 0.), (-epsilon, 0., 0.),
               (epsilon / 2, 0., 0.), (epsilon * 2, 0., 0.), (0., -0., 0.),
               (.25, float('nan'), .5), (0., float('inf'), -1.0), (-0., 0., -0.))
    for index, direction in enumerate(vectors):
        gp = list(INITIAL_GP)
        initial = backing(gp, struct.pack('<3f', *direction), struct.pack('<3f', .1, -.2, .5), index == 9)
        yield f'control_{index}', initial, gp, INITIAL_XMM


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
    constants = tuple((address, image.read(address, 4)) for address in (0x46a0d0, 0x46a0ec))
    commands = create_hardware_probe(image, scratch, START, END, (RET,), constants)
    cases = []
    for tag, initial, gp, xmm in [*authored, *controls(image)]:
        expected = original_case(image, scratch, initial, tag, START, END, (RET,), constants, gp, xmm)
        cases.append(dict(name=tag, initial=[(addr, list(raw)) for addr, raw in initial], gp=gp,
                          xmm=xmm, expected=expected))
    call = f'{DETAIL}::normalize_or_default(s);'
    result = verify_prepared(scratch, cases, constants, CANDIDATE, INSTALLER, ENTRY, SPAN, call,
                             (RET,), probe_branch=f'{call}\nreturn {RET:#x}u;')
    result['commands'] = commands + result['commands']
    report = dict(passed=True, original_xbe_sha256=NEW_PIN, original_range=[START, END],
                  original_bytes_sha256=sha(image.read(START, END-START)), cases=len(cases),
                  authored_abi_samples=len(authored), defaults=sum(0x122bc8 in row['expected']['trace'] for row in cases),
                  instructions=sum(len(row['expected']['trace']) for row in cases),
                  stores=sum(len(row['expected']['stores']) for row in cases), source_probe_sha256=sha(source.read_bytes()),
                  exact_abi_and_memory=True, no_instruction_patches=True, scratch=str(scratch), retained_large_artifacts=[], **result)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
