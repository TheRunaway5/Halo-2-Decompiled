#!/usr/bin/env python3
"""Compare the TU1.5 emitter's Euler and rotation-product calls with unchanged i386."""
import argparse
import json
import os
from pathlib import Path
import random
import re
import struct
import subprocess
import tempfile

import native_emitter_orientation_replacements as orientation
import native_frame_misc_replacements as misc
import specialize_native_operands as specialization
from validate_native_node_rebuild_transfer_tu15 import PIN, Xbe, physical_original, sha
from validate_native_collection_polygon_tu15 import ROOT, STORAGE

RUNTIME = ROOT / 'src/physics/runtime'
WORLD = ROOT / 'src/physics/physics_live_world_tu15.cpp'
DEATH = ROOT / 'src/gameplay/units/death_cycle_runtime_tu15_generated.cpp'
COMBAT = ROOT / 'src/gameplay/units/source_combat_action_tu15_generated.cpp'
SCENE = ROOT / 'src/rendering/renderer/source_scene_device_constructor_tu15_generated.cpp'
TEST = ROOT / 'tests/native_tu15_frame_emitter_basis_tests.cpp'
DATA, STACK = 0x61000000, 0x62000000
REGIONS = ((DATA, 4096), (STACK, 4096))


def bindings(work):
    world = WORLD.read_text()
    for hook in ('#include "physics/runtime/native_tu15_frame_emitter_basis_scope.hpp"',
                 'std::optional<native_frame_emitter_basis::Scope<Impl>> emitter_basis;',
                 'emitter_basis.emplace(frame,active,*this,fp);',
                 'source_run_combat_action_tu15(m,c.target,a,fp,services(),o);',
                 'source_run_scene_device_constructor_tu15(m,c.target,a,fp,services(),o);'):
        if hook not in world:
            raise ValueError(f'Missing World binding {hook}')
    death = DEATH.read_text()
    emitter = orientation.transform_helper()
    leaves = emitter.world_helper()
    if not emitter.admitted(death, leaves):
        raise ValueError('Missing pinned emitter')
    prepared, _ = specialization.specialize(death)
    if prepared.count(orientation.PREFIX) != 1:
        raise ValueError('Missing orientation transfer')
    rejected = []
    for target, site in orientation.DISPATCH:
        anchor = f'dispatch(s,target,0x{site}u,false);'
        if death.count(anchor) != 1 or emitter.admitted(death.replace(anchor, ''), leaves):
            raise ValueError(f'Incorrect caller accepted {site}')
        rejected.append(site)
    bodies = []
    for path, owner, name, ret in ((COMBAT, 'combat_action', '1458a0', '1459a0'),
                                    (SCENE, 'scene_device_constructor', '1459b0', '145b64')):
        source = path.read_text()
        owns = re.search(rf'^bool source_{owner}_tu15_owns_entry\(.*$', source, re.M)[0]
        if owns.count(f'case 0x{name}u:') != 1 or not misc.admitted(source, name):
            raise ValueError(f'Missing pinned owner {name}')
        body = misc.body(source, name)
        if not body[0].count(f'0x{ret}u') or misc.admitted(source.replace(body[0], body[0].replace(ret, '0')), name):
            raise ValueError(f'Changed return accepted {name}')
        rejected.append(name)
        if path == COMBAT:
            for helper in ('native_fsin', 'native_fcos', 'native_single_spill'):
                match = re.search(r'^(?:long double|std::uint32_t) ' + helper + r'\(.*?^\}', source, re.M | re.S)
                bodies.append(match[0])
        prepared, _ = specialization.prepare_operands(source, install_native_owners=False)
        bodies.append(misc.body(prepared, name)[0])
        selector = re.search(r'^std::uint32_t selected\(.*$', source, re.M)[0]
        reference = misc.reference(name, body)
        for value in set(re.findall(r'selected\((0x[0-9a-f]+u),s.image\)', reference)):
            if selector.count(f'case {value}:return {value};') != 1:
                raise ValueError(f'Changed operand mapping {value}')
            reference = reference.replace(f'selected({value},s.image)', value)
        bodies.append(reference.replace(misc.reference_name(name), 'replay_' + name))
    (work / 'basis_reference.inc').write_text('\n'.join(bodies))
    return rejected


def physical(image, work):
    rng = random.Random(0x250923)
    for site, target in ((0x250923, 0x1458a0), (0x250937, 0x1459b0)):
        if image.read(site, 5) != b'\xe8' + struct.pack('<i', target - site - 5):
            raise ValueError(f'Wrong original child at {site:x}')
    rows = []
    special = (0, 0x80000000, 1, 0x807fffff, 0x3fc90fdb, 0xc0490fdb, 0x5f000000, 0x7f7fffff,
               0x7fc05127, 0xff8000b7, 0x7f800000, 0xff800000)
    for i in range(96):
        memory = {base: bytearray(rng.randbytes(size)) for base, size in REGIONS}

        def put(at, value):
            base = next(p for p,data in memory.items() if p <= at and at+4 <= p+len(data))
            struct.pack_into('<I', memory[base], at-base, value)

        def angle():
            return struct.unpack('<I', struct.pack('<f', rng.uniform(-6.4, 6.4)))[0]

        gp = [rng.getrandbits(32) for _ in range(8)]
        frame = gp[5] = STACK + 0x800 + (i // 4) % 4
        alias, shifted, prefix = 64 <= i < 72, 72 <= i < 80, i >= 80
        sp = gp[4] = frame - 0x54 + (4 if shifted else 0)
        correction, placement = frame - 0x3c, DATA + 0x100
        output = DATA + 0x410 + (i % 4)
        if alias:
            output = (correction, correction+4, correction-4, sp-40)[i%4]
        put(frame - 0x18, placement)
        put(frame - 0x4c, output - 0x10)
        roll, pitch = angle(), angle()
        if 4 <= i < 16:
            roll, pitch = special[i-4], special[(i+3) % len(special)]
        if i < 4:
            roll, pitch = (angle(), angle()) if i else (0, 0)
        put(placement, roll)
        put(placement + 4, pitch)
        if not alias:
            for j in range(9):
                word = (special[(i+j) % len(special)] if 16 <= i < 28 else
                        rng.getrandbits(32) if 28 <= i < 48 else angle())
                put(output + j*4, word)
        if prefix:
            gp[0], gp[1], gp[2], gp[4] = correction, placement, roll, sp-12
            put(sp-4, 0 if i != 95 else 0x3f800000)
            put(sp-8, pitch if i not in (92,93) else pitch ^ 0x80000000)
            put(sp-12, roll if i != 94 else roll ^ 0x80000000)
        # The i386 driver initializes three words at ESP for whole-function
        # tests. This span begins inside 250780. Preserve those local words.
        top, middle, bottom = struct.unpack_from('<III', memory[STACK], gp[4] - STACK)
        rows.append(dict(id=i, name=f'basis-{i}', entry=0x250923 if prefix else 0x250911, pitch=pitch,
            euler=not shifted and i < 92, product=not (prefix or alias or shifted),
            alias=alias, prefix=prefix, gp=gp, eflags=0x202 | (rng.getrandbits(12) & 0x8d5),
            xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in gp],
            before_fp=[(0x7f,0x27f,0x37f)[i % 3] | ((i & 3) << 10),
                       ((i & 7) << 11) | (i & 63) | 0x4100,
                       0x1f80 | ((i & 3) << 13) | (i & 63) | (0x8040 if i & 4 else 0)],
            live_x87=[], return_pc=top, matrix=middle, source=bottom, max_steps=250, strict_writes=True,
            stop_before_entries=[0x250928 if prefix else 0x25093c],
            banks=[dict(address=p, before=data.hex()) for p,data in memory.items()]))
    results, proof = physical_original(image, rows, work, entries=(0x250780, 0x1458a0, 0x1459b0),
                                       regions=REGIONS, capture_boundary_x87=True, preserve_x87_prefix=True)
    total = arguments = rewritten = right = ret = copies = 0
    for row, end in zip(rows, results['cases'], strict=True):
        stores, reads = end['writes'], end['reads']
        sp = row['gp'][4] + (12 if row['prefix'] else 0)
        calls = [w['instruction'] for w in stores if w['instruction'] in (0x250923,0x250937)]
        if (not end['completed'] or end['id'] != row['id'] or end['stopped_at'] != row['stop_before_entries'][0]
                or end['boundary_x87'] or end['boundary_gp'][4] != sp
                or calls != ([0x250923] if row['prefix'] else [0x250923,0x250937])
                or reads[-1]['instruction'] != (0x1459a0 if row['prefix'] else 0x145b64)):
            raise ValueError(f'Incomplete original {row["name"]}')
        if row['euler']:
            arg = [r for r in reads if 0x1458a0 <= r['instruction'] < 0x1459a0 and sp-12 <= r['address'] < sp]
            if len(arg) != 13 or [r['address'] for r in arg[:6]] != [sp-4,sp-4,sp-8,sp-8,sp-12,sp-12]:
                raise ValueError('Changed argument reads')
            arguments += 6
            rewritten += len(arg)-6
        if row['product']:
            correction = row['gp'][5] - 0x3c
            lanes = [r for r in reads if 0x1459e2 <= r['instruction'] < 0x145b5e
                     and correction <= r['address'] < correction+36]
            if len(lanes) != 27 or sum(w['instruction'] == 0x1459c7 for w in stores) != 9:
                raise ValueError('Changed matrix lanes or REP MOVSD')
            right += len(lanes)
            copies += 9
        ret += sum(r['instruction'] in (0x1459a0,0x145b64) for r in reads)
        row.update(final_gp=end['boundary_gp'], final_xmm=end['boundary_xmm'], final_fp=end['after_fp'],
                   final_eflags=end['boundary_eflags'], exit=reads[-1]['instruction'],
                   stores=[[w[key] for key in ('instruction', 'address', 'before', 'written')] for w in stores])
        total += len(stores)
    proof.update(ordered_stores=total, checked_returns=ret, argument_reads=arguments, rewritten_slots=rewritten,
                 right_factor_lanes=right, copied_words=copies,
                 euler=sum(r['euler'] for r in rows), product=sum(r['product'] for r in rows))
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
              DEATH, COMBAT, SCENE, WORLD, Path(misc.__file__), Path(orientation.__file__),
              Path(specialization.__file__), *STORAGE]
    inputs.extend(ROOT / p for p in (
        'src/rendering/effects/native_tu15_emitter_orientation.hpp',
        'src/rendering/effects/native_tu15_particle_birth_observer.hpp',
        'src/rendering/effects/native_tu15_effect_particle_frame_euler_angles_to_rotation_matrix.hpp',
        'src/rendering/effects/native_tu15_effect_particle_frame_euler_angles_to_rotation_matrix_systems.hpp',
        'src/rendering/renderer/native_tu15_rotation_product.hpp',
        'src/rendering/renderer/native_tu15_rotation_product_systems.hpp',
        'src/gameplay/native_tu15_x87_helpers.hpp',
        'src/gameplay/native_tu15_small_queries_common.hpp',
        'tools/native_emitter_transform_replacements.py',
        'tools/native_world_leaves_replacements.py',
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
        'frame_emitter_basis','frame_emitter_basis_scope','frame_inputs','motion_transfer_policy','frame_tick',
        'world_leaves','aim_clusters_systems',
        'matrix_leaves','object_tick','object_tick_systems',
        'required_owner_policy'))
    inputs.extend(RUNTIME / name for name in ('physics_step_internal.hpp','physics_contact_runtime_internal.hpp',
                                              'physics_world_runtime_internal.hpp','native_crt_stack_store.hpp'))
    def hashes():
        return {str(p.relative_to(ROOT)):sha(p) for p in inputs}
    report = dict(source_sha256=hashes(), xbe_sha256=PIN, sanitizers=args.sanitizers,
                  scope='Emitter orientation calls to CombatAction and SceneDeviceConstructor in a controlled World.',
                  retained_large_artifacts=[], modes={})
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as directory:
        work = Path(directory)
        report['scratch'] = directory
        report['rejected_mutations'] = bindings(work)
        rows, report['physical'] = physical(Xbe(args.xbe), work)
        fixture, binary = work / 'cases.json', work / 'emitter-basis'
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
        for switch in ('', 'REFERENCE_FRAME_EMITTER_BASIS', 'REFERENCE_NATIVE_FRAME_TICK',
                       'REFERENCE_PARTICLE_EMITTER_ORIENTATION', 'REFERENCE_PARTICLE_BIRTH_OBSERVER',
                       'REFERENCE_EFFECT_PARTICLE_FRAME_EULER_ANGLES_TO_ROTATION_MATRIX',
                       'VERIFY_EFFECT_PARTICLE_FRAME_EULER_ANGLES_TO_ROTATION_MATRIX',
                       'REFERENCE_ROTATION_PRODUCT', 'VERIFY_ROTATION_PRODUCT',
                       'REFERENCE_PHYSICS_WORLD_LEAVES', 'VERIFY_PHYSICS_WORLD_LEAVES',
                       'REFERENCE_SOURCE_CALL_WORD_STORES', 'REFERENCE_SMALL_MEMORY_TRANSFERS',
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
            if bool(result['calls']) == bool(switch) or ('Native frame emitter basis:' in run.stderr) == bool(switch):
                raise ValueError(f'Unexpected emitter basis records for {switch or "direct"}')
            if not switch:
                if result['euler'] != report['physical']['euler'] + 15 or result['product'] != report['physical']['product'] + 3:
                    raise ValueError('Wrong partial admission counts')
                if result['observed'] != report['physical']['ordered_stores']:
                    raise ValueError('Wrong observed store count')
            report['modes'][switch or 'direct'] = result
        changed = [p for p,h in hashes().items() if h != report['source_sha256'][p]]
        if changed:
            raise ValueError(f'emitter basis inputs changed during comparison {changed}')
        print(report['modes']['direct'])
    report['passed'] = True
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
