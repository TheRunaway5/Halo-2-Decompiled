#!/usr/bin/env python3
"""Compare native TU1.5 body-island transfers with retained dispatch and i386."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import random
import re
import statistics
import subprocess
import tempfile

from validate_native_object_scalar_transfer_tu15 import ROOT, STATS, UNITS, Xbe, sha
from validate_native_tu15_prt_helpers import PIN, physical_original
from validate_native_motion_position_tu15 import LIVE, WORLD, DISPATCHER

TEST = 'tests/native_tu15_body_island_transfer_tests.cpp'
TRANSFORM = 'src/physics/runtime/native_tu15_component_transform.hpp'
TICK = 'src/physics/runtime/native_tu15_object_component_tick.hpp'
REFERENCE = 'HALO2_REFERENCE_BODY_ISLAND_TRANSFER'
BANKS = ((0x61000000, 8192), (0x62000000, 8192))
SITES = ((0x1d903c, 0x1d9043, 0x1d904b), (0x1d71f0, 0x1d71fc, 0x1d7204))


def cases(image, directory):
    rows = []
    rng = random.Random(0x315c90)
    trace = [0x315c90]
    for entry, site, stop in SITES:
        call = image.read(site, 5)
        if call[0] != 0xe8 or site + 5 + int.from_bytes(call[1:], 'little', signed=True) != 0x315c90:
            raise ValueError(f'Unexpected {site:x} target')
        trace.extend([site, site + 5])
        for n in range(72):
            banks = {at: bytearray(size) for at, size in BANKS}

            def put(address, word, width=4):
                for base, data in banks.items():
                    if base <= address <= base + len(data) - width:
                        data[address-base:address-base+width] = word.to_bytes(width, 'little')
                        return
                raise ValueError('Escaped original comparison banks')

            sp = 0x62000ff0 + (n % 8) * 4
            body, island = 0x610002c0 + (n % 4) * 4, 0x61000440 if n % 5 else 0
            active = (0, 1, 2, 128, 255, 0x55)[n % 6]
            if n % 17 == 1:
                body = sp - 4 - 0x44
                island = sp + 15  # The first PUSH changes the body field.
            elif n % 17 == 2:
                island = sp - 8 - 0x29  # Activity aliases the return byte.
            put(body + 0x44, 0 if body + 0x44 == sp - 4 else island)
            if island:
                put(island + 0x29, active, 1)
            put(sp, 0x63000000)
            put(sp + 15, 0xa5, 1)
            gp = [rng.getrandbits(32) for _ in range(8)]
            gp[4] = sp
            if site == 0x1d9043:
                gp[7] = body
            else:
                gp[3] = 0x60 * (n % 3)
                gp[7] = 0x61000600
                put(gp[7] + 0x70, 0x61000800)
                put(0x61000840 + gp[3], body)
            rows.append(dict(id=len(rows), name=f'island-{site:x}-{n}', entry=entry, site=site, body=body,
                             gp=gp, xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in range(8)],
                             eflags=0x202 | (rng.getrandbits(12) & 0x8d5),
                             before_fp=[(0x7f, 0x27f, 0x37f)[n % 3] | (n % 4 << 10),
                                        0x4100 | ((n % 8) << 11) | (n & 31),
                                        0x1f80 | ((n // 4 % 4) << 13) | (n & 63)],
                             live_x87=[], matrix=0, source=0, max_steps=50, stop_before_entries=[stop],
                             banks=[dict(address=at, before=data.hex()) for at, data in banks.items()]))
    result, proof = physical_original(image, rows, directory, entries=(0x1d8fa0, 0x1d6fb0, 0x315c90),
        regions=BANKS, trace_calls=[dict(entry=pc, arguments=int(pc == 0x315c90), gp=True, xmm=True) for pc in trace],
        trace_extended=True, preserve_x87_prefix=True, capture_boundary_x87=True)
    for row, end in zip(rows, result['cases'], strict=True):
        site, top = row['site'], row['gp'][4]
        if (row['id'] != end['id'] or not end['completed'] or not end['live_x87_unchanged'] or
                end.get('stopped_at') != row['stop_before_entries'][0] or
                [c['entry'] for c in end['calls']] != [site, 0x315c90, site + 5]):
            raise ValueError('Incomplete island comparison ' + row['name'])
        _, child, resume = end['calls']
        if (child['arguments'] != [top + 15] or child['gp'][1] != row['body'] or
                child['gp'][4] != top - 8 or resume['gp'][4] != top or resume['gp'][0] != top + 15):
            raise ValueError('Body query ABI mismatch')
        writes = end['writes']
        if ([w['address'] for w in writes] != [top - 4, top - 8, top + 15] or
                [len(w['written']) for w in writes] != [8, 8, 2]):
            raise ValueError('Unexpected body query writes')
        row.update(final_gp=end['boundary_gp'], final_eflags=end['boundary_eflags'],
                   final_xmm=end['boundary_xmm'], final_fp=end['after_fp'], writes=writes)
        for initial, measured in zip(row['banks'], end['banks'], strict=True):
            if initial['address'] != measured['address']:
                raise ValueError('Physical bank moved')
            initial['after'] = measured['after']
    proof.update(scope='1D903C and 1D71F0 through the first result comparison, including 315C90',
                 ordered_stores=len(rows) * 3)
    return rows, proof


def bindings(directory, aliases):
    import native_phantom_island_replacements as phantom
    source = (ROOT / WORLD).read_text()
    live = (ROOT / LIVE).read_text()
    observed, selected = phantom.install(source, source)
    if '315c90' not in selected:
        raise ValueError('Missing authenticated island body')
    if aliases:
        observed = (aliases / Path(WORLD).relative_to('src')).read_text()
        live = (aliases / Path(LIVE).relative_to('src')).read_text()
        if 'native_object_motion_tail::bridge<0x1d8fa0u>' not in live:
            raise ValueError('Missing prepared motion owner')
    dispatch = re.search(r'^static void dispatch\(WorldState &s,.*', live, re.M)[0]
    if ('0x315c90u' in dispatch or 's.required(site,target,tail)' not in dispatch or
            'native_object_component_tick::bridge(s, dispatch, run_fa430)' not in live or
            '{0x315c90u,0x3121a0u,Module::World},' not in
            (ROOT / 'src/physics/physics_live_entries_tu15.hpp').read_text()):
        raise ValueError('LiveSupport body-island boundary changed')
    body = re.search(r'^static void run_3121a0\(ObservedWorldState &s\) \{.*?^\}', observed, re.M | re.S)[0]
    if 'native_phantom_island_detail::query_body(s,' not in body:
        raise ValueError('Missing prepared island owner')
    (directory / 'island_owner.inc').write_text(
        source[source.index('struct ObservedWorldState :'):source.index('// END authenticated physics world observation')]
        + '\n' + body + '\n')
    # Keep each complete executable method available for the full path.
    # A separate public test entry executes the same call through CMP and
    # stops at the physical boundary before the caller branches.
    blocks = {'leaf': body}
    for file, level, first, after, insert, finish in (
            (TRANSFORM, 'transform', '        reached(query_body);', '        if (flags.zf) {',
             '    void set_body() {', '        this->publish(0x1d9048u);\n'),
            (TICK, 'tick', '        reg(ecx)=load(0x1d71f0u', '        at(0x1d7204u);', '    void update() {', '')):
        header = (ROOT / file).read_text()
        start = header.index(first)
        block = header[start:header.index(after, start)]
        if (block.count('native_body_island_transfer::query(') != 1 or block.count('flags.minus(active,') != 1 or
                header.count(insert) != 1):
            raise ValueError('Changed body-island caller')
        blocks[level] = block
        header = header.replace(insert, '    void compare_slice() {\n' + block + finish + '    }\n' + insert)
        (directory / f'island_{level}.inc').write_text(header)
    return {'full_alias': bool(aliases), **{name: hashlib.sha256(text.encode()).hexdigest()
                                        for name, text in blocks.items()}}


SOURCES = (LIVE, WORLD, TEST, TRANSFORM, TICK, *UNITS[:3], 'include/halo2/source_runtime_write_protection.hpp',
           'src/runtime/source_runtime_write_protection.inc', 'src/physics/physics_live_entries_tu15.hpp',
           'src/physics/runtime/physics_contact_runtime_internal.hpp', 'tests/native_tu15_motion_transfer_common.hpp',
           'tools/validate_native_body_island_transfer_tu15.py', 'tools/validate_native_tu15_prt_helpers.py',
           'tools/native_phantom_island_replacements.py',
           *(f'src/physics/runtime/native_tu15_{name}.hpp' for name in
             ('body_island_transfer', 'body_island_transfer_kernel', 'motion_transfer_policy',
              'motion_call', 'motion_position', 'object_tick', 'phantom_island', 'required_owner_policy')))


def sources():
    dispatcher = (ROOT / DISPATCHER).read_text()
    for marker in ('const native_body_island_transfer::Scope island(frame,active,*this,&lease);',
                   'body_island.emplace(frame,active,*this);'):
        if dispatcher.count(marker) != 1:
            raise ValueError('Changed island scope in the World')
    return {p: sha(ROOT / p) for p in SOURCES}


def exercise(binary, fixture, env, report):
    modes = [('direct', ''), ('reference', REFERENCE), ('world', 'HALO2_REFERENCE_PHANTOM_ISLAND'),
             ('transform', 'HALO2_REFERENCE_OBJECT_MOTION_TAIL'), ('tick', 'HALO2_REFERENCE_OBJECT_COMPONENT_TICK'),
             ('verification', 'HALO2_VERIFY_OBJECT_MOTION_TAIL'), ('dispatch', 'HALO2_REFERENCE_WRITE_DISPATCH'),
             ('scalar', 'HALO2_REFERENCE_WARM_SCALAR_STORE'), ('fusion', 'HALO2_REFERENCE_DIRECT_WRITE_FUSION')]
    for mode, flag in modes:
        controls = {flag: '1'} if flag else {}
        result = subprocess.run([binary, fixture, mode], env={**env, STATS: '1', **controls},
                                capture_output=True, text=True, timeout=100)
        if result.returncode:
            raise RuntimeError(mode + ': ' + result.stderr[-4000:])
        data = json.loads(result.stdout)
        report[mode] = data
        if data['physical'] != 144 or data['ordered'] != report['physical']['ordered_stores'] or data['full'] != 16:
            raise ValueError('Incomplete body-island comparison')
        if mode == 'direct':
            match = re.fullmatch(r'Native body island: ((?:[a-z_]+=\d+\s*)+)', result.stderr)
            if not match:
                raise ValueError('Missing transfer counters: ' + result.stderr)
            stats = {k: int(v) for k, v in re.findall(r'([a-z_]+)=(\d+)', match[1])}
            if (stats['calls'] != stats['transform'] + stats['tick'] + stats['declined'] or
                    not all(stats.values()) or any(stats[k] != data[k] for k in ('transform', 'tick', 'presented')) or
                    stats['faults'] != 12):
                raise ValueError('Unexpected transfer or post-push refusal count')
            report['statistics'] = stats
        else:
            expected = report['direct']
            if (data['tick'] or data['transform'] or data['presented'] or data['faults'] != expected['faults']
                    or data['external'] != expected['external'] + expected['transform'] + expected['tick']):
                raise ValueError(f'Incorrect forced transfer in {mode}')


def timing(binary, fixture, env, cpu):
    pairs = []
    command = ['taskset', '-c', str(cpu)] if cpu is not None else []
    for n in range(13):
        pair = {}
        for mode in (('direct', 'reference') if n % 2 else ('reference', 'direct')):
            result = subprocess.check_output([*command, binary, fixture, 'bench'], text=True, timeout=60,
                                             env={**env, REFERENCE: '1' if mode == 'reference' else ''})
            pair[mode] = json.loads(result)['ns']
        pairs.append(pair)
    return dict(scope='Isolated 1D903C through 1D9048 in SourceRuntimeMemory. Includes the selected World '
                      'owner and packet boundary. Excludes full World dispatch, gameplay and rendering.',
                samples_ns=pairs, cpu=cpu, iterations_per_process=100000,
                medians_ns={k: statistics.median(p[k] for p in pairs) for k in ('direct', 'reference')},
                direct_minus_reference_quartiles_ns=statistics.quantiles(
                    [p['direct'] - p['reference'] for p in pairs], n=4, method='inclusive'))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--report', type=Path)
    parser.add_argument('--prepared-root', type=Path, help='Optional build/native-operands directory')
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--sanitizers', action='store_true')
    parser.add_argument('--benchmark', action='store_true')
    parser.add_argument('--cpu', type=int)
    args = parser.parse_args()
    if sha(args.xbe) != PIN:
        raise ValueError('Expected the English TU1.5 executable')
    image = Xbe(args.xbe)
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as work:
        scratch = Path(work)
        report = dict(scratch=work, sanitizers=args.sanitizers, retained_large_artifacts=[], xbe_sha256=PIN,
                      source_sha256=sources(), dispatcher_sha256=sha(ROOT / DISPATCHER),
                      owners=bindings(scratch, args.prepared_root),
                      full_scope='Original parent methods with controlled neighbors including republished body pointers')
        rows, report['physical'] = cases(image, scratch)
        binary, fixture = scratch / 'check', scratch / 'cases.json'
        fixture.write_text(json.dumps(rows))
        command = [args.compiler, '-std=c++20', '-O1' if args.sanitizers else '-O2', '-fno-fast-math',
                   '-frounding-math', '-ffp-contract=off', '-ffunction-sections', '-fdata-sections',
                   '-Wl,--gc-sections', '-pthread', '-I' + str(ROOT / 'include'), '-I' + str(ROOT / 'src'),
                   '-I' + str(scratch), *(str(ROOT / path) for path in (TEST, *UNITS[:3])), '-o', str(binary)]
        if args.sanitizers:
            command.extend(('-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer'))
        subprocess.run(command, check=True, timeout=300)
        report['compiler_command'] = command
        env = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_') or k == 'HALO2_TEST_SCRATCH'}
        exercise(binary, fixture, env, report)
        if args.benchmark:
            report['benchmark'] = timing(binary, fixture, env, args.cpu)
        if sources() != report['source_sha256']:
            raise ValueError('Compiled sources changed during the comparison')
        report['dispatcher_after_sha256'] = sha(ROOT / DISPATCHER)
        report['passed'] = True
        if args.report:
            args.report.parent.mkdir(exist_ok=True, parents=True)
            args.report.write_text(json.dumps(report, indent=2) + '\n')
        print(json.dumps({k: report[k] for k in ('direct', 'reference', 'statistics')}))


if __name__ == '__main__':
    main()
