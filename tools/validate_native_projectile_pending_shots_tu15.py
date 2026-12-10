#!/usr/bin/env python3
"""Compare the complete prepared 102980 pending-shot owner with Xbox TU1.5."""

import argparse
import json
import os
from pathlib import Path
import struct

from native_projectile_pending_shots_replacements import BODY, CALL
from oracle_sniper_ricochet_tu15 import MAP_PINS, Cache
from validate_native_projectile_response_selector_tu15 import (
    HEADERS, INITIAL_GP, INITIAL_XMM, NEW_DEFAULT, NEW_PIN, POOL, ROOT, ROW, STACK,
    Xbe, create_hardware_probe, original_case, sha, verify_prepared,
)


START, END, RETURN, SPAWN = 0x102980, 0x1029ff, 0x102a00, 0x109220
WEAPON, ENTRY_STACK = 0x02001000, STACK + 0x800
CANONICAL = 'src/gameplay/objects/source_sandbox_special_tu15_generated.cpp'
CANDIDATE = 'src/gameplay/weapons/native_tu15_projectile_pending_shots.hpp'
INSTALLER = 'tools/native_projectile_pending_shots_replacements.py'


def word(value):
    return struct.pack('<I', value)


def frame(definition, datum, barrel_flags):
    gp = list(INITIAL_GP)
    gp[4] = ENTRY_STACK
    datum = (datum & 0xffff0000) | 2
    initial = [
        (ENTRY_STACK, word(RETURN)), (ENTRY_STACK + 4, word(0xa5a50003)),
        (POOL + 0x44, word(HEADERS)), (HEADERS + 3 * 12 + 8, word(WEAPON)),
        (WEAPON, word(datum)), (WEAPON + 0x16c, bytes((0xa7,))),
        (ROW + 2 * 16 + 8, word(ROW + 0x100)), (ROW + 0x100, definition),
    ]
    initial.extend((WEAPON + 0x1a8 + i * 0x34, bytes((flags,))) for i, flags in enumerate(barrel_flags))
    return initial, gp


def fixtures():
    for level, pin in MAP_PINS.items():
        cache = Cache(ROOT / 'assets/disc/maps' / f'{level}.map')
        try:
            assert sha(cache.data) == pin
            for rifle in ('sniper_rifle', 'beam_rifle'):
                tag = next(row for row in cache.tags.values() if row['group'] == 'weap' and row['name'].endswith(rifle))
                address = tag['offset']
                assert cache.u(address + 0x2d0) == 1
                initial, gp = frame(bytes(cache.data[address:address+0x2d8]), int(tag['datum'], 16), (0xe7,))
                yield f'{level}_{rifle}', initial, gp
        finally:
            cache.data.close()
            cache.stream.close()
    for count, flags in ((0, (3,)), (-1, (3,)), (1, (0,)), (1, (2,)),
                         (5, (2, 0, 3, 0, 2)), (5, (0, 0, 0, 0, 2))):
        definition = bytearray(0x2d8)
        struct.pack_into('<i', definition, 0x2d0, count)
        initial, gp = frame(bytes(definition), 0xe0a60002, flags)
        yield f'{count}_slots_{flags}', initial, gp


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    image = Xbe(NEW_DEFAULT)
    assert sha(image.data) == NEW_PIN and image.read(0x10a679, 3) == b'\xc2\x08\x00'
    constants = ((0x4ecbd0, word(POOL)), (0x4f0414, word(ROW)))
    # Declared child seam. Both owners run the real CALL/return packet, while
    # the supplied spawn service only performs its authenticated RET 8 ABI.
    providers = ((SPAWN, image.read(0x10a679, 3)),)
    commands = create_hardware_probe(image, scratch, START, END, (RETURN,), constants, providers=providers)
    cases = []
    for name, initial, gp in fixtures():
        expected = original_case(image, scratch, initial, name, START, END, (RETURN,), constants, gp, INITIAL_XMM,
                                 providers=providers)
        cases.append(dict(name=name, initial=[(addr, list(raw)) for addr, raw in initial], gp=gp,
                          xmm=INITIAL_XMM, expected=expected))
    probe = CALL.replace('run_109220(live);', '(void)live.pop(); live.gp[4] += 8u;')
    probe += f'\n    return {RETURN:#x}u;\n'
    prepared = verify_prepared(scratch, cases, constants, CANDIDATE, INSTALLER, '102980', BODY,
                               '::run(s,', (RETURN,), probe_branch=probe, canonical=CANONICAL)
    prepared['commands'] = commands + prepared['commands']
    report = dict(passed=True, original_xbe_sha256=NEW_PIN, original_map_sha256=MAP_PINS,
                  original_range=[START, END], original_bytes_sha256=sha(image.read(START, END-START)),
                  cases=len(cases), stock_weapon_rows=4,
                  instructions=sum(len(case['expected']['trace']) for case in cases),
                  stores=sum(len(case['expected']['stores']) for case in cases),
                  spawn_invocations=sum(case['expected']['trace'].count(0x1029d7) for case in cases),
                  externally_supplied_child_109220='RET 8 stack consumption only, no spawned object or return value',
                  exact_abi_and_memory=True, no_instruction_patches=True,
                  scratch=str(scratch), retained_large_artifacts=[], **prepared)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
