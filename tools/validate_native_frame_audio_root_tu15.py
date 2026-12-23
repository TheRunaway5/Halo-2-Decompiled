#!/usr/bin/env python3
"""Test TU1.5 18EFDA..18EFF7 and its two object queries against physical i386."""
import argparse
import json
import os
from pathlib import Path
import random
import re
import struct
import subprocess
import tempfile

import native_frame_misc_replacements as misc
from validate_native_node_rebuild_transfer_tu15 import PIN, Xbe, physical_original, sha
from validate_native_collection_polygon_tu15 import ROOT, STORAGE

RUNTIME = ROOT / 'src/physics/runtime'
WORLD = ROOT / 'src/physics/physics_live_world_tu15.cpp'
LIVE = ROOT / 'src/physics/physics_live_support_tu15_generated.cpp'
SANDBOX = ROOT / 'src/gameplay/objects/source_sandbox_special_tu15_generated.cpp'
AUDIO = ROOT / 'src/audio/source_object_loop_audio_tu15_generated.cpp'
CALLER = ROOT / 'src/audio/native_tu15_sound_kernels_object_loop_frame.cpp'
RESOLVER = ROOT / 'src/audio/native_tu15_sound_kernels_object_loop.cpp'
TEST = ROOT / 'tests/native_tu15_frame_audio_root_tests.cpp'
DATA, STACK = 0x61000000, 0x62000000
REGIONS = ((0x4ec000, 4096), (DATA, 8192), (DATA+0xc0000, 4096), (STACK, 4096))


def bindings(work):
    world = WORLD.read_text()
    previous = 'request.emplace(impl_->effect_frame_owner(),services,*impl_,fp,abi.gp[4],native_object_scalar_transfer::run_audio_authored);'
    current = 'audio_root.emplace(impl_->effect_frame_owner(),services,*impl_,abi.gp[4]);'
    for hook in ('#include "audio/native_tu15_frame_audio_root_scope.hpp"',
                 'std::optional<native_frame_audio_root::Scope<Impl>> audio_root;',
                 previous, current,
                 'source_run_physics_live_support_tu15(m,c.target,a,fp,services(),o);',
                 'source_run_sandbox_special_tu15(m,c.target,a,fp,services(),o);'):
        if hook not in world:
            raise ValueError(f'Missing World binding {hook}')
    if world.index(previous) > world.index(current):
        raise ValueError('Missing emitter scope for 18EFDF')
    if CALLER.read_text().count('if(!x.attached_location())goto L18eedb;') != 1:
        raise ValueError('Missing caller')
    if RESOLVER.read_text().count('c.services.required_owner(c.m,{u32(c.m,a.gp[4])-5u,address,false},a,c.o);') != 1:
        raise ValueError('Changed object loop route')
    rejected, bodies = [], []
    for path, name, anchor in ((AUDIO, '18ee50', 'dispatch(s,target,0x18efdfu,false);'),
                               (AUDIO, '18ee50', 'dispatch(s,target,0x18eff2u,false);'),
                               (LIVE, 'bbd50', 's.push(0xbbd56u'),
                               (SANDBOX, 'bc330', 's.push(0xbc336u')):
        source = path.read_text()
        body = misc.body(source, name, complete_cfg=True)
        if not body or not misc.admitted(source, name):
            raise ValueError(f'Missing pinned body {name}')
        if body[0].count(anchor) != 1 or misc.admitted(source.replace(body[0], body[0].replace(anchor, '')),name):
            raise ValueError(f'Changed boundary accepted {name}')
        rejected.append(anchor)
        if path == AUDIO:
            continue
        owner = 'physics_live_support' if path == LIVE else 'sandbox_special'
        owns = re.search(rf'^bool source_{owner}_tu15_owns_entry\(.*$', source, re.M)[0]
        if owns.count(f'case 0x{name}u:') != 1:
            raise ValueError(f'Missing query owner {name}')
        raw = body[0]
        if 'selected(' in raw:
            selector = re.search(r'^std::uint32_t selected\(.*$', source, re.M)[0]
            for value in set(re.findall(r'selected\((0x[0-9a-f]+u),s.image\)', raw)):
                if selector.count(f'case {value}:return {value};') != 1:
                    raise ValueError(f'Changed operand mapping {value}')
                raw = raw.replace(f'selected({value},s.image)', value)
        bodies.append(raw)
    (work / 'root_reference.inc').write_text('\n'.join(bodies))
    return rejected


def physical(image, work):
    rng = random.Random(0x18efdf)
    for site, target in ((0x18efdf, 0xbbd50), (0x18eff2, 0xbc330)):
        if image.read(site, 5) != b'\xe8' + struct.pack('<i', target - site - 5):
            raise ValueError(f'Wrong original child at {site:x}')
    rows = []
    for i in range(80):
        memory = {base: bytearray(rng.randbytes(size)) for base, size in REGIONS}

        def put(at, value):
            base = next(p for p,data in memory.items() if p <= at and at+4 <= p+len(data))
            struct.pack_into('<I', memory[base], at-base, value & 0xffffffff)

        gp = [rng.getrandbits(32) for _ in range(8)]
        alias, shifted, none, deep = 48 <= i < 64, 64 <= i < 72, 72 <= i < 76, i >= 76
        sp = gp[4] = STACK + 0x800 + ((i % 3) + 1 if shifted else 0)
        loop = gp[6] = DATA + 0x40
        pool, headers, body_base = DATA + 0x100, DATA + 0x200, DATA + 0x700
        depth = 1 if alias or none else (65 + (i % 4) if deep else 1 + i % 4)
        if alias and i % 4 == 0:
            headers = sp
        active = True if alias else i % 3 != 2
        put(0x4ecbd0, pool)
        put(pool + 0x44, headers)
        handles = [(rng.randrange(1,65535) << 16) + n+1 for n in range(depth)]
        if none:
            handles[0] = 0xffffffff
        put(loop + 0x10, handles[0])
        for n, handle in enumerate(handles):
            address = headers + 12 * (handle & 0xffff)
            body = body_base + 0x40*n
            if alias:
                # Header alias, a parent changed by the output, or one
                # location word revised by the EDI or ESI save at BC330.
                body = (body, sp-4, sp-12-0x28, sp-8-0x28)[i % 4]
            flags = (rng.getrandbits(8) & ~0x40) | (0x40 if active and n+1 == depth else 0)
            # BBD50 and BC330 deliberately do not check the salt.
            put(address, (flags << 16) | rng.getrandbits(16))
            put(address + 8, body)
            put(body + 0x14, handles[n+1] if n+1 < depth else 0xffffffff)
            put(body + 0x28, rng.getrandbits(32))
            put(body + 0x2c, rng.getrandbits(32))
        # Keep the frame locals at ESP even with the observer's default
        # whole-function return and argument initialization.
        top, middle, bottom = struct.unpack_from('<III', memory[STACK], sp-STACK)
        rows.append(dict(id=i, name=f'audio-{i}', entry=0x18efda, gp=gp, active=active,
            alias=alias, none=none, depth=depth, direct=i < 48, eflags=0x202 | (rng.getrandbits(12) & 0x8d5),
            xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in gp],
            before_fp=[(0x7f,0x27f,0x37f)[i % 3] | ((i & 3) << 10),
                       ((i & 7) << 11) | (i & 63) | 0x4100,
                       0x1f80 | ((i & 3) << 13) | (i & 63) | (0x8040 if i & 4 else 0)],
            live_x87=[], return_pc=top, matrix=middle, source=bottom, max_steps=1500,
            strict_writes=True, stop_before_entries=[0x18eedb,0x18eff7],
            banks=[dict(address=p, before=data.hex()) for p,data in memory.items()]))
    results, proof = physical_original(image, rows, work, entries=(0x18ee50, 0xbbd50, 0xbc330),
                                       regions=REGIONS, capture_boundary_x87=True, preserve_x87_prefix=True)
    total = locations = root_reads = repeated = returns = 0
    for row, end in zip(rows, results['cases'], strict=True):
        stores, reads = end['writes'], end['reads']
        active, none = row['active'], row['none']
        pcs = [0x18efdf,0xbbd56]
        if active:
            pcs += [0x18eff2,0xbc336] + ([] if none else [0xbc33f]) + [0xbc36e,0xbc373]
        first = sum(r['instruction'] == 0xbbd70 for r in reads)
        second = sum(r['instruction'] == 0xbc352 for r in reads)
        if (not end['completed'] or end['id'] != row['id'] or end['stopped_at'] != (0x18eff7 if active else 0x18eedb)
                or end['boundary_x87'] or end['boundary_gp'][4] != row['gp'][4]
                or [w['instruction'] for w in stores] != pcs
                or first != (0 if none else row['depth']) or second != (first if active else 0)
                or reads[-1]['instruction'] != (0xbc377 if active else 0xbbd91)):
            raise ValueError(f'Incomplete original {row["name"]}')
        returns += sum(r['instruction'] in (0xbbd91,0xbc377) for r in reads)
        root_reads += first
        repeated += second
        locations += active
        row.update(final_gp=end['boundary_gp'], final_xmm=end['boundary_xmm'], final_fp=end['after_fp'],
                   final_eflags=end['boundary_eflags'], exit=reads[-1]['instruction'],
                   stores=[[w[key] for key in ('instruction', 'address', 'before', 'written')] for w in stores])
        total += len(stores)
    proof.update(ordered_stores=total, checked_returns=returns, locations=locations,
                 root_parent_reads=root_reads, repeated_parent_reads=repeated,
                 direct=sum(r['direct'] for r in rows),
                 direct_locations=sum(r['active'] and r['direct'] for r in rows),
                 direct_chained=sum(r['depth'] > 1 and r['direct'] for r in rows))
    return rows, proof


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', required=True, type=Path)
    parser.add_argument('--xbe', required=True, type=Path)
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--sanitizers', action='store_true')
    args = parser.parse_args()
    if sha(args.xbe) != PIN:
        raise ValueError('Expected original English TU1.5')
    inputs = [Path(__file__), TEST, TEST.with_name('native_tu15_motion_transfer_common.hpp'),
              WORLD, LIVE, SANDBOX, AUDIO, CALLER, RESOLVER, Path(misc.__file__), *STORAGE]
    inputs.extend(ROOT / p for p in (
        'src/audio/native_tu15_frame_audio_root.hpp',
        'src/audio/native_tu15_frame_audio_root_scope.hpp',
        'src/audio/native_tu15_sound_object_loop.hpp',
        'src/audio/native_tu15_sound_kernel.hpp',
        'src/audio/native_tu15_object_sound_transfer.hpp',
        'src/audio/native_tu15_object_sound_transfer_kernel.hpp',
        'src/audio/native_tu15_object_sound_request.hpp',
        'src/audio/native_tu15_object_sound_request_kernel.hpp',
        'src/audio/native_tu15_object_sound_leaves.hpp',
        'src/rendering/native_observed_object_root_location.hpp',
        'include/halo2/detail/native_object_root_location.hpp',
        'tools/observe_native_campaign_ai_vector_math_tu15.cpp',
        'src/runtime/source_runtime_write_protection.inc',
        'include/halo2/detail/physics_scalar_memory.hpp',
        'include/halo2/source_runtime_memory.hpp',
        'include/halo2/source_runtime_write_protection.hpp',
        'include/halo2/physics_contact_runtime.hpp',
        'include/halo2/physics_contact_record.hpp',
        'tools/validate_native_tu15_prt_helpers.py',
        'tools/validate_native_node_rebuild_transfer_tu15.py',
        'tools/validate_native_collection_polygon_tu15.py',
    ))
    inputs.extend(RUNTIME / ('native_tu15_' + name + '.hpp') for name in (
        'frame_inputs','frame_tick','root_flag','object_root_systems',
        'matrix_leaves','object_tick','object_tick_systems',
        'required_owner_policy'))
    inputs.extend(RUNTIME / name for name in ('physics_step_internal.hpp','physics_contact_runtime_internal.hpp',
                                              'physics_world_runtime_internal.hpp','native_crt_stack_store.hpp'))
    def hashes():
        return {str(p.relative_to(ROOT)):sha(p) for p in inputs}
    report = dict(source_sha256=hashes(), xbe_sha256=PIN, sanitizers=args.sanitizers,
                  scope='Native 18EFDA object-loop caller, live root query and location calls under a controlled World.',
                  retained_large_artifacts=[], modes={})
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as directory:
        work = Path(directory)
        report['scratch'] = directory
        report['rejected_mutations'] = bindings(work)
        rows, report['physical'] = physical(Xbe(args.xbe), work)
        fixture, binary = work / 'cases.json', work / 'audio-root'
        fixture.write_text(json.dumps(rows))
        command = [args.compiler, '-std=c++20', '-DHALO2_NATIVE_FRAME_TICK=1', '-DNDEBUG',
                   '-O1' if args.sanitizers else '-O3', '-fno-fast-math', '-frounding-math', '-ffp-contract=off',
                   '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-pthread', '-Wno-ignored-attributes',
                   '-I' + str(ROOT / 'include'), '-I' + str(ROOT / 'src'), '-I' + directory, str(TEST),
                   *map(str, STORAGE), '-o', str(binary)]
        if args.sanitizers:
            command.extend(('-fsanitize=address,undefined','-fno-sanitize-recover=all',
                            '-fno-omit-frame-pointer','-fno-pie','-no-pie'))
        report['command'] = command
        subprocess.run(command, check=True, timeout=480)
        clean = {k:v for k,v in os.environ.items() if not k.startswith('HALO2_')}
        for switch in ('', 'REFERENCE_FRAME_AUDIO_ROOT', 'REFERENCE_NATIVE_FRAME_TICK',
                       'REFERENCE_WORLD_DATUM_LOOKUP', 'REFERENCE_FRAME_AUDIO_EMITTERS',
                       'REFERENCE_FRAME_OBJECT_AUDIO', 'REFERENCE_FRAME_OBJECT_SOUND',
                       'REFERENCE_FRAME_OBJECT_LEAVES', 'REFERENCE_OBJECT_ROOT', 'VERIFY_OBJECT_ROOT',
                       'NATIVE_OBJECT_LOOP_PARTS', 'LIVE_DISPATCH_STATS',
                       'REFERENCE_MODEL_PRT_HELPERS', 'REFERENCE_PLAYER_RELATION', 'VERIFY_PLAYER_RELATION',
                       'REFERENCE_SOURCE_CALL_WORD_STORES', 'REFERENCE_SMALL_MEMORY_TRANSFERS',
                       'REFERENCE_WRITE_DISPATCH',
                       'REFERENCE_FRAME_WORDS', 'REFERENCE_SCALAR_VECTOR_READS',
                       'REFERENCE_INSTRUCTION_CALLBACKS', 'REFERENCE_LITERAL_INSTRUCTIONS',
                       'INSTRUCTION_CENSUS', 'CENSUS_NATIVE_BRIDGES'):
            env = {**clean, 'HALO2_NATIVE_FRAME_TICK_STATS':'1'}
            if switch:
                env['HALO2_' + switch] = '1'
            run = subprocess.run([binary, fixture, 'off' if switch else 'direct'], env=env, timeout=120,
                                 capture_output=True, text=True)
            if run.returncode:
                raise ValueError(f'{switch or "direct"}: {run.stderr[-2500:]}')
            result = json.loads(run.stdout)
            if bool(result['calls']) == bool(switch) or ('Native frame audio root:' in run.stderr) == bool(switch):
                raise ValueError(f'Unexpected audio root records for {switch or "direct"}')
            if not switch:
                for key, expected in (('direct','direct'), ('chained','direct_chained'), ('locations','direct_locations')):
                    if result[key] != report['physical'][expected]:
                        raise ValueError(f'Wrong selected root count {key}')
                if result['observed'] != report['physical']['ordered_stores']:
                    raise ValueError('Wrong observed store count')
            report['modes'][switch or 'direct'] = result
        changed = [p for p,h in hashes().items() if h != report['source_sha256'][p]]
        if changed:
            raise ValueError(f'audio root inputs changed during comparison {changed}')
        print(report['modes']['direct'])
    report['passed'] = True
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
