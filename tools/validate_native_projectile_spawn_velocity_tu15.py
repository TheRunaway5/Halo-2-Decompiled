#!/usr/bin/env python3
"""Compare the prepared projectile factory velocity with Xbox TU1.5."""

import argparse
import json
import os
from pathlib import Path
import struct

from native_projectile_spawn_velocity_replacements import SPAN
from oracle_sniper_ricochet_tu15 import MAP_PINS, Cache
from validate_native_projectile_response_selector_tu15 import (
    INITIAL_GP, INITIAL_XMM, NEW_DEFAULT, NEW_PIN, POOL, ROOT, ROW, SEED, STACK,
    Xbe, create_hardware_probe, original_case, sha, verify_prepared,
)


START, END = 0x10a13b, 0x10a2b0
CANONICAL = 'src/gameplay/objects/source_sandbox_special_tu15_generated.cpp'
CANDIDATE = 'src/gameplay/weapons/native_tu15_projectile_spawn_velocity.hpp'
INSTALLER = 'tools/native_projectile_spawn_velocity_replacements.py'


def frame(authored, speed, inherited, direction, shooter, requested):
    gp = list(INITIAL_GP)
    gp[5] = ROW
    projectile = bytes(0x17c) + struct.pack('<f', authored)
    initial = [
        (ROW + 0x90, struct.pack('<I', 0xbeef0003)), (POOL + 3 * 16 + 8, struct.pack('<I', SEED)),
        (SEED, projectile), (STACK + 0x27, bytes((inherited,))),
        (STACK + 0x64, struct.pack('<f', requested)), (STACK + 0x8c, struct.pack('<f', speed)),
        (STACK + 0xec, struct.pack('<3f', *shooter)), (STACK + 0x12c, struct.pack('<3f', *direction)),
    ]
    return initial, gp


def fixtures():
    for level, pin in MAP_PINS.items():
        cache = Cache(ROOT / 'assets/disc/maps' / f'{level}.map')
        try:
            assert sha(cache.data) == pin
            for rifle in ('sniper_bullet', 'beam_rifle_beam'):
                tag = next(row for row in cache.tags.values() if row['group'] == 'proj' and row['name'].endswith(rifle))
                original_speed = cache.f(tag['offset'] + 0x17c)
                assert original_speed == 1200.
                for active in (0, 1):
                    initial, gp = frame(original_speed, 8., active, (0.8, 0.6, 0.), (8., -2., 1.25), 1150.)
                    yield f'{level}_{rifle}_inheritance_{active}', initial, gp, True
        finally:
            cache.data.close()
            cache.stream.close()
    for i, (active, base, requested) in enumerate((
        (0, 0., 0.), (1, 1200., 0.), (1, 1200., 1200.), (1, 1200., 1250.),
        (1, 1200., 100.), (0, -0., -1.), (0, 1200., float('nan')), (1, 360., 10.),
    )):
        initial, gp = frame(1200., base, active, (-2./3., 2./3., -1./3.), (1.125, -0.25, -11.), requested)
        yield f'control_{i}', initial, gp, False


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    image = Xbe(NEW_DEFAULT)
    assert sha(image.data) == NEW_PIN
    constants = ((0x4f0414, struct.pack('<I', POOL)),)
    commands = create_hardware_probe(image, scratch, START, END, (END,), constants)
    cases, stock = [], 0
    xmm = [*INITIAL_XMM[:7], [0, 0, 0, 0]]
    for label, initial, gp, authored in fixtures():
        expected = original_case(image, scratch, initial, label, START, END, (END,), constants, gp, xmm)
        cases.append(dict(name=label, initial=[(addr, list(raw)) for addr, raw in initial], gp=gp,
                          xmm=xmm, expected=expected))
        stock += authored
    prepared = verify_prepared(scratch, cases, constants, CANDIDATE, INSTALLER, '109220', SPAN, '::prepare(s)',
                               (END,), receipt_key='native_partial_frame_owners', canonical=CANONICAL)
    prepared['commands'] = commands + prepared['commands']
    report = dict(passed=True, original_xbe_sha256=NEW_PIN, original_map_sha256=MAP_PINS,
                  original_range=[START, END], original_bytes_sha256=sha(image.read(START, END-START)),
                  cases=len(cases), authored_speed_operands=stock,
                  instructions=sum(len(case['expected']['trace']) for case in cases),
                  stores=sum(len(case['expected']['stores']) for case in cases),
                  exact_abi_and_memory=True, no_instruction_patches=True,
                  scratch=str(scratch), retained_large_artifacts=[], **prepared)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
