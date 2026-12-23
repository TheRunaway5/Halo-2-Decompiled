#!/usr/bin/env python3
"""Physical TU1.5 audio scalar continuations at 18D616 and 18FC9D."""
import argparse
import copy
import json
import os
from pathlib import Path
import struct
import subprocess

import validate_native_frame_effect_scalar_tu15 as effect
from validate_native_frame_effect_scalar_tu15 import ROOT, baseline
from validate_native_tu15_prt_helpers import PIN, physical_original

AUDIO = 'src/audio/native_tu15_object_sound_transfer_kernel.hpp'
FILES = (*effect.FILES, AUDIO, 'tools/validate_native_frame_audio_scalar_tu15.py',
         'tests/native_tu15_audio_scalar_entry_tests.hpp',
         'src/audio/native_tu15_object_sound_request_kernel.hpp',
         'src/physics/runtime/native_tu15_live_support_fp_scope.hpp',
         'src/physics/runtime/physics_contact_runtime_internal.hpp',
         'src/physics/runtime/physics_world_runtime_internal.hpp',
         'src/physics/runtime/native_tu15_required_owner_policy.hpp',
         'src/physics/runtime/native_tu15_frame_tick.hpp',
         'include/halo2/source_runtime_write_protection.hpp',
         'include/halo2/source_runtime_memory.hpp',
         'tools/observe_native_campaign_ai_vector_math_tu15.cpp')
FLAGS = ('REFERENCE_FRAME_AUDIO_SCALAR_TRANSFER', 'REFERENCE_OBJECT_SCALAR_TRANSFER',
         'REFERENCE_OBJECT_FUNCTION_SCALAR', 'REFERENCE_FRAME_AUDIO_EMITTERS',
         'REFERENCE_FRAME_OBJECT_SOUND', 'REFERENCE_FRAME_OBJECT_AUDIO', 'REFERENCE_NATIVE_FRAME_TICK',
         'REFERENCE_INSTRUCTION_CALLBACKS', 'REFERENCE_LITERAL_INSTRUCTIONS', 'INSTRUCTION_CENSUS',
         'CENSUS_NATIVE_BRIDGES', 'REFERENCE_WRITE_DISPATCH', 'REFERENCE_SOURCE_CALL_WORD_STORES')


def owner_proof():
    # Pin the exact shared World, child body and selected caller sections.
    proof = effect.owner_proof()
    world = (ROOT / effect.WORLD).read_text()
    block = world[world.index('void PhysicsLiveWorldTu15::step_native_object_audio('):
                  world.index('void PhysicsLiveWorldTu15::publish_native_weather(')]
    call = 'request.emplace(impl_->effect_frame_owner(),services,*impl_,fp,abi.gp[4],native_object_scalar_transfer::run_audio_authored);'
    tick = (ROOT / effect.TICK).read_text()
    body = tick[tick.index('void run_audio_authored('):]
    body = body[:body.index('\n}') + 2]
    if ('deliver_audio_authored<live::LiveState>(memory, services, abi, input,' not in body or
            'live::run_10fb70, live::run_10de40, live::run_bc8f0, live::run_bcb70' not in body):
        raise ValueError('Changed audio LiveSupport children')
    proof['audio_tick_sha256'] = effect.digest(body)
    if (block.count(call) != 1 or 'Impl::WorldRequiredOwner::matches(' not in block or
            'native_object_scalar_transfer::Unit::audio_frame, frame_sp, nullptr, authored);' not in (ROOT / AUDIO).read_text()):
        raise ValueError('Missing authenticated audio binding')
    proof['audio_binding_sha256'] = effect.digest(block)
    raw = (ROOT / baseline.LOOP).read_text()
    rejected = []
    for owner, site in (('18d5a0', '18d616'), ('18f9b0', '18fc9d')):
        body = baseline.binding.body(raw, owner)[0]
        anchor = f'dispatch(s,target,0x{site}u,false);'
        changed = raw.replace(body, body.replace(anchor, ''))
        if (body.count(anchor) != 1 or not baseline.binding.admitted(raw, owner) or
                baseline.binding.admitted(changed, owner)):
            raise ValueError('Unverified audio owner ' + owner)
        rejected.append(site)
    proof['rejected_calls'] = rejected
    return proof


def bindings(scratch):
    proof = effect.bindings(scratch)
    live = (ROOT / baseline.LIVE).read_text()
    # Match complete BC8F0 evaluations, including recursion via BCA75.
    # The 13E670 cases specify zero points. Reject any unexpected curve.
    curve = baseline.binding.body(live, '13e670')[0]
    row = baseline.binding.body(live, 'bc8f0')[0]
    if (row.count('run_bcb70(s);') != 1 or 'run_13e670(s);' not in row or 'run_13de70(s);' not in curve):
        raise ValueError('Changed audio row owner')
    data = ('static void run_13de70(WorldState &) {throw std::logic_error("Unexpected nonempty curve");}\n' +
            curve + '\n' + row.replace('run_bcb70(s);', 'bound::run_bcb70(s);') + '\n')
    (scratch / 'audio_scalar_row.inc').write_text(data)
    proof['row_sha256'] = effect.digest(data)
    return proof


def cases(image):
    seeds = effect.cases(image)
    rows = []
    for entry in (0x18d613, 0x18fc9a):
        source = entry == 0x18d613
        for n in range(8):
            for mode in range(19):
                row = copy.deepcopy(seeds[11*n + (mode if mode < 11 else 0)])
                banks = {b['address']: bytearray.fromhex(b['before']) for b in row['banks']}
                gp = row['gp']
                stack = banks[0x62000000]
                data = banks[0x61000000]
                sp = gp[4]
                offset = sp - 0x62000000
                frame = offset + (0xec if source else 0x180)
                key = struct.unpack_from('<I', data, 0x410)[0]
                obj = struct.unpack_from('<I', data, 0x448)[0]
                gp[0], gp[1], gp[2] = obj, sp + (0x24 if source else 0xcc), key
                if source:
                    gp[5] = 0x61000400
                else:
                    gp[6], gp[7] = 0x61000400, gp[1] - 4
                    struct.pack_into('<I', stack, offset + 0x90, 0 if mode == 9 else 0x18d6ff)
                struct.pack_into('<II', stack, frame - 0x30, 0 if mode == 7 else 0x18f022,
                                 0 if mode == 9 else gp[7])
                if mode == 15:
                    row['eflags'] |= 0x400
                if mode == 16:
                    row['live_x87'] = ['0000000000000080ff3f']
                if mode == 17:
                    row['before_fp'][1] |= 1 << 11
                if mode == 18:
                    # The original first clears the output, then reads the
                    # body flags. Alias them to rule out early cache lookup.
                    body = gp[1] - 0xc0
                    struct.pack_into('<I', data, 0x1208, body)
                    struct.pack_into('<II', stack, body-0x62000000, 0, 0)
                    stack[body-0x62000000+0xaa] = 0
                    struct.pack_into('<I', stack, gp[1]-0x62000000, 0x200)
                if mode in (3, 4, 11, 12, 13, 14):
                    count = 2 if mode in (4, 11) else 1
                    struct.pack_into('<II', data, 0x1b64, count, 0x61001c00)
                    for i in range(count):
                        # Select two no-time paths through BC8F0. Row type
                        # and weight may also invoke a second BCB70 query.
                        name = 0x11223344 if mode == 4 and not i else key
                        flags = 0 if mode == 13 else 6 if mode in (12, 14) else 2
                        weight = 0x30005a6 if mode == 14 else 0
                        struct.pack_into('<8I', data, 0x1c00 + 32*i, flags, 0x147abbcc, name,
                                         0, 0, 0, 0x61001d00, weight)
                    data[0x1d00] = 0
                    struct.pack_into('<I', banks[0x46a000], 0xd0, 0x3f800000)
                    struct.pack_into('<I', banks[0x46a000], 0xe8, 0)
                row.update(id=len(rows), entry=entry, direct=mode < 7 or 11 <= mode < 15, mode=mode,
                           name=f'audio-{entry:x}-{mode}-{n}', max_steps=1800, function=[gp[0], gp[2], gp[1]],
                           stop_before_entries=[entry+8],
                           banks=[dict(address=base, before=data.hex()) for base, data in banks.items()])
                rows.append(row)
    return rows


def physical(image, rows, scratch):
    for site in (0x18d616, 0x18fc9d):
        if image.read(site, 5) != b'\xe8' + struct.pack('<i', 0xbcb70-site-5):
            raise ValueError('Wrong original BCB70 call')
    entries = (0x18d5a0, 0x18f9b0, 0xbcb70, 0x10de40, 0x10fb70, 0xbc8f0, 0x13e670)
    observed, proof = physical_original(image, rows, scratch, entries=entries,
        regions=baseline.BANKS, trace_calls=[dict(entry=pc, arguments=3 if pc == 0xbcb70 else 2,
        gp=True, xmm=True) for pc in (0xbcb70, 0xbc8f0, 0x10de40, 0x13e670)],
        trace_extended=True, preserve_x87_prefix=True, capture_boundary_x87=True)
    from collections import Counter
    visits = Counter()
    writes = 0
    for row, end in zip(rows, observed['cases'], strict=True):
        if (not end['completed'] or end['stopped_at'] != row['entry'] + 8 or not end['live_x87_unchanged'] or
                row['id'] != end['id'] or end['calls'][0]['entry'] != 0xbcb70 or
                end['calls'][0]['arguments'] != row['function']):
            raise ValueError('Incomplete original interval ' + row['name'])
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
    args = parser.parse_args()
    if not os.environ.get('HALO2_TEST_SCRATCH') or baseline.sha(args.xbe) != PIN:
        parser.error('Use tools/run_test.py and the original TU1.5 image')
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    evidence = dict(scratch=str(scratch), passed=False, retained_large_artifacts=[], xbe_sha256=PIN,
                    source_sha256={p: baseline.sha(ROOT / p) for p in FILES}, runs=[],
                    sanitize=args.sanitize, scope='Two source-level callers with controlled World dispatch')
    evidence['bound'] = owner_proof()
    evidence['bindings'] = bindings(scratch)
    image = baseline.Xbe(args.xbe)
    rows = cases(image)
    proof = evidence['physical'] = physical(image, rows, scratch)
    fixture, exe = scratch / 'rows.json', scratch / 'children'
    fixture.write_text(json.dumps(rows, separators=(',', ':')))
    evidence['fixture_sha256'] = baseline.sha(fixture)
    command = [args.compiler, '-std=c++20', '-O1' if args.sanitize else '-O3', '-fno-fast-math',
               '-ffp-contract=off', '-frounding-math', '-ffunction-sections', '-fdata-sections',
               '-Wl,--gc-sections', '-pthread', '-Isrc', '-Iinclude', '-I' + str(scratch),
               '-DHALO2_TEST_EFFECT_SCALAR_ENTRY=1', '-DHALO2_TEST_AUDIO_SCALAR_ENTRY=1',
               baseline.TEST, *baseline.UNITS, '-o', str(exe)]
    if args.sanitize:
        command[1:1] = ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
    evidence['build'] = command
    subprocess.run(command, cwd=ROOT, check=True, timeout=480)
    clean = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_')}
    for flag in ('', *FLAGS):
        env = {**clean, 'HALO2_NATIVE_FRAME_TICK_STATS': '1'}
        if flag:
            env['HALO2_' + flag] = '1'
        argv = [str(exe), str(fixture), 'control' if flag else 'audio']
        proc = subprocess.run(argv, env=env, cwd=ROOT, text=True, capture_output=True, timeout=120)
        if proc.returncode:
            raise ValueError(f'{flag or "direct"}: {proc.stderr[-2200:]}')
        record = json.loads(proc.stdout)
        expected = 0 if flag else proof['direct'] + 16
        if (record['physical'] != len(rows) or record['changed'] != 2 or record['interrupted'] != 12 or
                record['ordered'] != proof['ordered_stores'] or record['direct'] != expected or
                ('Native frame audio scalar:' in proc.stderr) == bool(flag) or not record['prefixes']):
            raise ValueError('Missing audio comparison or control ' + flag)
        evidence['runs'].append(dict(control=flag, **record))
    changed = [p for p, old in evidence['source_sha256'].items() if baseline.sha(ROOT / p) != old]
    if changed or evidence['bound'] != owner_proof():
        raise ValueError('Changed inputs ' + str(changed))
    evidence['passed'] = True
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(evidence, indent=2) + '\n')
    print(evidence['runs'][0])


if __name__ == '__main__':
    main()
