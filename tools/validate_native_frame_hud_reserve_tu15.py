#!/usr/bin/env python3
"""Compare the actual TU1.5 weapon HUD reserve query, linked and team calls against i386."""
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
import native_weapon_reserve_sum_replacements as reserve
from validate_native_node_rebuild_transfer_tu15 import PIN, Xbe, physical_original, sha
from validate_native_collection_polygon_tu15 import ROOT, STORAGE

RUNTIME = ROOT / 'src/physics/runtime'
LIVE = ROOT / 'src/physics/physics_live_support_tu15_generated.cpp'
HUD = ROOT / 'src/gameplay/weapons/source_weapon_hud_tu15_generated.cpp'
WORLD = ROOT / 'src/physics/physics_live_world_tu15.cpp'
TEST = ROOT / 'tests/native_tu15_frame_hud_reserve_tests.cpp'
DATA, STACK = 0x61000000, 0x62000000
REGIONS = tuple((base, 4096) for base in (0x4ec000, 0x4f0000, 0x4f3000, 0x4f6000, 0x51d000, 0x56d000))
REGIONS += ((DATA, 24576), (STACK, 4096))


def bindings(work):
    world = WORLD.read_text()
    for hook in ('#include "physics/runtime/native_tu15_frame_hud_reserve_scope.hpp"',
                 'std::optional<native_frame_hud_reserve::Scope<Impl>> hud_reserve;',
                 'hud_reserve.emplace(frame,active,*this,fp);',
                 'source_run_physics_live_support_tu15(m,c.target,a,fp,services(),o);'):
        if hook not in world:
            raise ValueError(f'Missing World binding {hook}')
    live, hud = LIVE.read_text(), HUD.read_text()
    owns = re.search(r'^bool source_physics_live_support_tu15_owns_entry\(.*$', live, re.M)[0]
    if owns.count('case 0x1059c0u:') != 1:
        raise ValueError('Missing reserve owner')
    if hashlib.sha256(reserve.function(live, '1059c0').encode()).hexdigest() != reserve.RAW_PIN:
        raise ValueError('Changed live reserve body')
    selector = re.search(r'^std::uint32_t selected\(.*$', hud, re.M)[0]
    for word in (0x1059c0, 0x105742):
        if selector.count(f'case 0x{word:x}u:return 0x{word:x}u;') != 1:
            raise ValueError('Wrong HUD target or resume')
    rejected = []
    for source, name, original in (
            (hud, '1055f0', 'dispatch(s,target,0x10573du,false);'),
            (live, '1059c0', 'run_10b0f0(s);'),
            (live, '10b0f0', 'run_15c7f0(s);'),
            (live, '15c7f0', 's.pop();s.gp[4]+=4u;return;')):
        if not misc.admitted(source, name):
            raise ValueError(f'Unpinned owner {name}')
        body = misc.body(source, name)[0]
        if body.count(original) != 1:
            raise ValueError(f'Unexpected boundary {name}')
        if misc.admitted(source.replace(body, body.replace(original, '')), name):
            raise ValueError(f'Mutated owner accepted {name}')
        rejected.append(name)
    # Live 1059C0 runs the full instruction owner. Its two children
    # admit the standard native bridge and the pinned comparison route.
    bodies = []
    for name in ('15c7f0', '10b0f0'):
        body = misc.body(live, name)
        bodies.append(body[0])
        bodies.append(misc.reference(name, body).replace(misc.reference_name(name), 'replay_' + name))
    (work / 'reserve_reference.inc').write_text('\n'.join(bodies))
    return rejected


def physical(image, work):
    rng = random.Random(0x10573d)
    for site, target in ((0x10573d, 0x1059c0), (0x1059ef, 0x10b0f0), (0x10b142, 0x15c7f0)):
        if image.read(site, 5) != b'\xe8' + struct.pack('<i', target - site - 5):
            raise ValueError(f'Wrong original child at {site:x}')
    rows = []
    for i in range(80):
        memory = {base: bytearray(rng.randbytes(size)) for base, size in REGIONS}

        def put(at, value, width=4):
            base = next(p for p,data in memory.items() if p <= at and at+width <= p+len(data))
            memory[base][at-base:at-base+width] = (value & ((1 << (8*width))-1)).to_bytes(width, 'little')

        gp = [rng.getrandbits(32) for _ in range(8)]
        index = gp[0] = i % 4
        sp = gp[4] = STACK + 0x600 + (i // 4) % 4
        gp[6], gp[7] = DATA + 0x100, DATA + 0x200
        for displacement, value in ((0, 0x63000000), (4, 0), (8, 0), (0x98, 0xd4470003)):
            put(sp + displacement, value)
        weapon, vehicle = DATA + 0x800, DATA + 0xc00
        headers, table, game, session = DATA + 0x300, DATA + 0x400, DATA + 0x2000, DATA + 0x2800
        tags, definition, magazines = DATA + 0x4000, DATA + 0x4400, DATA + 0x4800
        alias = i >= 64
        kind = i % 4 if alias else -1
        # Zero is the repeated self/empty path. One and two reach the
        # team child and exercise both ordinary and alternate epilogues.
        path = (0, 8, 8, 2)[i] if i < 4 else i % 10
        if alias:
            path = 8 if kind == 3 else 0
            if kind == 0:
                gp[6] = sp - 8 - 0x2a
                put(gp[7] + 10, 7, 2) # MOV DX overwrites the pushed handle
            if kind == 1:
                gp[6] = sp - 4 - 0x2a
                put(gp[7] + 10, 0x103, 2) # and the skip byte
            if kind == 2:
                weapon = sp - 16 - 0x22a - (index << 4) # reads 1059E7
        put(0x4ecbd0, headers)
        put(headers + 0x44, table)
        put(0x4f3218, game)
        put(game + 8, 3 if path == 0 else 2)
        put(game + 0x180, 8 if path == 5 else 7)
        put(game + 0x22c, 0 if path == 7 else 32, 1)
        put(0x4f63b8, session)
        put(session + 0xc14, 2)
        put(0x56dfa8, 0 if path == 4 else DATA)
        mask = sp - 52 if kind == 3 else DATA + 0x3800
        put(0x51df9c, mask)
        put(mask, 0 if path == 6 else 0xffff, 2)
        put(0x4f0414, tags)
        put(tags + 16*11 + 8, definition)
        put(definition + 0x2c0, 2 if i >= 4 and i % 5 == 4 else 4)
        put(definition + 0x2c4, magazines)
        put(magazines + 0x5c*index + 0xc, rng.getrandbits(16), 2)
        tag = 0xac0b000b
        for n, address in ((3, weapon), (6, vehicle), (7, DATA + 0x1000), (8, DATA + 0x1400),
                           (9, DATA + 0x1800), (10, DATA + 0x1c00)):
            put(table + n*12 + 8, address)
            put(address, tag if n != 9 else tag + 1)
            put(address + 0x22a + 16*index, rng.getrandbits(16), 2)
            put(address + 0x12c, 0 if path == 1 else 1, 1)
            put(address + 0x154, -1 if path == 2 else 0x88000006)
        put(vehicle + 0x13c, -1 if path == 3 else 0x100 + (i % 13))
        choices = (-1, 0xd4470003, 0x77120007, 0x77120008, 0x77120009, 0x7712000a)
        slots = list(rng.choices(choices, k=4))
        if i < 2:
            slots = [0xd4470003, -1, -1, -1]
        elif i == 2:
            slots = [0x77120007, 0x77120008, 0x77120009, 0x7712000a]
        for n,value in enumerate(slots):
            put(vehicle + 0x218 + 4*n, value)
        rows.append(dict(id=i, name=f'hud-{i}', entry=0x10572b, site=0x10573d,
            direct=not alias, alias=alias, gp=gp, eflags=0x202 | (rng.getrandbits(12) & 0x8d5),
            xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in gp],
            before_fp=[(0x7f,0x27f,0x37f)[i % 3] | ((i & 3) << 10),
                       ((i & 7) << 11) | (i & 63) | 0x4100,
                       0x1f80 | ((i & 3) << 13) | (i & 63) | (0x8040 if i & 4 else 0)],
            live_x87=[], matrix=0, source=0, max_steps=350, stop_before_entries=[0x105742],
            banks=[dict(address=p, before=data.hex()) for p,data in memory.items()]))
    results, proof = physical_original(image, rows, work, entries=(0x1055f0, 0x1059c0, 0x10b0f0, 0x15c7f0),
                                       regions=REGIONS, capture_boundary_x87=True, preserve_x87_prefix=True)
    total = arguments = saved = last = teams = masks = linked = vehicles = 0
    for row, end in zip(rows, results['cases'], strict=True):
        stores = end['writes']
        sp = row['gp'][4]
        first = [w['instruction'] for w in stores[:4]]
        ret = end['reads'][-1]
        if (not end['completed'] or end['id'] != row['id'] or end['stopped_at'] != 0x105742 or
                end['boundary_x87'] or end['boundary_gp'][4] != sp or first != [0x105736,0x105738,0x105739,0x10573d]
                or ret['address'] != sp-12 or ret['instruction'] not in (0x105bf0,0x105c08)):
            raise ValueError(f'Incomplete original {row["name"]}')
        if row['direct']:
            pcs = {w['instruction'] for w in stores}
            teams += 0x10b142 in pcs
            masks += 0x15c81c in pcs
            linked += any(r['instruction'] == 0x1059f8 for r in end['reads'])
            vehicles += 0x105a5e in pcs
            last += ret['instruction'] == 0x105bf0
            arguments += sum(r['address'] in (sp-8, sp-4) and r['instruction'] not in
                             (0x105ac5, 0x105b2c, 0x105b93) for r in end['reads'])
            saved += sum(r['instruction'] in (0x105ac5,0x105b2c,0x105b93) for r in end['reads'])
        row.update(final_gp=end['boundary_gp'], final_xmm=end['boundary_xmm'], final_fp=end['after_fp'],
                   final_eflags=end['boundary_eflags'], exit=ret['instruction'],
                   stores=[[w[key] for key in ('instruction', 'address', 'before', 'written')] for w in stores])
        total += len(stores)
    proof.update(ordered_stores=total, checked_returns=len(rows), argument_reads=arguments, vehicle_reloads=saved,
                 team=teams, mask=masks, linked=linked, vehicle=vehicles, alternate_exit=last)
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
              LIVE, HUD, WORLD, Path(misc.__file__), Path(reserve.__file__), *STORAGE]
    inputs.extend(ROOT / p for p in (
        'src/gameplay/weapons/native_tu15_weapon_hud_snapshot.hpp',
        'src/gameplay/weapons/native_tu15_weapon_hud_snapshot_systems.hpp',
        'src/gameplay/units/native_tu15_seat_sum.hpp',
        'src/gameplay/units/native_tu15_seat_sum_systems.hpp',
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
        'frame_hud_reserve','frame_hud_reserve_scope','frame_inputs','motion_transfer_policy','frame_tick',
        'linked_object_query','linked_object_query_systems','team_query','team_query_systems',
        'matrix_leaves','object_tick','object_tick_systems',
        'required_owner_policy'))
    inputs.extend(RUNTIME / name for name in ('physics_step_internal.hpp','physics_contact_runtime_internal.hpp',
                                              'physics_world_runtime_internal.hpp','native_crt_stack_store.hpp'))
    def hashes():
        return {str(p.relative_to(ROOT)):sha(p) for p in inputs}
    report = dict(source_sha256=hashes(), xbe_sha256=PIN, sanitizers=args.sanitizers,
                  scope='Weapon HUD caller, LiveSupport reserve, linked and team queries in a controlled World.',
                  retained_large_artifacts=[], modes={})
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as directory:
        work = Path(directory)
        report['scratch'] = directory
        report['rejected_mutations'] = bindings(work)
        rows, report['physical'] = physical(Xbe(args.xbe), work)
        fixture, binary = work / 'cases.json', work / 'hud-reserve'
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
        for switch in ('', 'REFERENCE_FRAME_HUD_RESERVE', 'REFERENCE_NATIVE_FRAME_TICK',
                       'REFERENCE_WEAPON_HUD_SNAPSHOT', 'VERIFY_WEAPON_HUD_SNAPSHOT',
                       'REFERENCE_SEAT_SUM', 'VERIFY_SEAT_SUM',
                       'REFERENCE_LINKED_OBJECT_QUERY', 'VERIFY_LINKED_OBJECT_QUERY',
                       'REFERENCE_TEAM_QUERY', 'VERIFY_TEAM_QUERY',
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
            if bool(result['calls']) == bool(switch) or ('Native frame HUD reserve:' in run.stderr) == bool(switch):
                raise ValueError(f'Unexpected HUD reserve records for {switch or "direct"}')
            if not switch:
                for key in ('team', 'mask', 'linked', 'vehicle'):
                    if result[key] != report['physical'][key] or not result[key]:
                        raise ValueError(f'Wrong reserve path {key}')
                if result['observed'] != report['physical']['ordered_stores']:
                    raise ValueError('Wrong observed store count')
            report['modes'][switch or 'direct'] = result
        changed = [p for p,h in hashes().items() if h != report['source_sha256'][p]]
        if changed:
            raise ValueError(f'HUD reserve inputs changed during comparison {changed}')
        print(report['modes']['direct'])
    report['passed'] = True
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
