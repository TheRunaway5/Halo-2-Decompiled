#!/usr/bin/env python3
"""Direct 3EB10 calls from the DeathCycle and ParticleDraw frame owners."""
import argparse
import copy
import hashlib
import json
import os
from pathlib import Path
import re
import statistics
import subprocess
import tempfile

import native_frame_misc_replacements as binding
import oracle_native_campaign_screen_lifecycle_tu15 as original
from oracle_smg_firing_1_1 import Xbe
from validate_native_indexed_datum_gate_frame_tu15 import corpus as gate_cases
from validate_native_particle_draw_indexed_gate_tu15 import REGIONS, corpus as draw_cases
from validate_native_tu15_prt_helpers import PIN, physical_original

ROOT = Path(__file__).resolve().parents[1]
DEATH = 'src/gameplay/units/death_cycle_runtime_tu15_generated.cpp'
DRAW = 'src/rendering/effects/source_effect_particle_draw_tu15_generated.cpp'
LIVE = 'src/physics/physics_live_support_tu15_generated.cpp'
EFFECT = 'src/rendering/effects/source_effect_particle_frame_tu15_generated.cpp'
COMBAT = 'src/gameplay/units/source_combat_action_tu15_generated.cpp'
TEST = 'tests/native_tu15_indexed_gate_transfer_tests.cpp'
UNITS = ('src/runtime/source_runtime_memory.cpp', 'src/runtime/source_runtime_snapshot_bytes.cpp',
         'src/assets/cache_file_snapshot.cpp')
SOURCES = (*UNITS, DEATH, DRAW, LIVE, EFFECT, COMBAT, TEST, 'tools/validate_native_indexed_gate_transfer_tu15.py',
           'tools/native_frame_misc_replacements.py', 'src/physics/physics_live_world_tu15.cpp',
           'include/halo2/native_tu15_indexed_datum_gate_kernel.hpp',
           *(f'src/gameplay/objects/native_tu15_{name}.hpp' for name in (
             'indexed_datum_gate_source_owner', 'indexed_datum_gate_source_frame',
             'indexed_gate_transfer', 'indexed_gate_transfer_kernel')),
           *(f'src/gameplay/units/native_tu15_{name}.hpp' for name in (
             'effect_runtime_locations', 'effect_activity', 'effect_activity_systems')),
           *(f'src/rendering/effects/native_tu15_{name}.hpp' for name in (
             'particle_draw_routing', 'effect_elements_draw', 'effect_elements_draw_systems',
             'effect_particle_frame_resolve_event_location_basis',
             'effect_particle_frame_resolve_event_location_basis_systems')))
BANKS = tuple(sorted((*REGIONS, (0x4f7000, 4096))))
SITES = (0x177152, 0x17756e, 0x17b4bd, 0x17ba8e, 0x17c5ff)
STOPS = {0x17756a: 0x177594, 0x17b46e: 0x17b540, 0x17ba8a: 0x17ba95}
REFERENCE = 'HALO2_REFERENCE_INDEXED_GATE_TRANSFER'
STATS = 'HALO2_NATIVE_FRAME_TICK_STATS'


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def cases(image):
    rows = draw_cases(image)
    for row in rows:
        row['banks'].append(dict(address=0x4f7000, before=bytes(4096).hex()))
        row['banks'].sort(key=lambda bank: bank['address'])
    base = gate_cases(image)
    for entry in (*STOPS, 0x17c5c0):
        for n, prior in enumerate(base):
            row = copy.deepcopy(prior)
            banks = {bank['address']: bytearray.fromhex(bank['before']) for bank in row['banks']}
            for start, size in BANKS:
                banks.setdefault(start, bytearray(size))

            def put(address, value, width=4):
                for start, data in banks.items():
                    if start <= address <= start + len(data) - width:
                        offset = address - start
                        data[offset:offset + width] = (value & (2 ** (8 * width) - 1)).to_bytes(width, 'little')
                        return
                raise ValueError('3EB10 linked input escaped declared banks')

            g = row['gp']
            sp, datum = g[4], g[2]
            effect, slots, tags, game, source = 0x61003200, 0x61003400, 0x61003500, 0x61003600, 0x61003700
            put(effect + 0x20, datum, 2)
            put(effect + 0x48, 0xffffffff)
            g[2] = 0x5af800aa
            if entry == 0x17756a:
                g[5] = effect
                put(effect + 0xc, 0x400 if n % 2 else 0, 2)
            elif entry == 0x17b46e:
                g[2], g[3], g[6] = slots, 0, source
                put(slots + 0x44, 0x61003800)
                put(source, -1 if n % 2 else 3, 2)
                put(sp + 0x1c, effect)
                put(sp + 0x20, 0)
                put(sp + 0x24, n % 4)
            elif entry == 0x17ba8a:
                g[6] = effect
            else:
                g[3] = 0x80010000
                put(0x4f720c, slots)
                put(slots + 0x44, effect)
                put(0x4f0414, tags)
                put(tags + 8, tags + 0x40)
                put(effect + 4, 0)
                put(effect + 2, 2 + 8 * (n % 2), 2)
                put(0x51df50, game)
                put(game + 5, 1, 1)
                put(effect + 0x48, 4 if n % 2 else -1)
            if n % 9 == 8:
                # The selected row aliases the saved ESI. A successful
                # speculative read would see stale data before the push.
                reserve = {0x17b46e: 4, 0x17c5c0: 8}.get(entry, 0)
                put(0x610014b0, sp - reserve - 8)
                put(effect + 0x20, effect if entry != 0x17756a else g[6], 2)
                row['alias'] = True
            if entry in STOPS:
                row['stop_before_entries'] = [STOPS[entry]]
            row.update(id=len(rows), entry=entry, max_steps=512, name=f'indexed-transfer-{entry:x}-{n}',
                       banks=[dict(address=start, before=banks[start].hex()) for start, _ in BANKS])
            rows.append(row)
    return rows


def physical(image, rows, directory):
    initial = original.metadata
    code = original._Code(image, '.text')
    for site in SITES:
        raw = image.read(site, 7)
        if (raw[0] != 0xe8 or site + 5 + int.from_bytes(raw[1:5], 'little', signed=True) != 0x3eb10 or
                raw[5:] != b'\x84\xc0'):
            raise ValueError(f'Changed original 3EB10 call/TEST at {site:x}')

    def metadata(image):
        result = initial(image)
        for site in result['sites']:
            if code.at(site['instruction']).mnemonic == 'test':
                for operand in site['operands']:
                    if operand['write']:
                        raise ValueError('Unexpected TEST store')
                    operand['read'] = True
        return result
    try:
        original.metadata = metadata
        observed, proof = physical_original(image, rows, directory,
            entries=(0x1770c0, 0x16ea60, 0x178070, 0x1772c0, 0x17b450, 0x17ba50, 0x17c5c0, 0x3eb10),
            regions=BANKS, preserve_x87_prefix=True, capture_boundary_x87=True,
            trace_calls=[dict(entry=pc, arguments=0, gp=True)
                         for pc in (0x3eb10, *SITES, *(site + 5 for site in SITES))],
            trace_extended=True)
    finally:
        original.metadata = initial
    counts = {hex(site): 0 for site in SITES}
    visits = set()
    stores = distinct_per_case = full = 0
    for row, end in zip(rows, observed['cases'], strict=True):
        stop = STOPS.get(row['entry'])
        if row['id'] != end['id'] or not end['completed'] or not end['live_x87_unchanged']:
            raise ValueError('Incomplete physical run ' + row['name'])
        if stop and end.get('stopped_at') != stop:
            raise ValueError('Missing physical continuation ' + row['name'])
        full += int(not stop)
        # executed_sites is a set of PCs encountered, not a sequence.
        # Count each real call with the ordered child and return trace.
        visits.update(end['executed_sites'])
        distinct_per_case += len(end['executed_sites'])
        stores += len(end['writes'])
        path = [c['entry'] for c in end['calls']]
        requested = [pc for pc in path if pc in SITES]
        if path != [pc for site in requested for pc in (site, 0x3eb10, site + 5)]:
            raise ValueError('Missing genuine direct call and return')
        for site in requested:
            counts[hex(site)] += 1
        row.update(final_gp=end['boundary_gp'], final_eflags=end['boundary_eflags'],
                   final_xmm=end['boundary_xmm'], final_fp=end['after_fp'], writes=end['writes'])
        for prior, final in zip(row['banks'], end['banks'], strict=True):
            prior['after'] = final['after']
    if not all(counts.values()):
        raise ValueError('Not all five parent calls reached')
    proof.update(call_sites=counts, full_returns=full, prefixes=len(rows)-full,
                 summed_distinct_pcs_per_case=distinct_per_case,
                 visited_sites=len(visits), ordered_stores=stores)
    return proof


def bindings(directory, death=None, draw=None, live=None):
    output, sites = [], {}
    canonical = {unit: (ROOT / unit).read_text() for unit in (DEATH, DRAW, LIVE, EFFECT, COMBAT)}
    output.append(re.search(r'^std::uint32_t sign_extend\(.*?^\}', canonical[DRAW], re.M | re.S)[0])
    for unit, name, external in ((DEATH, '17ba50', True), (DEATH, '17c5c0', True),
                                 (COMBAT, '17ba50', False), (LIVE, '17ba50', False), (LIVE, '17c5c0', False)):
        found = binding.body(canonical[unit], name)
        if not binding.admitted(canonical[unit], name):
            raise ValueError('Unrecognized source ' + name)
        if ('::bridge<true>' in binding.prefix(name, found)) != external:
            raise ValueError('Incorrect DeathCycle specialization ' + name)
    for unit, name, prepared in ((DRAW, '1770c0', draw), (DEATH, '17c5c0', death)):
        source = canonical[unit]
        found = binding.body(source, name)
        dispatch = re.search(r'^static void dispatch\(WorldState &s,.*', source, re.M)[0]
        suffix = 'default:s.required(site,target,tail);return;}}' if unit == DRAW else 's.required(site,target,tail);}'
        if '0x3eb10u' in dispatch or not dispatch.endswith(suffix):
            raise ValueError('Changed external 3EB10 route ' + name)
        alias = prepared.read_text() if prepared else binding.install(source, source, [name])[0]
        body = binding.body(alias, name)[0]
        if binding.prefix(name, found) not in body:
            raise ValueError('Changed specialization ' + name)
        reference = re.search(r'^void native_frame_misc_reference_' + name + r'\(.*?^\}', alias, re.M | re.S)[0]
        output.append('namespace original {\n' + found[0] + '\n}\nnamespace bound {\n' + reference + '\n' + body + '\n}')
        sites[name] = dict(full_alias=bool(prepared), body_sha256=hashlib.sha256(body.encode()).hexdigest())

    # The three other entries start and stop inside the original caller.
    # Copy their literal instruction intervals, with the true child dispatch.
    for unit, owner, entry in ((DRAW, '1772c0', 0x17756a), (DEATH, '17ba50', 0x17ba8a),
                               (DEATH, '17b450', 0x17b46e)):
        body = binding.body(canonical[unit], owner)[0]
        text = re.search(r'^(?:L\w+: )?if\(s\.services\.instruction\)\{s\.services\.instruction\(0x' +
                         f'{entry:x}' + r'u\);.*?(?=^(?:L\w+: )?if\(s\.services\.instruction\)\{s\.services\.instruction\(0x' +
                         f'{STOPS[entry]:x}' + r'u\);)', body, re.M | re.S)[0]
        if text.count('0x3eb10u') != 1:
            raise ValueError('Missing original gate edge ' + owner)
        sites[owner] = dict(interval_sha256=hashlib.sha256(text.encode()).hexdigest())
        output.append('namespace original {\nstatic void run_' + f'{entry:x}' + '(WorldState &s) {\n'
                      + text + f'L{STOPS[entry]:x}: return;\n' + '}\n}')

    # Isolate the raw bodies beneath pre-existing native owner guards. Keep
    # the real 16EA60 and 178070 siblings, including the data-array scan.
    for unit, name in ((EFFECT, '16ea60'), (EFFECT, '178070'), (LIVE, '3eb10')):
        body = binding.body(canonical[unit], name)[0]
        raw = body[body.index('if(s.services.instruction)'):]
        output.append('namespace original {\nstatic void run_' + name + '(WorldState &s) {\n' + raw + '\n}')
        if name == '3eb10':
            if live:
                body = binding.body(live.read_text(), name)[0]
            if 'native_indexed_datum_gate_owner_detail::bridge<' not in body:
                raise ValueError('Original child binding is missing')
            sites[name] = dict(full_alias=bool(live), body_sha256=hashlib.sha256(body.encode()).hexdigest())
            output.append('namespace bound {\n' + body + '\n}')
    (directory / 'indexed_gate.inc').write_text('\n'.join(output) + '\n')
    return sites


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path)
    parser.add_argument('--prepared-death', type=Path)
    parser.add_argument('--prepared-draw', type=Path)
    parser.add_argument('--prepared-live', type=Path)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--sanitizers', action='store_true')
    parser.add_argument('--benchmark', action='store_true')
    args = parser.parse_args()
    if sha(args.xbe) != PIN:
        raise ValueError('Expected the original TU1.5 executable')
    image = Xbe(args.xbe)
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as work:
        scratch = Path(work)
        report = dict(owners=bindings(scratch, args.prepared_death, args.prepared_draw, args.prepared_live),
                      scratch=str(scratch), retained_large_artifacts=[], sanitizers=args.sanitizers)
        rows = cases(image)
        report['physical'] = physical(image, rows, scratch)
        fixture = scratch / 'cases.json'
        fixture.write_text(json.dumps(rows))
        binary = scratch / 'check'
        command = [args.compiler, '-std=c++20', '-O2' if args.sanitizers else '-O3',
                   '-fno-fast-math', '-frounding-math', '-ffp-contract=off', '-ffunction-sections',
                   '-fdata-sections', '-Wl,--gc-sections', '-pthread', '-I' + str(ROOT / 'include'),
                   '-I' + str(ROOT / 'src'), '-I' + str(scratch),
                   *(str(ROOT / path) for path in (TEST, *UNITS)), '-o', str(binary)]
        if args.sanitizers:
            command.extend(('-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer'))
        subprocess.run(command, timeout=240, check=True)
        report.update(compiler_command=command, source_sha256={path: sha(ROOT / path) for path in SOURCES})
        env = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_') or k == 'HALO2_TEST_SCRATCH'}
        for mode, flag in [('direct', ''), ('ordinary', REFERENCE), ('child_reference', 'HALO2_REFERENCE_INDEXED_DATUM_GATE')]:
            controls = {flag: '1'} if flag else {}
            result = subprocess.run([binary, fixture, mode], env={**env, STATS: '1', **controls},
                                    capture_output=True, text=True, timeout=100)
            if result.returncode:
                raise RuntimeError(result.stderr[-4000:])
            actual = json.loads(result.stdout)
            report[mode] = actual
            if mode == 'direct':
                match = re.fullmatch(r'Native indexed gate: calls=(\d+) elements=(\d+) views=(\d+) '
                                     r'locations=(\d+) basis=(\d+) activity=(\d+) matches=(\d+) stores=(\d+) '
                                     r'policy=(\d+) inputs=(\d+) writes=(\d+)\s*', result.stderr)
                if (not match or int(match[1]) != actual['direct'] or
                        not all(int(count) for count in match.groups()) or
                        sum(map(int, match.groups()[1:6])) != actual['direct']):
                    raise RuntimeError('Mismatched indexed gate counters: ' + result.stderr)
                report['statistics'] = result.stderr.strip()
            if actual['ordered'] != report['physical']['ordered_stores'] or actual['physical'] != len(rows):
                raise RuntimeError('Incomplete physical comparison')
        if args.benchmark:
            timings = dict(direct=[], ordinary=[])
            for n in range(9):
                for mode in (('direct', 'ordinary') if n % 2 else ('ordinary', 'direct')):
                    result = subprocess.check_output([binary, fixture, 'bench'], text=True,
                                                     env={**env, REFERENCE: '1' if mode == 'ordinary' else ''})
                    timings[mode].append(json.loads(result)['ns'])
            report['microbenchmark'] = dict(samples=timings, median_ns={k: statistics.median(v) for k, v in timings.items()},
                                            scope='isolated 1770C0 with one matched 3EB10 and three sibling calls in SourceRuntimeMemory')
        report['passed'] = True
        if args.report:
            args.report.parent.mkdir(parents=True, exist_ok=True)
            args.report.write_text(json.dumps(report, indent=2) + '\n')
        print(json.dumps({k: report[k] for k in ('direct', 'ordinary', 'child_reference', 'statistics')}))


if __name__ == '__main__':
    main()
