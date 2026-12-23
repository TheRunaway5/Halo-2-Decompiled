#!/usr/bin/env python3
"""Exercise the map frame entries against authenticated TU1.5 instructions."""

import argparse
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

import native_frame_map_routes as binding
from native_frame_effect_runtime import literal_operands
from native_frame_move_contacts import digest

ROOT = Path(__file__).resolve().parents[1]
TEST = ROOT / 'tests/native_tu15_map_routes_tests.cpp'


def fixtures(tmp, group):
    sources = {}
    includes = set()
    stubs = set()
    cases, coverage, bodies = [], [], []
    pins = {}
    rejects = 0
    for entry, route in binding.ROUTES.items():
        if group and route.owner != getattr(binding, group):
            continue
        if route.module not in sources:
            path, = (ROOT / 'src').rglob(route.module)
            sources[route.module] = path.read_text()
        source = sources[route.module]
        raw = binding.authenticate(source, entry)
        original = literal_operands(raw)
        hook = binding.prefix(entry, raw)
        installed = binding.bind(raw, raw, entry)
        if binding.bind(raw, installed, entry, True) != installed:
            raise RuntimeError('Map route is not stable at ' + entry)
        for changed, active in ((raw.replace('{\n', '{\n ', 1), False),
                                (installed.replace('switch(', 'switch (', 1), True),
                                (installed.replace('return;', 'return ;'), True)):
            try:
                binding.bind(raw, changed, entry, active)
            except ValueError:
                rejects += 1
            else:
                raise ValueError('Altered map body admitted at ' + entry)
        if entry == '1454d0':
            start = source.index('__m128 native_load_half(')
            stop = source.index('long double native_fpatan(', start)
            bodies.append(source[start:stop])
        direct, _, _, _ = binding.calls(original)
        returns = binding.continuations(original)
        stubs.update(direct)
        pcs = sorted(set(re.findall(r's\.services\.instruction\((0x[a-f0-9]+u)\);', original)))
        pins[entry] = dict(source=digest(raw), installed=digest(installed),
                           instruction_count=len(pcs), continuations=returns)
        includes.add(route.owner[0])
        candidate = binding.labeled(original, original).replace('static void run_', 'bool candidate_', 1)
        hook = hook.replace('case 0u:return;', 'case 0u:return true;')
        hook = hook.replace('case 0xffffffffu:break;', 'case 0xffffffffu:return false;')
        bodies.append(original.replace('static void run_', 'void original_', 1))
        bodies.append(candidate.replace('return;', 'return true;').replace('{\n', '{\n' + hook, 1))
        cases.append(f'case 0x{entry}u:return compare_route(entry,n,c,t,original_{entry},candidate_{entry});')
        coverage.append(f'case 0x{entry}u:return {{{",".join(pcs)}}};')
    if not pins:
        raise ValueError('No routes for group ' + str(group))
    declarations = [f'void run_{target}(WorldState& s) {{ child(s,0x{target}u); }}' for target in sorted(stubs)]
    (tmp / 'map_bodies.inc').write_text('\n'.join(declarations + bodies))
    (tmp / 'map_headers.inc').write_text('\n'.join(f'#include "{path}"' for path in sorted(includes)))
    (tmp / 'map_cases.inc').write_text('\n'.join(cases))
    (tmp / 'map_coverage.inc').write_text('\n'.join(coverage))
    (tmp / 'map_entries.inc').write_text(','.join('0x' + e + 'u' for e in pins))
    (tmp / 'map_candidates.inc').write_text('\n'.join(
        f'case 0x{e}u:return candidate_{e}(s);' for e in pins))
    return pins, rejects


def hashes():
    inputs = [TEST, ROOT / 'tests/native_tu15_movement_differential.hpp',
              ROOT / 'tests/native_tu15_frame_misc_harness.hpp', Path(__file__).resolve(),
              Path(binding.__file__).resolve(), ROOT / 'tools/native_frame_move_contacts.py',
              ROOT / 'tools/native_frame_effect_runtime.py', ROOT / 'tools/native_frame_decals.py',
              ROOT / 'src/gameplay/units/native_tu15_effect_runtime_call.hpp',
              ROOT / 'src/physics/runtime/native_tu15_frame_world_queries_boundary.hpp',
              ROOT / 'src/physics/runtime/native_tu15_packed_sse.hpp',
              ROOT / 'src/gameplay/native_tu15_small_queries_common.hpp',
              ROOT / 'src/pstencil/native_tu15_light_point_transform.hpp',
              ROOT / 'tools/native_frame_backwash_live_original.py',
              ROOT / 'tools/observe_native_campaign_ai_vector_math_tu15.cpp']
    inputs.extend(ROOT / 'src' / r.owner[0] for r in binding.ROUTES.values())
    return {str(f.relative_to(ROOT)): sha256(f.read_bytes()).hexdigest() for f in sorted(set(inputs))}


def particle_flags(image, info, rows):
    """Check the two native particle-draw call sites with both incoming AF values."""
    import oracle_native_campaign_screen_lifecycle_tu15 as common

    # The tag accessor is virtual method 10. The last flag-producing
    # instruction is SHL ECX,4, which leaves AF undefined. At each return,
    # two ordinary loads precede AND. No flag is consumed before AND.
    pins = {0x45f300: '20b72200', 0x22b732: 'c1e1048b4411088b4024c3',
            0x177336: 'ff52288b0d14044f008b0025ffff0000',
            0x247db3: 'ff52288b1514044f008b0025ffff0000'}
    for pc, body in pins.items():
        if image.read(pc, len(body)//2) != bytes.fromhex(body):
            raise ValueError(f'Changed particle flag lifetime at {pc:x}')
    old = common.ENTRIES
    try:
        common.ENTRIES = (0x177339, 0x247db6)
        metadata = common.metadata(image)
    finally:
        common.ENTRIES = old
    sites = {0x177339, 0x17733f, 0x177341, 0x247db6, 0x247dbc, 0x247dbe}
    extra = [site for site in metadata['sites'] if site['instruction'] in sites]
    if len(extra) != len(sites):
        raise ValueError('Missing physical particle-return sites')
    info['sites'].extend(extra)
    pairs = []
    for entry, stop in ((0x177339, 0x177346), (0x247db6, 0x247dc3)):
        for fixture in rows:
            if fixture['entry'] != 0x22b720:
                continue
            for af in (0, 0x10):
                pairs.append(dict(fixture, entry=entry, name=f"flags_{entry:x}_{fixture['id']}_{af}",
                                  id=len(rows)+len(pairs), stop_before_entries=[stop],
                                  gp=[fixture['gp'][1], *fixture['gp'][1:]],
                                  eflags=(fixture['eflags'] & ~0x10) | af))
    return pairs


def physical(xbe, binary, tmp, env, pins):
    import native_frame_backwash_live_original as observer
    from oracle_smg_firing_1_1 import Xbe
    from validate_native_tu15_prt_helpers import PIN

    if sha256(xbe.read_bytes()).hexdigest() != PIN:
        raise ValueError('Expected the English TU1.5 image')
    image = Xbe(xbe)
    entries = tuple(int(name, 16) for name in pins)
    stop = observer.STOP
    # The two record calls run to completion. At other calls, stop before
    # any instruction of the child. Discover each stop from the Xbox code
    # and the fixture's virtual table, independently of the candidate.
    virtual = {0x1870c0: (0x123400, 0x123500), 0x2f1cc0: (0x124400, 0x2f0df0),
               0x2f6f40: (0x124410,), 0x2f9b30: (0x124420,)}
    linked = (0x325d70, 0x176a10)
    info, stops, wide = observer.metadata(
        image, {name: dict(sites=pin['instruction_count']) for name, pin in pins.items()}, extra=(), virtual=virtual)
    # Capstone marks the memory destination of MOVHPS as a read.
    # Verify its store encoding before collecting the ordered 8-byte write.
    if 0x1454d0 in entries:
        store, = (s for s in info['sites'] if s['instruction'] == 0x14554c)
        operand, = store['operands']
        if store['bytes'] != '0f17640204' or operand['bytes'] != 8:
            raise ValueError('Unexpected MOVHPS destination at 14554C')
        operand.update(read=False, write=True)
    if not set(linked).issubset(entries) and set(linked).intersection(entries):
        raise ValueError('Both linked record helpers must be present')
    data = subprocess.check_output([str(binary), '16', 'physical'], cwd=tmp, env=env, text=True)
    rows = [json.loads(line) for line in data.splitlines()]
    if [row['entry'] for row in rows] != [e for e in entries for _ in range(16)]:
        raise RuntimeError('Missing original map inputs')
    results = [row.pop('candidate') for row in rows]
    order = {row['entry'] for row in rows}
    constants = {0x461960: 16, 0x46a0e8: 4, 0x46a0d0: 4, 0x46e400: 16}
    for row in rows:
        row['stop_before_entries'] = sorted(set(stops[row['entry']]) - set(linked))
        for bank in row['banks']:
            base = bank['address']
            if base % 4096 or len(bank['before']) != 8192:
                raise ValueError('Expected complete page images')
            for address, size in constants.items():
                if base <= address < base + 4096:
                    if row['entry'] == 0x10c290 and address != 0x46a0d0:
                        continue
                    offset = address - base
                    if bytes.fromhex(bank['before'])[offset:offset+size] != image.read(address, size):
                        raise ValueError(f'Mismatched TU1.5 constant at {address:x}')
    controls = particle_flags(image, info, rows) if 0x22b720 in entries else []
    observer.build(image, tmp, rows)
    (tmp / 'metadata.json').write_text(json.dumps(info))
    (tmp / 'inputs.json').write_text(json.dumps(rows+controls, separators=(',', ':')))
    subprocess.run(['./observer', './reference', 'metadata.json', 'inputs.json', 'observed.json'],
                   cwd=tmp, timeout=90, check=True)
    proof = json.loads((tmp / 'observed.json').read_text())
    if proof['instruction_patches'] or proof['supplied_original_outcomes']:
        raise ValueError('Incomplete original image replay')
    control_results = proof['cases'][len(rows):]
    if len(control_results) != len(controls):
        raise RuntimeError('Missing physical particle caller cases')
    for n, (source, result) in enumerate(zip(controls, control_results, strict=True)):
        if (not result['completed'] or not result['live_x87_unchanged'] or result['id'] != source['id']
                or result['stopped_at'] != source['stop_before_entries'][0] or len(result['executed_sites']) != 3):
            raise ValueError('Incomplete particle caller replay')
        if n % 2:
            for key in ('boundary_gp', 'boundary_xmm', 'boundary_eflags', 'after_fp', 'banks', 'writes'):
                if result[key] != control_results[n-1][key]:
                    raise ValueError(f'Particle caller consumes shift AF in {key}')
    differences = []
    details = dict(backend='physical-unchanged-i386-offline', cases=len(rows),
                   original_instructions=proof['original_instructions'], owners=info['owners'],
                   metadata_sha256=sha256((tmp / 'metadata.json').read_bytes()).hexdigest())
    digest = sha256()
    counts = {name: dict(returns=0, prefixes=0) for name in pins}
    sites = set()
    stores = 0
    for row, candidate, reference in zip(rows, results, proof['cases'][:len(rows)], strict=True):
        name = f"{row['entry']:x}"
        if (not reference['completed'] or not reference['live_x87_unchanged']
                or row['id'] != reference['id']):
            raise ValueError(f'Original map execution incomplete at {name}')
        candidate['writes'] = observer.original_writes(candidate['writes'], wide)
        for key, actual in candidate.items():
            expected = reference[key]
            if actual == expected:
                continue
            if (key == 'boundary_eflags' and name == '22b720' and reference['stopped_at'] == stop
                    and controls and actual ^ expected == 0x10 and not actual & 0x10):
                differences.append(dict(id=row['id'], native=actual, hardware=expected))
                continue
            diff = actual, expected
            if key in ('writes', 'banks'):
                diff = next(((a, b) for a, b in zip(actual, expected) if a != b), (len(actual), len(expected)))
            raise RuntimeError(f"Original map mismatch at {name} case {row['id'] % 16} in {key} {str(diff)[:390]}")
        counts[name]['returns' if reference['stopped_at'] == stop else 'prefixes'] += 1
        digest.update(json.dumps(candidate, sort_keys=True).encode())
        sites.update(reference['executed_sites'])
        stores += len(reference['writes'])
    if not order.issubset(sites):
        raise RuntimeError('Missing map entries from the original run')
    completed = sum(values['returns'] for values in counts.values())
    print('i386', completed, 'returns,', len(rows)-completed, 'prefixes,', len(sites), 'sites,', stores, 'writes')
    return dict(**details, xbe_sha256=PIN, ordered_writes=stores, instruction_sites=len(sites),
                by_entry=counts, comparison_sha256=digest.hexdigest(), caller_flag_pairs=len(controls)//2,
                undefined_shift_af=differences)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cases', type=int, default=500)
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--group', choices=sorted(k for k, v in vars(binding).items() if k.isupper() and isinstance(v, tuple)))
    parser.add_argument('--compiler', default=os.environ.get('CXX', 'c++'))
    parser.add_argument('--xbe', type=Path, help='Replay the unchanged English TU1.5 image on i386')
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    if args.cases < 40 or not os.environ.get('HALO2_TEST_SCRATCH'):
        parser.error('Use tools/run_test.py with at least 40 cases')
    before = hashes()
    results = {}
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as path:
        tmp = Path(path)
        pins, rejects = fixtures(tmp, args.group)
        binary = tmp / 'routes'
        flags = ['-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math']
        if args.xbe:
            flags += ['-DHALO2_MAP_ROUTES_ORIGINAL']
        if args.sanitize:
            flags += ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
        subprocess.run([args.compiler, *flags, '-Iinclude', '-Isrc', '-I' + path,
                        str(TEST.relative_to(ROOT)), '-o', str(binary)], cwd=ROOT, check=True)
        env = {k: v for k, v in os.environ.items() if not k.startswith(('HALO2_CENSUS_', 'HALO2_REFERENCE_'))}
        for mode in ('normal', 'census'):
            run = subprocess.run([str(binary), str(args.cases), mode], cwd=tmp, env=env,
                                 stdout=subprocess.PIPE, text=True, check=True)
            rows = [json.loads(line) for line in run.stdout.splitlines()]
            if [row['entry'] for row in rows] != list(pins):
                raise RuntimeError('Map entry list mismatch in ' + mode)
            if mode == 'normal':
                for row in rows:
                    if row['resume_sites'] != len(pins[row['entry']]['continuations']):
                        raise RuntimeError('Missing child continuation ' + str(row))
            results[mode] = rows
            print(mode, sum(r['compared'] for r in rows), 'comparisons,',
                  sum(r['faults'] for r in rows), 'faults,', sum(r['resume_sites'] for r in rows),
                  'continuations,', sum(r['sites'] for r in rows), 'original instruction sites')
        original = physical(args.xbe, binary, tmp, env, pins) if args.xbe else None
    if before != hashes():
        raise RuntimeError('Map test inputs changed')
    if args.report:
        args.report.write_text(json.dumps(dict(source_sha256=before, compiler=args.compiler, flags=flags,
                                               entries=pins, rejections=rejects, results=results,
                                               original=original), indent=2) + '\n')


if __name__ == '__main__':
    main()
