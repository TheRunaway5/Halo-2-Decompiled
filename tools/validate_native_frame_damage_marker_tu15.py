#!/usr/bin/env python3
"""Check the prepared damage runtime and its actual DA925 marker call against English Xbox TU1.5."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import tempfile
from unittest.mock import patch

import native_frame_damage_delivery as damage
from specialize_native_operands import specialize
from validate_native_frame_marker_rotation_tu15 import (
    PIN, REGIONS, ROOT, RUNTIME, SOURCES as MARKER_SOURCES, STATS, Xbe, cases, original_marker_call, sha,
)

UNIT = 'src/gameplay/units/source_damage_delivery_runtime_generated.cpp'
TEST = 'tests/native_tu15_frame_damage_marker_tests.cpp'
SOURCES = (UNIT, TEST, *MARKER_SOURCES, 'tools/native_frame_damage_delivery.py',
           'tools/validate_native_frame_damage_marker_tu15.py', 'tools/specialize_native_operands.py',
           'include/halo2/source_damage_delivery_runtime.hpp', 'include/halo2/physics_contact_runtime.hpp',
           'src/physics/runtime/physics_world_runtime_internal.hpp',
           *sorted(str(p.relative_to(ROOT)) for p in (ROOT / UNIT).parent.glob('native_tu15_frame_damage*.hpp')))


def physical(image, work, count=96):
    rows = list(cases(image, count))
    data, sp = REGIONS[-1], 0x600efd00
    for n, row in enumerate(rows):
        pages = {b['address']: bytearray.fromhex(b['before']) for b in row['banks']}
        stack = pages[sp & ~4095]
        authored = pages[data]
        struct.pack_into('<I', stack, (sp & 4095) + 0x168, 0x26000004)
        struct.pack_into('<I', authored, 0xe70, 0x5a466002)
        # The caller has one destination row. Also exercise a rejected
        # region followed by a match, and the second match capacity break.
        if n % 3:
            struct.pack_into('<I', authored, 0x804, 2)
            authored[0x924:0x948] = authored[0x900:0x924]
            if n % 3 == 1:
                authored[0x900:0x902] = bytes([0, 1])
                authored[0x4c0] = 0
        for b in row['banks']:
            b['before'] = pages[b['address']].hex()
        row['gp'][4], row['gp'][7] = sp, data + 0xe70
        row.update(name=f'damage-marker-{n}', entry=0xda90f, stop_before_entries=[0xda92a])
    rows, proof = original_marker_call(image, work, rows, 0xda830, 0xda92a, [0xda918, 0xda91a, 0xda91b, 0xda925])
    regions = [0x1e1257, 4, 4]
    capacity = [0x1e127b, 24, 4]
    paths = []
    for row in rows:
        variant = row['id'] % 3
        expected = [[0x1e123d, 20, 4], regions]
        if variant == 1:
            expected.append(regions)
        expected.extend((capacity, [0x1e1285, 8, 4], [0x1e12e7, 12, 4], [0x1e12f3, 16, 1]))
        if variant == 2:
            expected.extend((regions, capacity))
        if row['marker_inputs'] != expected:
            raise ValueError(f'Unexpected original marker inputs {row["marker_inputs"]}')
        if len(paths) <= variant:
            paths.append(expected)
    proof.update(argument_fields=['site', 'entry_offset', 'width'], argument_paths=paths)
    return rows, proof


def prepare(work):
    canonical = (ROOT / UNIT).read_text()
    bindings = []
    real = damage.bind_marker

    def capture(raw, prepared):
        bindings.append((raw, prepared))
        return real(raw, prepared)

    with patch.object(damage, 'bind_marker', capture):
        generated, receipt = specialize(canonical)
        second, other = specialize(canonical)
    if (generated != second or receipt != other or len(bindings) != 2 or bindings[0] != bindings[1] or
            generated.count(damage.MARKER_BOUND) != 1 or generated.count(damage.MARKER_INCLUDE) != 1):
        raise RuntimeError('Damage preparation is not reproducible')
    raw, prepared = bindings[0]
    if raw != canonical:
        raise ValueError('Changed canonical damage input')
    failures = 0

    def reject(a, b):
        nonlocal failures
        try:
            real(a, b)
        except ValueError:
            failures += 1
        else:
            raise ValueError('An altered damage marker binding was accepted')

    for original in (raw, prepared):
        block = damage.body(original, 'b9c20', damage.STATE)
        for before, after in (
                ('if(!s.selected_observation_pcs)', 'if(s.selected_observation_pcs)'),
                ('canonical.instruction-=0x1140u;\n', 'canonical.instruction-=0x113fu;\n'),
                ('memory,canonical,state,s.observe', 'memory,call,state,s.observe'),
                ('0xbad60u,abi,services,observe', '0xbad60u,abi,services,{}'),
                ('catch(...) {s.load(abi);throw;}', 'catch(...) {throw;}')):
            if block.split('// END native paired weapon owner')[0].count(before) != 1:
                raise ValueError(f'Missing damage callback mutation {before}')
            altered = original.replace(block, block.replace(before, after, 1), 1)
            reject(altered, prepared) if original is raw else reject(raw, altered)
    reject(raw, prepared.replace('case 0xb9c20u:run_b9c20(s);break;', '', 1))
    reject(raw, generated)
    path = work / Path(UNIT).name
    path.write_text(generated)
    return path, dict(preparations=2, mutations_rejected=failures, original=sha(ROOT / UNIT), installed=sha(path),
                      receipt_sha256=hashlib.sha256(json.dumps(receipt, sort_keys=True).encode()).hexdigest(),
                      paired_body_pins=damage.MARKER_PINS)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--sanitizers', action='store_true')
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    if sha(args.xbe) != PIN:
        raise ValueError('Expected the English Xbox TU1.5 executable')
    controls = (('FRAME_DAMAGE_MARKER', 'ordinary'), ('', 'direct'), ('FRAME_MARKER_EMISSION', 'off'),
                ('FRAME_MARKERS', 'off'), ('WEAPON_MARKER_EMISSION', 'off'),
                ('WEAPON_MARKER_MATRIX', 'off'), ('NATIVE_FRAME_TICK', 'off'))
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as tmp:
        work = Path(tmp)
        report = dict(source_sha256={p: sha(ROOT / p) for p in SOURCES}, scratch=tmp, xbe_sha256=PIN,
                      sanitizers=args.sanitizers, retained_large_artifacts=[], modes={})
        unit, report['preparation'] = prepare(work)
        rows, report['physical'] = physical(Xbe(args.xbe), work)
        fixture, binary = work / 'cases.json', work / 'check'
        fixture.write_text(json.dumps(rows))
        command = [args.compiler, '-std=c++20', '-DHALO2_NATIVE_FRAME_TICK=1', '-DNDEBUG',
                   '-O1' if args.sanitizers else '-O3', '-fno-fast-math', '-frounding-math', '-ffp-contract=off',
                   '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-pthread',
                   '-I' + str(ROOT / 'include'), '-I' + str(ROOT / 'src'), '-I' + tmp,
                   *(str(ROOT / p) for p in (TEST, *RUNTIME)), str(unit), '-o', str(binary)]
        if args.sanitizers:
            command.extend(('-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer'))
        report['compiler_command'] = command
        subprocess.run(command, check=True, timeout=720)
        reference = work / 'original.bin'
        direct = work / 'direct.bin'
        clean = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_') or k == 'HALO2_TEST_SCRATCH'}
        for switch, mode in controls:
            key = 'HALO2_REFERENCE_' + switch if switch else ''
            path = reference if mode == 'ordinary' else direct
            run = subprocess.run([binary, fixture, mode, path], timeout=180, capture_output=True, text=True,
                                 env={**clean, STATS: '1', **({key: '1'} if key else {})})
            if run.returncode:
                raise RuntimeError(f"{key or 'direct'} failed\n{run.stdout}\n{run.stderr}")
            if mode == 'direct' and (not direct.stat().st_size or direct.read_bytes() != reference.read_bytes()):
                raise RuntimeError('The checked damage callback outcomes changed')
            report['modes'][key or 'direct'] = dict(counts=json.loads(run.stdout), stats=run.stderr.splitlines(),
                                                   outcomes_sha256=sha(path))
            print(switch or 'direct', run.stdout.strip(), flush=True)
        if any(sha(ROOT / path) != digest for path, digest in report['source_sha256'].items()):
            raise RuntimeError('Sources changed during damage marker validation')
    if args.report:
        args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()


