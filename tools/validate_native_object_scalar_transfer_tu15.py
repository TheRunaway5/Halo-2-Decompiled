#!/usr/bin/env python3
"""Compare typed object-function transfers with their original TU1.5 callers and BCB70."""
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
from validate_native_projectile_function_query_frame_tu15 import corpus as seed
from validate_native_tu15_prt_helpers import PIN, physical_original

ROOT = Path(__file__).resolve().parents[1]
DEATH = 'src/gameplay/units/death_cycle_runtime_tu15_generated.cpp'
TRAIL = 'src/rendering/effects/source_contrail_geometry_tu15_generated.cpp'
LOOP = 'src/audio/source_object_loop_audio_tu15_generated.cpp'
SOUND = 'src/audio/native_tu15_sound_kernels_object_loop_sources.cpp'
RESOLVER = 'src/audio/native_tu15_sound_kernels_object_loop.cpp'
LIVE = 'src/physics/physics_live_support_tu15_generated.cpp'
FOLLOW = 'src/gameplay/units/native_tu15_effect_follow_systems.hpp'
TEST = 'tests/native_tu15_object_scalar_transfer_tests.cpp'
SYMBOLS = 'src/rendering/effects/source_effect_compiled_symbols_tu15.cpp'
NAMES = 'src/rendering/effects/source_object_function_symbols_tu15.inc'
UNITS = ('src/runtime/source_runtime_memory.cpp', 'src/runtime/source_runtime_snapshot_bytes.cpp',
         'src/assets/cache_file_snapshot.cpp', SYMBOLS)
SOURCES = (*UNITS, DEATH, TRAIL, LOOP, SOUND, RESOLVER, 'src/audio/native_tu15_sound_object_loop.hpp',
           LIVE, FOLLOW, TEST, NAMES, 'tools/validate_native_object_scalar_transfer_tu15.py',
           'tools/native_frame_misc_replacements.py', 'src/physics/physics_live_world_tu15.cpp',
           'src/gameplay/units/native_tu15_effect_follow.hpp', 'src/rendering/effects/native_tu15_contrails_update.hpp',
           *(f'src/gameplay/objects/native_tu15_object_{name}.hpp' for name in ('function_scalar_source_owner',
             'function_scalar_frame', 'function_scalar_kernel', 'scalar_transfer', 'scalar_transfer_kernel')))
BANKS = ((0x46a000, 4096), (0x474000, 4096), (0x4ec000, 4096), (0x4f0000, 4096),
         (0x51d000, 4096), (0x61000000, 16384), (0x62000000, 4096))
INTERVALS = ((DEATH, '17c370', 0x17c46c, 0x17c49c), (TRAIL, '17ead0', 0x17eb70, 0x17eb7b))
SITES = (0x17c47c, 0x17c497, 0x17eb76, 0x18fc9d, 0x18d616)
REFERENCE = 'HALO2_REFERENCE_OBJECT_SCALAR_TRANSFER'
STATS = 'HALO2_NATIVE_FRAME_TICK_STATS'


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def cases(image):
    rows = []
    one, zero = 0x30005a6, 0x40005a7
    for _, _, entry, stop in INTERVALS:
        for n, row in enumerate(seed(image, True)[:160]):
            banks = {b['address']: bytearray.fromhex(b['before']) for b in row['banks']}
            for start, size in BANKS:
                banks.setdefault(start, bytearray(size))

            def put(address, value, width=4):
                for start, size in BANKS:
                    if start <= address <= start + size - width:
                        offset = address - start
                        banks[start][offset:offset + width] = (value & (2 ** (8 * width) - 1)).to_bytes(width, 'little')
                        return
                raise ValueError('Scalar input escaped the declared banks')

            effect, table, slot, body = 0x61000400, 0x61001000, 0x61001200, 0x61001500
            obj = (0x87ff0000, 0x12340001, 0x8000ffff, 0xffffffff)[n // 16 % 4]
            keys = (one, zero, 0, 0x7fffffff if obj == 0xffffffff else zero)
            first, second = keys[n % 4], keys[n // 4 % 4]
            authored, cached = 128 <= n < 144, n >= 144
            if authored:
                first = 0x147abbcc
            g = row['gp']
            put(effect + 0x48, obj)
            put(effect + 0x10, first)
            put(effect + 0x14, second)
            put(0x4ecbd0, table)
            put(table + 0x44, slot - 12 * (obj & 0xffff))
            put(slot + 8, body)
            put(body + 0xc0, (0, 1, 0xfdff, 0x8001)[n // 4 % 4], 2)
            # No registered callback, inherited object or matching functions.
            put(body, 0)
            put(body + 4, 0)
            put(body + 0xaa, 0, 1)
            put(0x474b90, 0x61001900)
            put(0x61001984, 0)
            put(0x4f0414, 0x61001a00)
            put(0x61001a08, 0x61001b00)
            put(0x61001b64, 0)
            if cached:
                put(body + 0xc0, 0x200, 2)
                put(0x51daf4, 0x61002000)
                put(0x51df54, 0x61002400)
                put(0x61002408, 5)
                for i, key in enumerate((first, second)):
                    base = 0x61002000 + 20 * i
                    put(0x61002280 + i * 4, obj)
                    put(base, key)
                    put(base + 4, 0x3f000000)
                    put(base + 8, 0x40800000)
                    put(base + 12, 3)
                    put(base + 16, 4 if n % 2 else 1)
            if n >= 64:
                put(0x46a0d0, (0x7fa05678, 1, 0x80000000, 0x7fc0a55a, 0xff800000)[n % 5])
            if entry == 0x17c46c:
                g[5] = effect
                calls = [0x17c47c] * int(bool(first)) + [0x17c497]
            else:
                g[0], g[1], g[6] = obj, first, effect
                calls = [0x17eb76]
            row.update(id=len(rows), entry=entry, max_steps=400, name=f'object-scalar-{entry:x}-{n}',
                       ordinary=len(calls) if cached else int(authored),
                       expected=calls, stop_before_entries=[stop],
                       banks=[dict(address=start, before=banks[start].hex()) for start, _ in BANKS])
            rows.append(row)
    # The native caller publishes function_active from a prepared BCB70
    # root, then 18F9B0 independently samples the live function at 18FC9D.
    # Vary the argument payloads and alignment for both routes.
    for entry in (0x18fc9a, 0xbcb70, 0x18d613):
        for original in rows[160:320]:
            row = copy.deepcopy(original)
            g = row['gp']
            g[2], g[1] = g[1], g[6] + 0x14
            g[7] = g[6] + 0x10
            if entry == 0x18d613:
                # The attached source writes its gain inside 18D5A0.
                # Match 18F01D's two live caller words and aligned stack.
                stack = next(b for b in row['banks'] if b['address'] == 0x62000000)
                fields = bytearray.fromhex(stack['before'])
                # The shared observer installs the seed return and two
                # argument words at ESP. Move those three words with it.
                old = g[4] - stack['address']
                g[4] &= ~3
                g[1] = g[4] + 0x24
                top = g[4] - stack['address']
                fields[top:top + 12] = fields[old:old + 12]
                offset = g[4] - stack['address'] + 0xbc
                fields[offset:offset + 8] = (0x18f022).to_bytes(4, 'little') + g[7].to_bytes(4, 'little')
                stack['before'] = fields.hex()
            function = [g[0], g[2], g[1]]
            row.update(id=len(rows), entry=entry, name=f'loop-scale-{entry:x}-{original["id"]}',
                       expected=[entry if entry == 0xbcb70 else entry + 3], function=function)
            if entry == 0xbcb70:
                del row['stop_before_entries']
                row['matrix'], row['source'] = function[:2]
                stack = next(b for b in row['banks'] if b['address'] == 0x62000000)
                fields = bytearray.fromhex(stack['before'])
                offset = g[4] - stack['address'] + 4
                fields[offset:offset + 12] = b''.join(v.to_bytes(4, 'little') for v in function)
                stack['before'] = fields.hex()
                row['gp'] = [0] * 8
                row['gp'][4] = g[4]
            else:
                row['stop_before_entries'] = [entry + 8]
            rows.append(row)
    return rows


def physical(image, rows, directory):
    initial = original.metadata
    code = original._Code(image, '.text')
    for site in SITES:
        raw = image.read(site, 5)
        if raw[0] != 0xe8 or site + 5 + int.from_bytes(raw[1:5], 'little', signed=True) != 0xbcb70:
            raise ValueError(f'Unexpected original BCB70 call at {site:x}')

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
            entries=(0x17c370, 0x17ead0, 0x18f9b0, 0x18d5a0, 0xbcb70, 0x10de40, 0x10fb70), regions=BANKS,
            trace_calls=[dict(entry=site, arguments=3 if site == 0xbcb70 else 0, gp=True, xmm=True)
                         for site in (*SITES, 0xbcb70)],
            trace_extended=True, preserve_x87_prefix=True, capture_boundary_x87=True)
    finally:
        original.metadata = initial
    counts = {hex(site): 0 for site in (*SITES, 0xbcb70)}
    stores = 0
    for row, end in zip(rows, observed['cases'], strict=True):
        root = row['entry'] == 0xbcb70
        if (row['id'] != end['id'] or not end['completed'] or not end['live_x87_unchanged'] or
                (not root and end.get('stopped_at') != row['stop_before_entries'][0])):
            raise ValueError('Incomplete original call ' + row['name'])
        calls = [c['entry'] for c in end['calls']]
        expected = [0xbcb70] if root else [address for site in row['expected'] for address in (site, 0xbcb70)]
        if calls != expected or ('function' in row and end['calls'][-1]['arguments'] != row['function']):
            raise ValueError('Missing genuine child ' + row['name'])
        for site in row['expected']:
            counts[hex(site)] += 1
        stores += len(end['writes'])
        row.update(final_gp=end['boundary_gp'], final_eflags=end['boundary_eflags'],
                   final_xmm=end['boundary_xmm'], final_fp=end['after_fp'], writes=end['writes'])
        for prior, final in zip(row['banks'], end['banks'], strict=True):
            prior['after'] = final['after']
    if not all(counts.values()):
        raise ValueError('Missing caller coverage')
    proof.update(call_sites=counts, ordered_stores=stores, intervals=len(rows)-counts['0xbcb70'],
                 prepared_roots=counts['0xbcb70'])
    return proof


def bindings(scratch, death=None, trail=None, live=None):
    sources = {path: (ROOT / path).read_text() for path in (DEATH, TRAIL, LIVE)}
    aliases = {path: prepared.read_text() if prepared else '' for path, prepared in
               ((DEATH, death), (TRAIL, trail), (LIVE, live))}
    output, owners = [re.search(r'^std::uint32_t sign_extend\(.*?^\}', sources[LIVE], re.M | re.S)[0]], {}
    for unit, name, entry, stop in INTERVALS:
        source = sources[unit]
        found = binding.body(source, name)
        if not binding.admitted(source, name):
            raise ValueError('Unrecognized parent ' + name)
        alias = aliases[unit] or binding.install(source, source, [name])[0]
        if binding.prefix(name, found) not in binding.body(alias, name)[0]:
            raise ValueError('Missing bound parent ' + name)
        dispatch = re.search(r'^static void dispatch\(WorldState &s,.*', source, re.M)[0]
        if '0xbcb70u' in dispatch or 's.required(site,target,tail)' not in dispatch:
            raise ValueError('Parent no longer requires BCB70')
        text = re.search(r'^(?:L\w+: )?if\(s\.services\.instruction\)\{s\.services\.instruction\(0x' +
                         f'{entry:x}' + r'u\);.*?(?=^(?:L\w+: )?if\(s\.services\.instruction\)\{s\.services\.instruction\(0x' +
                         f'{stop:x}' + r'u\);)', found[0], re.M | re.S)[0]
        if text.count('0xbcb70u') != (2 if unit == DEATH else 1):
            raise ValueError('Missing unmodified scalar call ' + name)
        owners[name] = dict(full_alias=bool(aliases[unit]), interval_sha256=hashlib.sha256(text.encode()).hexdigest())
        output.append('namespace original {\nstatic void run_' + f'{entry:x}' + '(WorldState &s) {\n' + text + '}\n}')
    # The linked, unmodified 18FC9D stack interval and the actual native
    # routing branch. Keep the production object_loop_invoke implementation.
    text = binding.body((ROOT / LOOP).read_text(), '18f9b0')[0]
    raw = text[text.index('if(s.services.instruction){s.services.instruction(0x18fc9au);'):
               text.index('if(s.services.instruction){s.services.instruction(0x18fca2u);')]
    if raw.count('0xbcb70u') != 1:
        raise ValueError('Missing original 18FC9D call')
    output.append('namespace original {\nstatic void run_18fc9a(WorldState &s) {\n' + raw + '}\n}')
    source = (ROOT / SOUND).read_text()
    start = source.index('const native_object_scalar_transfer::Function function', source.index('L18fc8b:'))
    end = source.index('    } else {', start)
    branch = source[start:end]
    if 'loop_scale<0x18fc9du>' not in branch or '0x18fca2u,0xbcb70u,args,true' not in branch:
        raise ValueError('Changed 18FC9D native route')
    (scratch / 'loop_scale.inc').write_text(branch)
    audio = (ROOT / LOOP).read_text()
    if not binding.admitted(audio, '18d5a0'):
        raise ValueError('Unrecognized source caller 18D5A0')
    caller = binding.body(audio, '18d5a0')[0]
    update = caller[caller.index('if(s.services.instruction){s.services.instruction(0x18d613u);'):
                    caller.index('if(s.services.instruction){s.services.instruction(0x18d61bu);')]
    if update.count('0xbcb70u') != 1:
        raise ValueError('Missing original 18D616 call')
    output.append('namespace original {\nstatic void run_18d613(WorldState &s) {\n' + update + '}\n}')
    start = source.index('    if(!native_object_scalar_transfer::loop_scale<0x18d616u>')
    update_branch = source[start:source.index('    goto L18d637;', start)]
    if '0x18d61bu,0xbcb70u,args,true' not in update_branch:
        raise ValueError('Changed 18D616 native route')
    (scratch / 'source_scale.inc').write_text(update_branch)
    owners['18d5a0'] = dict(interval_sha256=hashlib.sha256(update.encode()).hexdigest(),
                           native_sha256=hashlib.sha256(update_branch.encode()).hexdigest())
    source = (ROOT / RESOLVER).read_text()
    route = source[source.index('if(!c.services.required_owner)'):source.index('const Views *object_loop_views()')]
    if 'u32(c.m,a.gp[4])-5u,address,false' not in route:
        raise ValueError('Changed external loop resolver')
    (scratch / 'loop_resolver.inc').write_text(route)
    owners['18f9b0'] = dict(interval_sha256=hashlib.sha256(raw.encode()).hexdigest(),
                           native_sha256=hashlib.sha256(branch.encode()).hexdigest())
    for unit in (DEATH, LIVE):
        found = binding.body(sources[unit], '17c370')
        if ('::bridge<true>' in binding.prefix('17c370', found)) != (unit == DEATH):
            raise ValueError('Changed LiveSupport-local BCB70 binding')
        if aliases[unit] and binding.prefix('17c370', found) not in binding.body(aliases[unit], '17c370')[0]:
            raise ValueError('Prepared 17C370 differs from its installed specialization')
    for name in ('10de40', '10fb70'):
        child = binding.body(sources[LIVE], name)[0]
        raw = child[child.index('if(s.services.instruction)'):]
        output.append('static void run_' + name + '(WorldState &s) {\n' + raw)
    child = binding.body(sources[LIVE], 'bcb70')[0]
    raw = child[child.index('if(s.services.instruction)'):]
    output.append('namespace original {\nstatic void run_bcb70(WorldState &s) {\n' + raw + '\n}')
    bound = re.search(r'^static void run_bcb70\(WorldState &s\) \{.*?^throw .*?CFG"\);\n\}',
                      aliases[LIVE], re.M | re.S)[0] if live else child
    if 'native_object_function_scalar_owner_detail::bridge<' not in bound:
        raise ValueError('Missing original BCB70 specialization')
    output.append('namespace bound {\n' + bound + '\n}')
    owners['bcb70'] = dict(full_alias=bool(live), body_sha256=hashlib.sha256(bound.encode()).hexdigest())
    (scratch / 'object_scalar.inc').write_text('\n'.join(output) + '\n')

    # Execute the exact production marker sequence between the prior marker
    # acceptance and the node read. Exercise the local and external variants.
    text = (ROOT / FOLLOW).read_text()
    start = text.index('const auto first=memory.load32(first_marker_load')
    end = text.index('const auto node=memory.load16(node_load', start)
    (scratch / 'effect_markers.inc').write_text(text[start:end])

    # The real namespace registration validates this complete name join.
    table = {}
    for path in (SYMBOLS, NAMES):
        for address, text in re.findall(r',(0x[0-9a-f]+u),"([^"]+)"\}', (ROOT / path).read_text()):
            if table.setdefault(address, text) != text:
                raise ValueError('Ambiguous compiled symbol')
    (scratch / 'symbol_names.inc').write_text(''.join(f'case {address}: return "{text}";\n'
                                                      for address, text in table.items()))
    return owners


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path)
    parser.add_argument('--prepared-death', type=Path)
    parser.add_argument('--prepared-trail', type=Path)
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
        hashes = {path: sha(ROOT / path) for path in SOURCES}
        report = dict(owners=bindings(scratch, args.prepared_death, args.prepared_trail, args.prepared_live),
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
        report.update(compiler_command=command, source_sha256=hashes)
        env = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_') or k == 'HALO2_TEST_SCRATCH'}
        for mode, flag in [('direct', ''), ('ordinary', REFERENCE), ('child_reference', 'HALO2_REFERENCE_OBJECT_FUNCTION_SCALAR')]:
            controls = {flag: '1'} if flag else {}
            result = subprocess.run([binary, fixture, mode], env={**env, STATS: '1', **controls},
                                    capture_output=True, text=True, timeout=100)
            if result.returncode:
                raise RuntimeError(result.stderr[-4000:])
            actual = json.loads(result.stdout)
            report[mode] = actual
            if mode == 'direct':
                match = re.fullmatch(r'Native object scalar: ((?:[a-z_]+=\d+\s*)+)', result.stderr)
                if not match:
                    raise RuntimeError('Missing native scalar counters: ' + result.stderr)
                counters = {k: int(v) for k, v in re.findall(r'([a-z_]+)=(\d+)', match[1])}
                if (counters['calls'] != actual['direct'] or
                        not all(counters[k] for k in ('first', 'second', 'contrails', 'one', 'zero', 'absent',
                                                       'policy', 'inputs', 'writes', 'cached', 'authored')) or
                        not counters['emitters'] or not counters['parameters'] or not counters['sources'] or
                        sum(counters[k] for k in ('first', 'second', 'contrails', 'emitters', 'parameters',
                                                  'sources')) != actual['direct'] or
                        sum(counters[k] for k in ('one', 'zero', 'absent')) != actual['direct'] or
                        counters['stores'] != counters['calls'] * 12 - 4 * counters['emitters'] - counters['absent']):
                    raise RuntimeError('Mismatched native scalar counters: ' + result.stderr)
                report['statistics'] = counters
            elif actual['direct']:
                raise RuntimeError('Reference request admitted a direct transfer')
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
                                            scope='isolated 17C46C–17C49C pair of named BCB70 calls in SourceRuntimeMemory')
        if any(sha(ROOT / path) != pinned for path, pinned in hashes.items()):
            raise RuntimeError('Source changed during scalar validation')
        report['passed'] = True
        if args.report:
            args.report.parent.mkdir(parents=True, exist_ok=True)
            args.report.write_text(json.dumps(report, indent=2) + '\n')
        print(json.dumps({k: report[k] for k in ('direct', 'ordinary', 'child_reference', 'statistics')}))


if __name__ == '__main__':
    main()
