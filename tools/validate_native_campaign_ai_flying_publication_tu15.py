#!/usr/bin/env python3
"""Verify the flying publication origin and the following route call."""

import argparse
import copy
import hashlib
import json
import os
from pathlib import Path
import shlex
import struct
import subprocess
import sys

import oracle_native_campaign_ai_publication_tu15 as publication


ORIGIN, ORIGIN_CALL = 0x1D2CF0, 0x2011A5
ROUTE, ROUTE_CALL = 0x2A8440, 0x2011E2
MARKER, MARKER_REQUEST = 0x040000BD, 0xBAD60
VEHICLE = 0x56780007
ROOT = publication.reference.ROOT
TARGET = 'native_campaign_ai_publication_tu15_tests'
NATIVE_SOURCE = 'src/campaign/ai/native_campaign_ai_publication_tu15.cpp'
TEST_SOURCE = 'tests/native_campaign_ai_publication_tu15_tests.cpp'
FROZEN_FIXTURE = ROOT/'tests/fixtures/native_campaign_ai_publication_tu15.json.gz'


def write(row, address, data):
    for bank in row['banks']:
        offset = address - bank['address']
        raw = bank['before']
        if 0 <= offset and offset + len(data) <= len(raw) // 2:
            bank['before'] = raw[:2*offset] + data.hex() + raw[2*(offset+len(data)):]
            return
    raise ValueError(f'Undeclared input bank for {address:#x}')


def place_subjects(row, named, inherited):
    p = publication
    unit_def, vehicle_def, model, render, group, marker = (
        p.BASE+offset for offset in (0x5800, 0x5B00, 0x5B80, 0x5C00, 0x5D00, 0x5D20))
    vehicle_body = p.WORLD+0x4000

    def put(address, value, width=4):
        write(row, address, value.to_bytes(width, 'little'))

    for tag, address in ((0, unit_def), (29, vehicle_def), (30, model), (31, render)):
        put(p.TAGS+tag*16+8, address)
    for address, value in ((model+4, 31), (render+0x58, 1), (render+0x5C, group),
                           (group, MARKER), (group+4, 1), (group+8, marker)):
        put(address, value)
    put(marker, 0xFF, 1)
    write(row, marker+4, struct.pack('<8f', 1.5, -2., 3.25, 0., 0., 0., 1., .5))
    for body, definition, kind, position in (
            (p.search.BODY, unit_def, 0, (1., 2., 3.)),
            (vehicle_body, vehicle_def, 1, (8.25, -7.5, 12.125))):
        put(body, 29 if kind else 0)
        put(body+0x14, p.UNIT if kind and inherited else p.NONE)
        put(body+0xAA, kind, 1)
        put(body+0xB4, p.NONE)
        put(body+0x114, 0x34, 2)
        put(body+0x116, 0x400, 2)
        put(body+0x11A, 0x500, 2)
        put(definition+2, 0x10 if kind and inherited else 0, 1)
        put(definition+0x38, 30 if named else p.NONE)
        write(row, body+0x400, struct.pack('<13f', 1., 1., 0., 0., 0., 1., 0., 0., 0., 1., *position))
    header = p.search.OBJROWS+(VEHICLE & 0xffff)*12
    put(header, VEHICLE >> 16, 2)
    put(header+3, 1, 1)
    put(header+8, vehicle_body)


def inputs(image):
    p = publication
    published, direct = [], []
    p.publication_cases(image, published)
    p.update_cases(image, direct)
    seeds = {row['name']: row for row in (*published, *direct)}
    sources = ('begin_1_f0_l0', 'begin_1_f1_l1', 'direct_action5_l0', 'direct_action5_l1')
    shapes = (('unit_named', False, True, False), ('unit_fallback', False, False, False),
              ('vehicle_named', True, True, False), ('vehicle_inherited', True, True, True),
              ('vehicle_fallback', True, False, False))
    rows = []
    for seed in (seeds[name] for name in sources):
        direct_update = seed['entry'] == 0x200D30
        origin = seed['gp'][4]-(0x78 if direct_update else 0xB4)
        for label, vehicle, named, inherited in shapes:
            for profile, fp in enumerate(p.FP_PROFILES):
                row = copy.deepcopy(seed)
                selected = VEHICLE if vehicle else p.UNIT
                restriction = p.UNIT if direct_update and profile % 2 else p.NONE
                actor = p.Scene.row(p.ACTOR)
                write(row, actor+0x26C, struct.pack('<I', selected if vehicle else p.NONE))
                write(row, actor+0x4E4, struct.pack('<I', restriction))
                place_subjects(row, named, inherited)
                row['banks'].append(dict(address=origin, before=(bytes([0xA5])*12).hex()))
                row['banks'].sort(key=lambda bank: bank['address'])
                base = (8.25, -7.5, 12.125) if vehicle and not inherited else (1., 2., 3.)
                expected = tuple(a+b for a,b in zip(base, (1.5, -2., 3.25))) if named else base
                row.update(id=len(rows), name=f'{seed["name"]}_{label}_{profile}', before_fp=list(fp),
                           stop_before_entries=[ROUTE if entry == ORIGIN else entry for entry in row['stop_before_entries']],
                           terminal_stack_words=8, compare_reads=False, origin=origin, expected_origin=expected,
                           subject=selected, named_marker=named, inherited_marker=inherited, restriction=restriction)
                rows.append(row)
    return rows


def native_comparison(scratch, output, fixture, source_image):
    build = scratch/'build'
    command = [sys.executable, str(ROOT/'tools/run_tests.py'), '--build-worker',
               '--output', str(output/'cmake'), '--target', TARGET,
               '--filter', '^native_campaign_ai_publication_tu15$', '--jobs', '8', '--cmake-arg=-GNinja',
               '--cmake-arg=-DCMAKE_CXX_FLAGS_RELEASE=-O0 -DNDEBUG',
               f'--cmake-arg=-DHALO2_TU15_GAMEPLAY_XBE={source_image}']
    subprocess.run(command, cwd=ROOT, check=True)
    ninja_commands = subprocess.check_output(['ninja', '-t', 'commands', TARGET], cwd=build, text=True)
    link = shlex.split(ninja_commands.splitlines()[-1])
    assert link[:2] == [':', '&&'] and link[-2:] == ['&&', ':']
    link = link[2:-2]
    clang_commands = []
    for name, source in (('publication', NATIVE_SOURCE), ('driver', TEST_SOURCE)):
        obj = scratch/f'clang-{name}.o'
        compile_command = ['clang++', '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off',
                           '-frounding-math', '-I'+str(ROOT/'include'), '-I'+str(ROOT/'src'),
                           '-c', str(ROOT/source), '-o', str(obj)]
        subprocess.run(compile_command, cwd=ROOT, check=True)
        clang_commands.append(compile_command)
        index = next(n for n, value in enumerate(link) if value.endswith('/'+source+'.o'))
        link[index] = str(obj)
    clang_probe = scratch/'clang-publication'
    link[link.index('-o')+1] = str(clang_probe)
    subprocess.run(link, cwd=build, check=True)
    clang_commands.append(link)
    results = {}
    for compiler, probe in (('gcc', build/TARGET), ('clang', clang_probe)):
        result = subprocess.run([str(probe), str(fixture)], cwd=ROOT, text=True, capture_output=True)
        print(result.stdout, end='', flush=True)
        if result.returncode:
            raise RuntimeError(result.stderr)
        results[compiler] = result.stdout.strip()
    return dict(compilers=results, clang_recompiled=[NATIVE_SOURCE, TEST_SOURCE], clang_commands=clang_commands)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--original-only', action='store_true')
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    p, ref = publication, publication.reference
    image = p.Xbe(p.NEW_DEFAULT)
    assert hashlib.sha256(image.data).hexdigest() == p.NEW_PIN
    code = ref._Code(image, '.text')
    for site, target in ((ORIGIN_CALL, ORIGIN), (ROUTE_CALL, ROUTE), (0x1D2D32, MARKER_REQUEST)):
        assert code.at(site).operands[0].imm == target
    owners = tuple(dict.fromkeys((*p.ENTRIES, ORIGIN, MARKER_REQUEST, 0xBACD0, 0xFC510,
                                  0x144910, 0x145560, 0x1E11B0, 0x1E1200)))
    metadata = ref.metadata(image, owners)
    metadata['trace_calls'] = [dict(entry=entry, arguments=args, gp=True) for entry, args in (
        (ORIGIN, 0), (MARKER_REQUEST, 3))]
    rows = ref.physical(ref.prepare(image, metadata, scratch), inputs(image), 'flying-publication')
    for row in rows:
        assert row['completed'] and row['stopped_at'] == ROUTE, row['name']
        assert [call['entry'] for call in row['calls']] == [ORIGIN, MARKER_REQUEST], row['name']
        aim, marker = row['calls']
        assert (aim['gp'][0], aim['gp'][6]) == (row['subject'], row['origin']), row['name']
        assert marker['arguments'] == [row['subject'], MARKER, 1], row['name']
        assert (0x1E1200 in row['executed_sites']) == row['named_marker'], row['name']
        origin = next(bank for bank in row['banks'] if bank['address'] == row['origin'])
        assert struct.unpack('<3f', bytes.fromhex(origin['after'])) == row['expected_origin'], row['name']
        route_args = struct.unpack('<8I', bytes.fromhex(row['terminal_stack']))
        assert route_args[0:3] == (ROUTE_CALL+5, p.ACTOR, row['origin']), row['name']
        assert route_args[3] == p.Scene.row(p.ACTOR)+0x4EC and route_args[6] == row['restriction'], row['name']
    fixture = scratch / 'flying-publication.json'
    fixture.write_text(json.dumps(dict(image_sha256=p.NEW_PIN, backend='physical-unchanged-i386-offline',
        instruction_patches=[], supplied_original_outcomes=False, bank_encoding='sparse-runs-v1',
        fixture_kind='flying-publication-v1', cases=ref.compact(rows))))
    report = dict(original_sha256=p.NEW_PIN, cases=len(rows),
                  publication_cases=sum(row['entry']==0x26C3C0 for row in rows),
                  named_markers=sum(row['named_marker'] for row in rows),
                  inherited_markers=sum(row['inherited_marker'] for row in rows),
                  lease_cases=sum(bool(struct.unpack('<8I', bytes.fromhex(row['terminal_stack']))[5]) for row in rows),
                  original_instructions=sum(row['original_instructions'] for row in rows),
                  ordered_stores=sum(len(row['writes']) for row in rows),
                  remaining_calls=['2011E2 -> 2A8440 flying route', '1D2D65 -> BBF20 non-unit physics origin'],
                  fixture_sha256=hashlib.sha256(fixture.read_bytes()).hexdigest(), scratch=str(scratch))
    (args.output/'physical.json').write_text(json.dumps(report, indent=2)+'\n')
    print(json.dumps(report), flush=True)
    if args.original_only:
        return
    sources = (NATIVE_SOURCE, TEST_SOURCE, str(Path(__file__).relative_to(ROOT)))
    source_hashes = {name: hashlib.sha256((ROOT/name).read_bytes()).hexdigest() for name in sources}
    frozen_hash = hashlib.sha256(FROZEN_FIXTURE.read_bytes()).hexdigest()
    result = native_comparison(scratch, args.output, fixture, p.NEW_DEFAULT)
    assert all(hashlib.sha256((ROOT/name).read_bytes()).hexdigest() == digest for name, digest in source_hashes.items())
    assert hashlib.sha256(FROZEN_FIXTURE.read_bytes()).hexdigest() == frozen_hash
    report.update(passed=True, source_sha256=source_hashes, frozen_fixture_sha256=frozen_hash,
                  retained_large_artifacts=[], **result)
    (args.output/'report.json').write_text(json.dumps(report, indent=2)+'\n')


if __name__ == '__main__':
    main()
