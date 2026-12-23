#!/usr/bin/env python3
"""Check TU1.5 1DC638 and 1DC39B body matrices against physical i386 calls."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import random
import re
import struct
import subprocess
import tempfile

import native_frame_misc_replacements as misc
import native_object_motion_tail_replacements as motion
from validate_native_node_rebuild_transfer_tu15 import PIN, Xbe, physical_original, sha
from validate_native_collection_polygon_tu15 import ROOT, STORAGE

RUNTIME = ROOT / 'src/physics/runtime'
LIVE = ROOT / 'src/physics/physics_live_support_tu15_generated.cpp'
SCENE = ROOT / 'src/rendering/renderer/source_scene_device_constructor_tu15_generated.cpp'
WORLD = ROOT / 'src/physics/physics_live_world_tu15.cpp'
TEST = ROOT / 'tests/native_tu15_frame_body_matrix_tests.cpp'
SCALE, DATA, STACK = 0x46a000, 0x61000000, 0x62000000
REGIONS = ((SCALE, 4096), (DATA, 8192), (STACK, 4096))
CHILDREN = {
    '2e44d0': 'f6d0f30853705efbda5a52c34822f653cf138c9773ed0707d4f9a49127cbea58',
    '2e4650': '8a278708d9a4db02f3affd2d9eee7a7f408fad377004526eaa2beeae7cbd2dab',
}
SITES = {0x1dc638: ('1dc610', 0x1dc624), 0x1dc39b: ('1dc270', 0x1dc390)}


def authenticate(raw, name):
    match = motion.body(raw, name)
    if not match:
        raise ValueError(f'Missing owner {name}')
    if name in ('1dc610', '1d8b90'):
        if not misc.admitted(raw, name):
            raise ValueError(f'Unpinned frame owner {name}')
    elif hashlib.sha256(match[0].encode()).hexdigest() != {**motion.PINS, **CHILDREN}[name]:
        raise ValueError(f'Unpinned motion owner {name}')
    return match[0]


def bindings(work):
    world = WORLD.read_text()
    for hook in ('#include "physics/runtime/native_tu15_frame_body_matrix_scope.hpp"',
                 'const native_frame_body_matrix::Scope<Impl> matrices(frame,active,*this,fp,',
                 'native_frame_body_matrix::Placement{lease,journal,child.gp[4],move->row});',
                 'std::optional<native_frame_body_matrix::Scope<Impl>> body_matrix;',
                 'body_matrix.emplace(frame,active,*this,fp);'):
        if world.count(hook) != 1:
            raise ValueError(f'Missing World binding {hook}')
    original = world[world.index('    void required_entry_original('):]
    if original.index('if(source_scene_device_constructor_tu15_owns_entry(c.target))') > original.index(
            'case Module::World:'):
        raise ValueError('Changed priority of the Scene owner')
    live, scene = LIVE.read_text(), SCENE.read_text()
    owns = re.search(r'^bool source_scene_device_constructor_tu15_owns_entry\(.*$', scene, re.M)[0]
    if owns.count('case 0x1d8b90u:') != 1:
        raise ValueError('Missing Scene owner')
    selector = re.search(r'^std::uint32_t selected\(.*$', scene, re.M)[0]
    tested = []

    def mutate(source, name, before, after):
        body = authenticate(source, name)
        if body.count(before) != 1:
            raise ValueError(f'Missing original {before}')
        try:
            authenticate(source.replace(body, body.replace(before, after)), name)
        except ValueError:
            tested.append(name)
        else:
            raise ValueError(f'Changed owner admitted at {name}')

    for site, (parent, _) in SITES.items():
        original_call = (f'const auto target=0x1d8b90u;s.push(0x{site:x}u,0x{site+5:x}u);'
                         f'dispatch(s,target,0x{site:x}u,false);')
        mutate(live, parent, original_call, original_call.replace('false', 'true'))
    mutate(scene, '1d8b90', 's.pop();s.gp[4]+=0u', 's.pop();s.gp[4]+=4u')
    mutate(scene, '2e4650', 'run_2e44d0(s);', '')
    mutate(scene, '2e44d0', 's.pop();s.gp[4]+=8u', 's.pop();s.gp[4]+=0u')
    bodies = []
    for name in (*CHILDREN, '1d8b90'):
        body = authenticate(scene, name)
        for word in set(re.findall(r'selected\((0x[0-9a-f]+u),s.image\)', body)):
            if selector.count(f'case {word}:return {word};') != 1:
                raise ValueError(f'Changed Scene operand {word}')
        bodies.append(re.sub(r'selected\((0x[0-9a-f]+u),s.image\)', r'\1', body))
    replay = misc.reference('1d8b90', misc.body(scene, '1d8b90'))
    replay = replay.replace(misc.reference_name('1d8b90'), 'replay_matrix')
    bodies.append(re.sub(r'selected\((0x[0-9a-f]+u),s.image\)', r'\1', replay))
    (work / 'matrix_reference.inc').write_text('\n'.join(bodies))
    return tested


def physical(image, work):
    rng = random.Random(0x1d8b90)
    rows = []
    for site in SITES:
        if image.read(site, 5) != b'\xe8' + struct.pack('<i', 0x1d8b90 - site - 5):
            raise ValueError(f'Wrong TU1.5 CALL at {site:x}')
    for variant in range(36):
        for site, (_, entry) in SITES.items():
            pages = {p: bytearray(rng.randbytes(n)) for p,n in REGIONS}

            def put(at, value):
                base = next(p for p,data in pages.items() if p <= at and at + 4 <= p + len(data))
                pages[base][at-base:at-base+4] = struct.pack('<I', value & 0xffffffff)

            gp = [rng.getrandbits(32) for _ in range(8)]
            marker = site == 0x1dc638
            sp = gp[4] = STACK + 0x600 + (variant % 4) * 4
            slot = sp - (8 if marker else 4)
            local = ((slot - 4) & ~15) - 64
            output = sp if marker else sp + 0xac
            model, table, rigid, transform = DATA + 0x140, DATA + 0x400, DATA + 0xc00, DATA + 0xe00
            alias = 20 <= variant < 32
            offset = 16 <= variant < 20
            if variant >= 32:
                # Deliberately vary byte alignment on the caller's stack.
                gp[4] += 1 + variant % 3
            if 20 <= variant < 24:
                transform = local - 16  # Each staged row replaces the next input.
            elif 24 <= variant < 28:
                transform = output & ~15
            elif 28 <= variant < 32:
                model = slot - 8  # PUSH EBP publishes model flags before the test.
                gp[5] &= ~64
            index = variant % 7
            gp[7] = model
            if marker:
                gp[0] = (gp[0] & 0xffffff00) | index
            else:
                gp[3] = index
            put(model + 4, (rng.getrandbits(32) & ~0x640) | (64 if offset else 0))
            put(model + 0x18, index)
            put(model + 0x70, table)
            put(model + 0x74, 7)
            put(table + index * 96 + 64, rigid)
            put(rigid + 0x3c, transform - 0x80)
            for i in range(16):
                if offset:
                    # Exercise the genuine 2E4650 and 2E44D0 arithmetic.
                    for address in (transform, model + 0x30):
                        put(address + i * 4, struct.unpack('<I', struct.pack('<f', rng.uniform(-3, 3)))[0])
                else:
                    values = (0, 0x80000000, 1, 0x7f800000, 0x7fc0abcd, 0xff800123, rng.getrandbits(32))
                    put(transform + i * 4, values[(i + variant) % len(values)])
            if variant % 3 == 0:
                put(0x46a0d0, int.from_bytes(image.read(0x46a0d0, 4), 'little'))
            # The physical harness seeds a stop PC and its two dummy arguments.
            put(gp[4], 0x63000000)
            put(gp[4] + 4, 0)
            put(gp[4] + 8, 0)
            number = len(rows)
            rows.append(dict(id=number, name=f'{site:x}-{variant}', site=site, entry=entry, gp=gp,
                direct=variant < 16, alias=alias, offset=offset, eflags=0x202 | (rng.getrandbits(12) & 0x8d5),
                xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in gp],
                before_fp=[(0x7f,0x27f,0x37f)[number % 3] | ((number & 3) << 10),
                           ((variant & 7) << 11) | (number & 63) | 0x4100,
                           0x1f80 | ((number & 3) << 13) | (number & 63) | (0x8040 if number & 4 else 0)],
                live_x87=[], matrix=0, source=0, max_steps=300, stop_before_entries=[site + 5],
                banks=[dict(address=p, before=data.hex()) for p,data in pages.items()]))
    entries = (0x1dc610, 0x1dc270, 0x1d8b90, 0x2e4650, 0x2e44d0)
    # Verify placement depth independently. Run the complete 1DC270
    # prologue through 1DC610, and the row loop from its PUSH ESI.
    prefixes = []
    for source in rows[:8]:
        marker = source['site'] == 0x1dc638
        gp = source['gp'].copy()
        if marker:
            gp[0] = gp[7]
            gp[4] += 0x180
        else:
            gp[4] += 4
        prefixes.append(dict(source, id=len(rows)+len(prefixes), entry=0x1dc270 if marker else 0x1dc389, gp=gp))
    results, proof = physical_original(image, rows + prefixes, work, entries=entries, regions=REGIONS,
                                       capture_boundary_x87=True, preserve_x87_prefix=True)
    outcomes = results['cases']
    prefix_stores = 0
    for prefix, end in zip(prefixes, outcomes[len(rows):], strict=True):
        marker = prefix['site'] == 0x1dc638
        entry = prefix['gp'][4] + (0 if marker else 0x144)
        slot = entry - (0x188 if marker else 0x14c)
        if (not end['completed'] or end['stopped_at'] != prefix['site'] + 5 or
                end['boundary_gp'][4] != slot + 4 or end['boundary_gp'][1] != prefix['gp'][7] or
                end['boundary_gp'][6] != slot + (8 if marker else 0xb0) or
                not any(w['instruction'] == prefix['site'] and w['address'] == slot for w in end['writes'])):
            raise ValueError('Wrong 1DC270 placement depth')
        prefix_stores += len(end['writes'])
    total_stores = scalar_loads = 0
    for row, end in zip(rows, outcomes[:len(rows)], strict=True):
        site = row['site']
        sp = row['gp'][4]
        marker = site == 0x1dc638
        slot = sp - (8 if marker else 4)
        stores = end['writes']
        if (not end['completed'] or end['id'] != row['id'] or end['stopped_at'] != site + 5 or
                end['boundary_x87'] or not stores):
            raise ValueError(f'Incomplete original {row["name"]}')
        call = stores[int(marker)]
        if (call['instruction'] != site or call['address'] != slot or
                int.from_bytes(bytes.fromhex(call['written']), 'little') != site + 5):
            raise ValueError('Wrong CALL return store')
        if (end['reads'][-1]['address'], end['reads'][-1]['instruction']) != (slot, 0x1d8c7e):
            raise ValueError('Missing return')
        local = ((slot - 4) & ~15) - 64
        elements = [r['address'] for r in end['reads'] if 0x1d8bf8 <= r['instruction'] <= 0x1d8c70]
        if elements != [local + 16*i + 4*j for i in range(4) for j in range(3)]:
            raise ValueError('Expected 12 original local scalar reads')
        if row['direct']:
            scalar_loads += len(elements)
        row.update(final_gp=end['boundary_gp'], final_xmm=end['boundary_xmm'], final_fp=end['after_fp'],
                   final_eflags=end['boundary_eflags'], exit=0x1d8c7e,
                   stores=[[w[key] for key in ('instruction', 'address', 'before', 'written')] for w in stores])
        total_stores += len(stores)
    proof.update(ordered_stores=total_stores, placement_prefixes=len(prefixes), prefix_stores=prefix_stores,
                 checked_returns=len(rows), checked_elements=12*len(rows),
                 direct_local_reads_eliminated=scalar_loads)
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
              LIVE, SCENE, WORLD, Path(misc.__file__), Path(motion.__file__), *STORAGE]
    inputs.extend(ROOT / p for p in (
        'src/gameplay/objects/native_tu15_record_frame.hpp',
        'src/gameplay/objects/native_tu15_record_frame_systems.hpp',
        'src/rendering/renderer/native_tu15_body_matrix.hpp',
        'src/rendering/renderer/native_tu15_body_matrix_systems.hpp',
        'src/gameplay/native_tu15_small_queries_common.hpp',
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
        'frame_body_matrix','frame_body_matrix_scope','frame_inputs','motion_transfer_policy','frame_tick',
        'component_transform','object_motion_tail','motion_call','object_tick','object_tick_systems',
        'required_owner_policy','presented_placement'))
    inputs.extend(RUNTIME / name for name in ('physics_step_internal.hpp','physics_contact_runtime_internal.hpp',
                                              'physics_world_runtime_internal.hpp','native_crt_stack_store.hpp'))
    def hashes():
        return {str(p.relative_to(ROOT)):sha(p) for p in inputs}
    report = dict(source_sha256=hashes(), xbe_sha256=PIN, sanitizers=args.sanitizers,
                  scope='Two original caller prefixes, the Scene body matrix, offset children and a controlled World.',
                  retained_large_artifacts=[], modes={})
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as directory:
        work = Path(directory)
        report['scratch'] = directory
        report['rejected_mutations'] = bindings(work)
        rows, report['physical'] = physical(Xbe(args.xbe), work)
        fixture, binary = work / 'cases.json', work / 'body-matrix'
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
        for switch in ('', 'REFERENCE_FRAME_BODY_MATRIX', 'REFERENCE_NATIVE_FRAME_TICK',
                       'REFERENCE_BODY_MATRIX', 'VERIFY_BODY_MATRIX', 'REFERENCE_RECORD_FRAME',
                       'VERIFY_RECORD_FRAME', 'REFERENCE_OBJECT_MOTION_TAIL', 'VERIFY_OBJECT_MOTION_TAIL',
                       'REFERENCE_VEHICLE_TRANSFORMS', 'REFERENCE_VEHICLE_MOTION_UPDATES',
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
            if bool(result['calls']) == bool(switch) or ('Native frame body matrix:' in run.stderr) == bool(switch):
                raise ValueError(f'Unexpected body matrix records for {switch or "direct"}')
            report['modes'][switch or 'direct'] = result
        changed = [p for p,h in hashes().items() if h != report['source_sha256'][p]]
        if changed:
            raise ValueError(f'Body matrix inputs changed during comparison {changed}')
        print(report['modes']['direct'])
    report['passed'] = True
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
