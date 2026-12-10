#!/usr/bin/env python3
"""Compare the prepared spread angle, rotation, and return with Xbox TU1.5."""

import argparse
import json
import os
from pathlib import Path
import struct

from native_projectile_spread_angle_replacements import DETAIL, span
from oracle_sniper_ricochet_tu15 import MAP_PINS, Cache
from validate_native_projectile_response_selector_tu15 import (
    INITIAL_GP, INITIAL_XMM, NEW_DEFAULT, NEW_PIN, ROOT, STACK,
    Xbe, create_hardware_probe, original_case, sha, verify_prepared,
)


START, ROTATE, EPILOGUE, RETURN = 0x10a680, 0x10a727, 0x10a80c, 0x10a810
CANONICAL = 'src/gameplay/objects/source_sandbox_special_tu15_generated.cpp'
CANDIDATE = 'src/gameplay/weapons/native_tu15_projectile_spread_angle.hpp'
INSTALLER = 'tools/native_projectile_spread_angle_replacements.py'
ENTRY_STACK = STACK + 0x800


def frame(count, interval, mode, index):
    gp = list(INITIAL_GP)
    gp[2] = index & 0xffffffff
    gp[4] = ENTRY_STACK
    return [(ENTRY_STACK, struct.pack('<IIfI', RETURN, count, interval, mode))], gp


def fixtures():
    for level, pin in MAP_PINS.items():
        cache = Cache(ROOT / 'assets/disc/maps' / f'{level}.map')
        try:
            assert sha(cache.data) == pin
            for rifle in ('sniper_rifle', 'beam_rifle'):
                tag = next(row for row in cache.tags.values() if row['group'] == 'weap' and row['name'].endswith(rifle))
                barrel, = cache.block(tag['offset'] + 0x2d0, 0xec)
                count, interval = cache.h(barrel + 0x68), cache.f(barrel + 0x6c)
                assert count == 0 and interval == 0.
                for mode in (0, 1):
                    initial, gp = frame(count, interval, mode, 0)
                    yield f'{level}_{rifle}_mode_{mode}', initial, gp, True
        finally:
            cache.data.close()
            cache.stream.close()
    for count in (0, 1, 2):
        for mode, index in ((0, 0), (0, 1), (0, -3), (1, 0), (1, 1), (1, 2), (1, 3), (1, -4)):
            initial, gp = frame(count, .125, mode, index)
            yield f'count_{count}_mode_{mode}_index_{index}', initial, gp, False


def rotation_fixtures():
    direction = STACK + 0x1400
    for axis in (STACK + 0x1500, direction, direction + 4):
        for sine, cosine in ((0., 1.), (-0., 1.), (.6, .8), (-.6, -.8), (1., 0.), (-1., -0.)):
            for vector in ((.28, -.66, .42), (-.12, .88, -.38), (0., -0., -1.)):
                gp = list(INITIAL_GP)
                gp[0], gp[1], gp[4] = direction, axis, ENTRY_STACK
                initial = [(ENTRY_STACK + 8, struct.pack('<2f', sine, cosine)),
                           (axis, struct.pack('<3f', .6, 0., -.8)),
                           (direction, struct.pack('<3f', *vector))]
                yield f'rotate_{axis:x}_{sine}_{cosine}_{vector}', initial, gp, False


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    image = Xbe(NEW_DEFAULT)
    assert sha(image.data) == NEW_PIN
    phases = (
        (START, ROTATE, (ROTATE, EPILOGUE), ((0x46a0cc, image.read(0x46a0cc, 4)),),
         '::rotation_requested(s)', None),
        (ROTATE, EPILOGUE, (EPILOGUE,), ((0x46a0d0, image.read(0x46a0d0, 4)),),
         '::rotate_direction(s)', f'{DETAIL}::rotate_direction(s); return {EPILOGUE:#x}u;'),
        (EPILOGUE, EPILOGUE + 3, (RETURN,), (), '::finish(s)', f'{DETAIL}::finish(s); return {RETURN:#x}u;'),
    )
    results = {}
    for start, end, exits, constants, call, probe in phases:
        entry = f'{start:x}'
        work = scratch / entry
        work.mkdir()
        commands = create_hardware_probe(image, work, start, end, exits, constants)
        cases, stock_rows = [], 0
        rows = rotation_fixtures() if start == ROTATE else fixtures()
        for name, initial, gp, stock in rows:
            if start == EPILOGUE and not stock:
                continue
            expected = original_case(image, work, initial, name, start, end, exits, constants, gp, INITIAL_XMM)
            if stock and start == START:
                assert expected['route'] == EPILOGUE, name
            cases.append(dict(name=name, initial=[(addr, list(raw)) for addr, raw in initial], gp=gp,
                              xmm=INITIAL_XMM, expected=expected))
            stock_rows += stock
        prepared = verify_prepared(work, cases, constants, CANDIDATE, INSTALLER, '10a680', span(entry), call,
                                   exits, prepared_dir=scratch,
                                   probe_branch=probe, canonical=CANONICAL)
        prepared['commands'] = commands + prepared['commands']
        results[entry] = dict(original_range=[start, end], original_bytes_sha256=sha(image.read(start, end-start)),
                              cases=len(cases), authored_operands=stock_rows,
                              instructions=sum(len(case['expected']['trace']) for case in cases),
                              stores=sum(len(case['expected']['stores']) for case in cases),
                              exits=sorted({hex(case['expected']['route']) for case in cases}), **prepared)
    report = dict(passed=True, original_xbe_sha256=NEW_PIN, original_map_sha256=MAP_PINS, phases=results,
                  stock_zero_count_returns_without_direction_rotation=True,
                  alternate_direction_rotation_native=True, exact_abi_and_memory=True,
                  no_instruction_patches=True, scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
