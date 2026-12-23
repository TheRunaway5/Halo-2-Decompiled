#!/usr/bin/env python3
"""Compare the original TU1.5 contrail marker with the native scalar continuation."""
from collections import Counter
from pathlib import Path
import argparse
import copy
import json
import os
import statistics
import struct
import subprocess
import validate_native_frame_audio_scalar_tu15 as audio
from validate_native_frame_audio_scalar_tu15 import baseline, effect, ROOT
from validate_native_tu15_prt_helpers import PIN, physical_original

TEST = 'tests/native_tu15_contrail_scalar_entry_tests.hpp'
FILES = (*audio.FILES, TEST, 'tools/validate_native_frame_contrail_scalar_tu15.py',
         effect.WORLD, effect.TICK, 'src/rendering/effects/native_tu15_contrails_update_systems.hpp')
CONTROL = 'REFERENCE_FRAME_CONTRAIL_SCALAR_TRANSFER'
FLAGS = (CONTROL, 'REFERENCE_CONTRAILS_UPDATE', 'VERIFY_CONTRAILS_UPDATE',
         'REFERENCE_OBJECT_SCALAR_TRANSFER', 'REFERENCE_OBJECT_FUNCTION_SCALAR',
         'REFERENCE_NATIVE_FRAME_TICK', 'REFERENCE_INSTRUCTION_CALLBACKS', 'REFERENCE_LITERAL_INSTRUCTIONS',
         'INSTRUCTION_CENSUS', 'CENSUS_NATIVE_BRIDGES', 'REFERENCE_WRITE_DISPATCH',
         'REFERENCE_SOURCE_CALL_WORD_STORES')


def path(key):
    return ROOT / key


def owners():
    proof = effect.owner_proof()
    world = path(effect.WORLD).read_text()
    block = world[world.index('if(entry==0x17ead0u) {'):world.index('} else source_run_campaign_environment_tu15')]
    if ('native_object_scalar_transfer::Unit::contrails,stack,' not in block or
            'native_object_scalar_transfer::run_authored);' not in block):
        raise ValueError('Missing World contrail route')
    source = path(baseline.TRAIL).read_text()
    call = 'dispatch(s,target,0x17eb76u,false);'
    if (source.count(call) != 1 or not baseline.binding.admitted(source, '17ead0') or
            baseline.binding.admitted(source.replace(call, ''), '17ead0')):
        raise ValueError('Unverified 17EAD0 caller')
    proof.update(contrail_scope_sha256=effect.digest(block), rejected_changed_caller=True)
    return proof


def cases(image):
    # Share the actual type, inheritance, cache, recursion and BC8F0 row fixtures.
    # Replace the caller state at LEA EDI,[ESI+14] and the 17EAD0 root words.
    seeds = audio.cases(image)[:152]
    rows = []
    for n in range(8):
        for mode in range(21):
            seed_mode = mode if mode <= 17 else 4 if mode >= 19 else 0
            row = copy.deepcopy(seeds[19*n + seed_mode])
            banks = {b['address']: bytearray.fromhex(b['before']) for b in row['banks']}
            gp, data, stack = row['gp'], banks[0x61000000], banks[0x62000000]
            gp[0], gp[1], gp[6] = *row['function'][:2], 0x61000400
            struct.pack_into('<I', data, 0x408, gp[0])
            struct.pack_into('<I', data, 0x410, gp[1])
            sp = gp[4] - 0x62000000
            struct.pack_into('<II', stack, sp + 32, 0 if mode == 7 else 0x60300000,
                             0 if mode == 9 else 1 if n == 7 else 0x3d088889)
            if mode == 18:
                # Aliasing the override with the scale forces a fresh read after BCB8E.
                gp[6] = 0x61001800
                struct.pack_into('<I', data, 0x1208, gp[6] + 0x14 - 0xc0)
                struct.pack_into('<II', data, 0x1754, 0, 0)
                data[0x17fe] = 0
                struct.pack_into('<II', data, 0x1810, gp[1], 0x200)
            if mode in (19, 20):
                count = mode - 14
                struct.pack_into('<I', data, 0x1b64, count)
                for i in range(count):
                    key = gp[1] if i == 2 else 0x11223344 + i
                    struct.pack_into('<8I', data, 0x1c00 + 32*i, 2, 0x147abbcc, key, 0, 0, 0, 0x61001d00, 0)
            row.update(id=len(rows), name=f'contrail-{mode}-{n}', entry=0x17eb70, mode=mode,
                       direct=mode < 7 or 11 <= mode < 15 or mode >= 19, max_steps=2200,
                       function=[gp[0], gp[1], gp[6]+20], stop_before_entries=[0x17eb7b],
                       banks=[dict(address=base, before=values.hex()) for base, values in banks.items()])
            rows.append(row)
    return rows


def physical(image, rows, scratch):
    if image.read(0x17eb76, 5) != b'\xe8' + struct.pack('<i', 0xbcb70 - 0x17eb7b):
        raise ValueError('Changed 17EB76 target')
    observed, proof = physical_original(image, rows, scratch,
        entries=(0x17ead0, 0xbcb70, 0x10de40, 0x10fb70, 0xbc8f0, 0x13e670), regions=baseline.BANKS,
        trace_calls=[dict(entry=pc, arguments=3 if pc == 0xbcb70 else 2, gp=True, xmm=True)
                     for pc in (0xbcb70, 0xbc8f0, 0x10de40, 0x13e670)],
        trace_extended=True, preserve_x87_prefix=True, capture_boundary_x87=True)
    visits, writes = Counter(), 0
    for row, end in zip(rows, observed['cases'], strict=True):
        if (not end['completed'] or end.get('stopped_at') != 0x17eb7b or not end['live_x87_unchanged'] or
                end['id'] != row['id'] or end['calls'][0]['entry'] != 0xbcb70 or
                end['calls'][0]['arguments'] != row['function']):
            raise ValueError('Original contrail mismatch ' + row['name'])
        visits.update(hex(c['entry']) for c in end['calls'])
        writes += len(end['writes'])
        row.update(final_gp=end['boundary_gp'], final_eflags=end['boundary_eflags'], final_xmm=end['boundary_xmm'],
                   final_fp=end['after_fp'], writes=end['writes'])
        for bank, after in zip(row['banks'], end['banks'], strict=True):
            bank['after'] = after['after']
    proof.update(complete=len(rows), ordered_stores=writes, calls=dict(visits),
                 direct=sum(row['direct'] for row in rows))
    return proof


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--compiler', default='clang++')
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--pairs', type=int, default=0)
    args = parser.parse_args()
    if not os.environ.get('HALO2_TEST_SCRATCH') or baseline.sha(args.xbe) != PIN:
        parser.error('Use tools/run_test.py and the English TU1.5 image')
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    source = {key: baseline.sha(path(key)) for key in FILES}
    evidence = dict(scratch=str(scratch), passed=False, xbe_sha256=PIN, retained_large_artifacts=[],
                    source_sha256=source, controls=[], sanitize=args.sanitize, pairs=[],
                    scope='One contrail marker and descendants under controlled World dispatch')
    try:
        evidence['bound'] = owners()
        evidence['bindings'] = audio.bindings(scratch)
        image = baseline.Xbe(args.xbe)
        rows = cases(image)
        proof = evidence['physical'] = physical(image, rows, scratch)
        fixture, exe = scratch / 'rows.json', scratch / 'contrail'
        fixture.write_text(json.dumps(rows, separators=(',', ':')))
        evidence['fixture_sha256'] = baseline.sha(fixture)
        cmd = [args.compiler, '-std=c++20', '-O1' if args.sanitize else '-O3', '-fno-fast-math',
               '-ffp-contract=off', '-frounding-math', '-ffunction-sections', '-fdata-sections',
               '-Wl,--gc-sections', '-pthread', '-Isrc', '-Iinclude',
               '-I' + str(scratch), '-DHALO2_TEST_EFFECT_SCALAR_ENTRY=1', '-DHALO2_TEST_CONTRAIL_SCALAR_ENTRY=1',
               str(path(baseline.TEST)), *baseline.UNITS, '-o', str(exe)]
        if args.sanitize:
            cmd[1:1] = ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
        evidence['build'] = cmd
        subprocess.run(cmd, cwd=ROOT, check=True, timeout=480)
        env = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_')}

        def run(mode, flag):
            opts = dict(env)
            if mode != 'contrail_cpu':
                opts['HALO2_NATIVE_FRAME_TICK_STATS'] = '1'
            if flag:
                opts['HALO2_' + flag] = '1'
            rc = subprocess.run([str(exe), str(fixture), mode], cwd=ROOT, env=opts,
                                text=True, capture_output=True, timeout=120)
            if rc.returncode:
                raise ValueError(f'{mode} {flag}: {rc.stderr[-1800:]}')
            return json.loads(rc.stdout)

        for flag in ('', *FLAGS):
            record = run('fallback' if flag else 'contrail', flag)
            if (record['physical'] != len(rows) or record['ordered'] != proof['ordered_stores'] or
                    record['changes'] != 2 or record['stopped'] != 12 or record['guarded_pages'] != 7 or
                    record['prefixes'] != len(rows[4]['writes']) or
                    record['direct'] != (0 if flag else proof['direct'] + 17)):
                raise ValueError('Uncovered contrail boundary ' + flag + ' ' + str(record))
            evidence['controls'].append(dict(control=flag, **record))
        for i in range(args.pairs):
            pair = {}
            for flag in (('', CONTROL) if i % 2 else (CONTROL, '')):
                pair['previous' if flag else 'candidate'] = run('contrail_cpu', flag)
            evidence['pairs'].append(pair)
        if args.pairs:
            evidence['median_paired_ns_saved'] = [
                statistics.median(p['previous'][i]['ns'] - p['candidate'][i]['ns'] for p in evidence['pairs'])
                for i in range(4)]
        if source != {key: baseline.sha(path(key)) for key in FILES} or owners() != evidence['bound']:
            raise ValueError('Changed contrail source cohort')
        evidence['passed'] = True
    finally:
        args.report.write_text(json.dumps(evidence, sort_keys=True, indent=2) + '\n')
    print(f'{len(rows)} complete contrail intervals, {len(evidence["controls"])} modes, {args.report}')


if __name__ == '__main__':
    main()
