#!/usr/bin/env python3
"""Compare the native contact-damage staging with original Xbox TU1.5."""

import argparse
import json
import os
from pathlib import Path
import struct

from unicorn.x86_const import UC_X86_REG_FPTAG

from native_projectile_contact_damage_replacements import DETAIL, PHASES, span
from validate_native_projectile_collision_step_tu15 import replay_authored
from validate_native_projectile_response_selector_tu15 import (
    GP, HIT, INITIAL_GP, INITIAL_XMM, NEW_DEFAULT, NEW_PIN, ROW, SEED, STACK, XMM,
    Xbe, create_hardware_probe, original_case, sha, verify_prepared,
)


ENTRY_STACK = STACK + 0x800
BODY = STACK + 0x1000
CANDIDATE = 'src/gameplay/weapons/native_tu15_projectile_contact_damage.hpp'
INSTALLER = 'tools/native_projectile_contact_damage_replacements.py'
NORMALIZE_RANGE = (0x30bd0, 0x30c3d)
NORMALIZE_SOURCES = ('src/gameplay/weapons/native_tu15_projectile_normalize_vector.hpp',
                     'src/gameplay/weapons/native_tu15_projectile_length_measure.hpp')


def snapshots(report, source):
    cases = {entry: [] for entry in PHASES}

    def capture(cpu, pc, rifle):
        gp = [cpu.reg_read(reg) for reg in GP]
        xmm = [list(struct.unpack('<4I', cpu.reg_read(reg).to_bytes(16, 'little'))) for reg in XMM]
        initial = [
            (ENTRY_STACK - 0x20, bytes(cpu.mem_read(gp[4] - 0x20, 0x260))),
            (HIT, bytes(cpu.mem_read(gp[5], 0x5c))),
            (SEED, bytes(cpu.mem_read(gp[6], 12))),
        ]
        if pc == 0xffd79:
            initial.extend([(BODY + 0x1a8, bytes(cpu.mem_read(gp[3] + 0x1a8, 2))),
                            (ROW + 0x128, bytes(cpu.mem_read(gp[7] + 0x128, 1)))])
            gp[3], gp[7] = BODY, ROW
        if pc == 0xffe27:
            assert gp[0] == gp[4] + 0x9c and cpu.reg_read(UC_X86_REG_FPTAG) == 0xffff
            gp[0] = ENTRY_STACK + 0x9c
        gp[4:7] = ENTRY_STACK, HIT, SEED
        rows = cases[f'{pc:x}']
        rows.append((f'{rifle}_{len(rows)}', initial, gp, xmm))

    matches = ','.join('0x'+entry for entry in PHASES)
    replay_authored(report, source, f'  if a in ({matches}): capture_contact(g, a, rifle)',
                    {'capture_contact': capture})
    assert set(map(len, cases.values())) == {4}
    return cases


def controls(entry, constants):
    if entry == 'ffe27':
        epsilon = struct.unpack('<f', dict(constants)[0x46a0ec])[0]
        vectors = ((0., 0., -0.), (1., 0., 0.), (-3., -4., 0.), (.7, -.3, .55),
                   (epsilon, 0., 0.), (.9 * epsilon, 0., 0.), (1.1 * epsilon, 0., 0.),
                   (1e-30, 1e-33, 0.), (float('inf'), 1., 0.), (float('nan'), 1., 0.))
        for index, vector in enumerate(vectors):
            gp = list(INITIAL_GP)
            gp[0], gp[4] = ENTRY_STACK + 0x9c, ENTRY_STACK
            yield f'vector_{index}', [(gp[0], struct.pack('<3f', *vector))], gp, INITIAL_XMM
        return
    for contact, node, material, object_id in ((0, 0, 0, 0), (0xffff, 0x8000, 18, 0x88ff0021)):
        gp = list(INITIAL_GP)
        gp[4:7] = ENTRY_STACK, HIT, SEED
        packet = bytearray(0x5c)
        struct.pack_into('<3f', packet, 8, -1200., .125, 800.)
        struct.pack_into('<IHH', packet, 0x40, object_id, material, node)
        struct.pack_into('<H', packet, 0x5a, contact)
        initial = [(HIT, bytes(packet)), (SEED, struct.pack('<3f', -0., float('nan'), 8.125))]
        if entry == 'ffd79':
            gp[3], gp[7] = BODY, ROW
            initial.extend([(BODY + 0x1a8, struct.pack('<H', node)), (ROW + 0x128, bytes([contact & 0xff])),
                            (ENTRY_STACK + 0x22c, struct.pack('<I', object_id)),
                            (ENTRY_STACK + 0x28, struct.pack('<f', .375))])
        if entry == 'ffe60':
            gp[0] = contact
            initial.append((ENTRY_STACK + 0xdc, struct.pack('<H', material)))
        yield f'object_{object_id}', initial, gp, INITIAL_XMM


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--original-flight', type=Path, required=True)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    source = args.original_flight.with_name('original-flight-probe.py')
    image = Xbe(NEW_DEFAULT)
    assert sha(image.data) == NEW_PIN
    normalize_hashes = {path: sha(Path(path).read_bytes()) for path in NORMALIZE_SOURCES}
    authored = snapshots(args.original_flight, source)
    results = {}
    for entry, (end_pc, name, _, _) in PHASES.items():
        work = scratch / entry
        work.mkdir()
        start, end = int(entry, 16), int(end_pc, 16)
        parts = ((start, end), NORMALIZE_RANGE) if entry == 'ffe27' else None
        constants = tuple((pc, image.read(pc, 4)) for pc in (0x46a0d0, 0x46a0ec)) if parts else ()
        commands = create_hardware_probe(image, work, start, end, (end,), constants, parts=parts)
        cases = []
        for tag, initial, gp, xmm in [*authored[entry], *controls(entry, constants)]:
            expected = original_case(image, work, initial, tag, start, end, (end,), constants, gp, xmm, parts=parts)
            cases.append(dict(name=tag, initial=[(addr, list(raw)) for addr, raw in initial], gp=gp,
                              xmm=xmm, expected=expected))
        prepared = verify_prepared(work, cases, constants, CANDIDATE, INSTALLER, entry, span(entry, end_pc, name),
                                   f'{DETAIL}::{name}(s)', (end,), prepared_dir=scratch)
        prepared['commands'] = commands + prepared['commands']
        results[entry] = dict(original_range=[start, end], original_bytes_sha256=sha(image.read(start, end-start)),
                              cases=len(cases), authored_abi_samples=len(authored[entry]),
                              instructions=sum(len(case['expected']['trace']) for case in cases),
                              stores=sum(len(case['expected']['stores']) for case in cases), **prepared)
        if parts:
            first, last = NORMALIZE_RANGE
            results[entry]['original_normalization'] = dict(range=NORMALIZE_RANGE,
                                                            bytes_sha256=sha(image.read(first, last-first)))
            results[entry]['source_sha256'].update(normalize_hashes)
    assert all(sha(Path(path).read_bytes()) == digest for path, digest in normalize_hashes.items())
    report = dict(passed=True, phases=results, original_xbe_sha256=NEW_PIN,
                  source_probe_sha256=sha(source.read_bytes()), exact_abi_and_memory=True,
                  scope=('Damage record, contact point, entire 30BD0 incident-direction normalization, hit arguments and '
                         'material validation. Other called providers retain their source ownership.'),
                  no_instruction_patches=True, scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
