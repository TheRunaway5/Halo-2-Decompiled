#!/usr/bin/env python3
"""Compare prepared projectile birth publication with the Xbox TU1.5 bytes."""

import argparse
import json
import os
from pathlib import Path
import struct

from native_projectile_birth_replacements import BOUND, PHASES, span
from oracle_sniper_ricochet_tu15 import MAP_PINS, Cache
from validate_native_projectile_response_selector_tu15 import (
    HEADERS, INITIAL_GP, INITIAL_XMM, NEW_DEFAULT, NEW_PIN, POOL, ROOT, ROW, SEED, STACK,
    Xbe, create_hardware_probe, original_case, sha, verify_prepared,
)


CANONICAL = 'src/gameplay/objects/source_sandbox_special_tu15_generated.cpp'
CANDIDATE = 'src/gameplay/weapons/native_tu15_projectile_birth.hpp'
INSTALLER = 'tools/native_projectile_birth_replacements.py'
BODY = STACK + 0x1000
FRAME = STACK + 0x800
OBJECT = 0xabcd0003


def word(value):
    return struct.pack('<I', value)


def declared_frame(barrel, weapon, factory_result, scale, multiplier, owner):
    gp = list(INITIAL_GP)
    gp[0], gp[5], gp[6], gp[7] = factory_result, ROW, BODY, OBJECT
    gp[4] = FRAME
    initial = [
        (ROW, barrel), (SEED, word(weapon)), (FRAME + 0x12, bytes((owner,))),
        (POOL + 0x44, word(HEADERS)), (HEADERS + 3 * 12 + 8, word(BODY)),
        (FRAME + 0x40, struct.pack('<2I', 0x10203040, 0x50708090)),
        (FRAME + 0x58, struct.pack('<f', scale)), (FRAME + 0x60, word(SEED)),
        (FRAME + 0x64, struct.pack('<f', multiplier)), (FRAME + 0x98, struct.pack('<H', 0x1234)),
        (BODY + 0x12c, word(0x7c200002)),
    ]
    return initial, gp


def fixtures():
    for level, pin in MAP_PINS.items():
        cache = Cache(ROOT / 'assets/disc/maps' / f'{level}.map')
        try:
            assert sha(cache.data) == pin
            for name in ('sniper_rifle', 'beam_rifle'):
                weapon = next(row for row in cache.tags.values() if row['group'] == 'weap' and row['name'].endswith(name))
                barrel, = cache.block(weapon['offset'] + 0x2d0, 0xec)
                initial, gp = declared_frame(bytes(cache.data[barrel:barrel+0xec]), int(weapon['datum'], 16), OBJECT, 0., 0., 1)
                yield f'{level}_{name}', initial, gp, True
        finally:
            cache.data.close()
            cache.stream.close()
    barrel = bytearray(0xec)
    struct.pack_into('<f', barrel, 0x64, .375)
    for result, scale, multiplier, owner in ((0xffffffff, 0., 0., 0), (OBJECT, 0., 0., 0),
                                              (OBJECT, .25, 2., 1), (OBJECT, .875, 2., 0),
                                              (OBJECT, 1., -1., 0), (OBJECT, float('nan'), .625, 1)):
        initial, gp = declared_frame(bytes(barrel), 0xa5b70014, result, scale, multiplier, owner)
        yield f'result_{result}_scale_{scale}_multiplier_{multiplier}_owner_{owner}', initial, gp, False


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    image = Xbe(NEW_DEFAULT)
    assert sha(image.data) == NEW_PIN
    delegates = {
        '10a2b0': (0xb9b70, 0xba3ab, b'\xc2\x04\x00', 4, 0x25,
                   'dispatch(live,0xb9b70u,0x10a2c4u,false);', '::invoke_factory(s,'),
        '10a379': (0xb1a70, 0xb1b0b, b'\xc2\x04\x00', 4, 0x13, 'run_b1a70(live);', '::activate_if_requested(s,'),
        '10a395': (0xff100, 0xff164, b'\xc3', 0, None, 'run_ff100(live);', '::launch(s,'),
    }
    results = {}
    for entry, (stop, _, _) in PHASES.items():
        work = scratch / entry
        work.mkdir()
        start, end = int(entry, 16), int(stop, 16)
        init = entry == '10a2c9'
        exits = (end, 0x10a49e) if init or entry == '10a2b0' else (end,)
        constants = ((0x4ecbd0, word(POOL)), (0x46a0d0, image.read(0x46a0d0, 0x1c))) if init else ()
        providers = ()
        probe = None
        source_rows = list(fixtures())
        if entry in delegates:
            target, return_pc, opcode, stack_bytes, decision, body, call = delegates[entry]
            assert image.read(return_pc, len(opcode)) == opcode
            providers = ((target, opcode),)
            probe = BOUND[entry].replace(body, f'(void)live.pop(); live.gp[4] += {stack_bytes}u;')
            if decision is not None:
                initial, gp = declared_frame(bytes(0xec), 0xa5b70014, OBJECT, 0., 0., 1)
                source_rows = [(f'flag_{value}', [*initial, (FRAME + decision, bytes((value,)))], gp, False)
                               for value in (0, 1, 0x80)]
            else:
                source_rows = [source_rows[0]]
        else:
            call = '::initialize(s)' if init else '::set_source_weapon(s)'
        commands = create_hardware_probe(image, work, start, end, exits, constants, providers=providers)
        cases, authored = [], 0
        for name, initial, gp, stock in source_rows:
            if not init and gp[0] == 0xffffffff:
                continue
            expected = original_case(image, work, initial, name, start, end, exits, constants, gp, INITIAL_XMM,
                                     providers=providers)
            authored += stock
            cases.append(dict(name=name, initial=[(addr, list(raw)) for addr, raw in initial], gp=gp,
                              xmm=INITIAL_XMM, expected=expected))
        prepared = verify_prepared(work, cases, constants, CANDIDATE, INSTALLER, '109220', span(entry), call,
                                   exits, prepared_dir=scratch, receipt_key='native_partial_frame_owners',
                                   probe_branch=probe, canonical=CANONICAL)
        prepared['commands'] = commands + prepared['commands']
        results[entry] = dict(original_range=[start, end], original_bytes_sha256=sha(image.read(start, end-start)),
                              cases=len(cases), authored_barrel_rows=authored,
                              instructions=sum(len(case['expected']['trace']) for case in cases),
                              stores=sum(len(case['expected']['stores']) for case in cases),
                              exits=sorted({hex(case['expected']['route']) for case in cases}), **prepared)
    report = dict(passed=True, phases=results, original_xbe_sha256=NEW_PIN, original_map_sha256=MAP_PINS,
                  scope='Original authored barrel rows and declared birth packets. External factory, activation and launch children return through their authenticated ABI only in this test.',
                  exact_abi_and_memory=True, no_instruction_patches=True,
                  scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
