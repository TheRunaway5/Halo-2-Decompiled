#!/usr/bin/env python3
"""Match the twelve TU1.5 CALLs, their integer queries and the guarded return path."""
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

import native_frame_effect_combat as combat
import native_frame_misc_replacements as misc
import native_object_hierarchy_root_replacements as hierarchy
import native_particle_birth_interface_replacements as birth
import native_player_finished_1f0670_replacements as finished
import native_projectile_firing_context_replacements as firing
from validate_native_node_rebuild_transfer_tu15 import PIN, Xbe, physical_original, sha
from validate_native_collection_polygon_tu15 import ROOT, STORAGE

RUNTIME = ROOT / 'src/physics/runtime'
LIVE = ROOT / 'src/physics/physics_live_support_tu15_generated.cpp'
SHADOW = ROOT / 'src/rendering/shadows/source_shadow_frame_tu15_generated.cpp'
COMBAT = ROOT / 'src/gameplay/units/source_combat_action_tu15_generated.cpp'
PARTICLE = ROOT / 'src/rendering/effects/source_effect_particle_frame_tu15_generated.cpp'
DEATH = ROOT / 'src/gameplay/units/death_cycle_runtime_tu15_generated.cpp'
ENGINE = ROOT / 'src/gameplay/multiplayer/source_multiplayer_engines_tu15_generated.cpp'
SANDBOX = ROOT / 'src/gameplay/objects/source_sandbox_special_tu15_generated.cpp'
WORLD = ROOT / 'src/physics/physics_live_world_tu15.cpp'
FINISHED = ROOT / 'src/gameplay/multiplayer/native_tu15_player_finished_weapon_slot.hpp'
TEST = ROOT / 'tests/native_tu15_frame_integer_queries_tests.cpp'
SITES = {
    0x17c637: (0x17c5c0, 0x11e780, (DEATH,)),
    0x17c351: (0x17c330, 0xbbd10, (DEATH,)),
    0x168d30: (0x168ca1, 0xce230, (SANDBOX,)),
    0x1f041a: (0x1efd60, 0xce230, (ENGINE,)),
    **{pc: (0x1efd60, 0x13f620, (ENGINE,)) for pc in
       (0x1efe29, 0x1efe8b, 0x1efeed, 0x1eff2b, 0x1eff8e, 0x1effdf)},
    0x1f0ccf: (0x1f0670, 0xce230, (ENGINE,)),
    0x1f0cfc: (0x1f0670, 0xce230, (ENGINE,)),
    0x16900a: (0x168ded, 0x11e060, (SANDBOX,)),
    0x16b61e: (0x16b4e8, 0x11e060, (SANDBOX,)),
    0x16b533: (0x16b4e8, 0xcfb40, (SANDBOX,)),
    0x1067ac: (0x106760, 0xcfb40, (DEATH, SANDBOX)),
    0xeb3f5: (0xeb360, 0xcfb40, (DEATH,)),
    0x251158: (0x250c60, 0x22ac90, (DEATH,)),
}
RETURNS = {
    0x13f620: (0x13f62f,),
    0x11e780: (0x11e7a6,), 0xbbd10: (0xbbd47,), 0xce230: (0xce258, 0xce25b),
    0x11e060: (0x11e090, 0x11e09b), 0xcfb40: (0xcfb70,), 0x22ac90: (0x22ac99,), 0x22ac80: (0x22ac86,),
}
DATA, STACK = 0x61000000, 0x62000000
REGIONS = ((0x4ec000, 4096), (0x4f3000, 4096), (0x51d000, 4096), (DATA, 16384), (STACK, 4096))


def require_call(text, source, site):
    parent, target, _ = SITES[site]
    block = re.search(r'^static void run_' + f'{parent:x}' + r'\(WorldState &s\) \{.*?\n\}', text, re.M | re.S)[0]
    route = re.search(r'^static void dispatch\(.*$', text, re.M)[0]
    if 's.required(site,target,tail);' not in route:
        raise ValueError('Missing required child')
    if source == ENGINE:
        owned = {int(p, 16) for p in re.findall(r'case 0x([0-9a-f]+)u:', route)}
    else:
        selector = re.search(r'^std::uint32_t selected\(.*$', text, re.M)[0]
        actual = {int(p, 16):int(t, 16) for p,t in re.findall(r'case 0x([0-9a-f]+)u:return 0x([0-9a-f]+)u;', selector)}
        owned = {actual[int(x, 16)] for x in re.findall(r'if\(target==selected\(0x([0-9a-f]+)u,', route)}
    def argument(word):
        if source == ENGINE:
            return f'0x{word:x}u'
        if actual.get(word) != word:
            raise ValueError('Changed selected TU1.5 operand')
        return f'selected(0x{word:x}u,s.image)'
    method = site == 0x251158
    callee = f'r(s.memory,({argument(24)}+s.gp[2]),4)' if method else argument(target)
    link = argument(site + (3 if method else 5))
    call = (f'const auto target={callee};s.push(0x{site:x}u,{link});'
            f'dispatch(s,target,0x{site:x}u,false);')
    if not owned or target in owned or (method and 0x22ac80 in owned) or block.count(call) != 1:
        raise ValueError(f'Changed {source.name} caller {site:x}')


def bindings(work):
    world = WORLD.read_text()
    for hook in ('#include "physics/runtime/native_tu15_frame_integer_queries_scope.hpp"',
                 'std::optional<native_frame_integer_queries::Scope<Impl>> integer_queries;',
                 'integer_queries.emplace(frame,active,*this,fp);'):
        if world.count(hook) != 1:
            raise ValueError(f'Missing World binding {hook}')
    original = world[world.index('    void required_entry_original('):]
    if original.index('if(source_shadow_frame_tu15_owns_entry(c.target))') > original.index(
            'if(source_physics_live_support_tu15_owns_entry(c.target))'):
        raise ValueError('Changed BBD10 owner priority')
    sources = {p:p.read_text() for p in (LIVE, SHADOW, COMBAT, ENGINE, SANDBOX, DEATH)}
    prefix = birth.prefix_helper()
    if not prefix.admitted(sources[DEATH], prefix.world_helper()):
        raise ValueError('Missing particle caller')
    if finished.world.digest(finished.world.body(sources[ENGINE], '1f0670')) != finished.PIN:
        raise ValueError('Changed player-finished caller')
    hierarchy.authenticate(sources[SHADOW])
    combat.authenticate(sources[COMBAT], '22ac90')
    tested = set()
    rejected = []
    for site, (parent, _, paths) in SITES.items():
        for path in paths:
            raw = sources[path]
            if (parent, path) not in tested:
                if parent == 0x106760:
                    body = firing.function(raw, 'run_106760')
                    if firing.digest(body) not in firing.LEAVES[0][-2:]:
                        raise ValueError('Changed firing caller')
                elif parent not in (0x250c60, 0x1f0670) and not misc.admitted(raw, f'{parent:x}'):
                    raise ValueError(f'Changed native caller {parent:x}')
                tested.add((parent, path))
            require_call(raw, path, site)
            changed = raw.replace(f'dispatch(s,target,0x{site:x}u,false);', f'dispatch(s,target,0x{site:x}u,true);')
            try:
                require_call(changed, path, site)
            except ValueError:
                rejected.append([path.name, hex(site)])
            else:
                raise ValueError(f'Changed child route admitted at {site:x}')
    # Keep the full LiveSupport register and memory fallback in the fixture.
    # The two live cases plus zero cover the valid and rejected table words.
    live = sources[LIVE]
    resolver = re.search(r'^std::uint32_t canonical_branch\(.*$', live, re.M)[0]
    for word in (0, 0x11e070, 0x11e074):
        if f'case 0x{word:x}u:return 0x{word:x}u;' not in resolver:
            raise ValueError('Changed local table branch')
    bodies = [re.search(r'^std::uint32_t sign_extend\(.*?\n\}', live, re.M | re.S)[0]]
    for target in (0x11e780, 0x11e060, 0xce230, 0xcfb40):
        if not misc.admitted(live, f'{target:x}'):
            raise ValueError(f'Missing native leaf {target:x}')
        bodies.append(re.search(r'^static void run_' + f'{target:x}' + r'\(WorldState &s\) \{.*?\n\}', live, re.M | re.S)[0])
    bodies.append(re.sub(r'selected\((0x[0-9a-f]+u),s.image\)', r'\1',
                         combat.authenticate(sources[COMBAT], '22ac90')))
    sandbox = sources[SANDBOX]
    if not misc.admitted(sandbox, '13f620'):
        raise ValueError('Missing native game hold query')
    selector = re.search(r'^std::uint32_t selected\(.*$', sandbox, re.M)[0]
    hold = re.search(r'^static void run_13f620\(WorldState &s\) \{.*?\n\}', sandbox, re.M | re.S)[0]
    for word in re.findall(r'selected\((0x[0-9a-f]+u),s.image\)', hold):
        if f'case {word}:return {word};' not in selector:
            raise ValueError('Changed hold field address')
    bodies.append(re.sub(r'selected\((0x[0-9a-f]+u),s.image\)', r'\1', hold))
    alternate = PARTICLE.read_text()
    selector = re.search(r'^std::uint32_t selected\(.*$', alternate, re.M)[0]
    body = re.search(r'^static void run_22ac80\(WorldState &s\) \{.*?\n\}', alternate, re.M | re.S)[0]
    for word in re.findall(r'selected\((0x[0-9a-f]+u),s.image\)', body):
        if f'case {word}:return {word};' not in selector:
            raise ValueError('Changed alternate particle operand')
    bodies.append(re.sub(r'selected\((0x[0-9a-f]+u),s.image\)', r'\1', body))
    (work / 'integer_reference.inc').write_text('\n'.join(bodies))
    frame = FINISHED.read_text()
    if frame.count('class WeaponFrame {') != 1:
        raise ValueError('Missing native weapon caller')
    (work / 'weapon.inc').write_text(frame.replace('class WeaponFrame {', 'struct WeaponFrame {'))
    return rejected


def physical(image, work):
    rng = random.Random(0x17c637)
    rows = []
    for site, (_, target, _) in SITES.items():
        code = b'\xff\x52\x18' if site == 0x251158 else b'\xe8' + struct.pack('<i', target - site - 5)
        if image.read(site, len(code)) != code:
            raise ValueError(f'Wrong TU1.5 CALL at {site:x}')
    for table, target in ((0x45f330, 0x22ac90), (0x45f2d8, 0x22ac80)):
        if image.read(table + 24, 4) != struct.pack('<I', target):
            raise ValueError('Unexpected TU1.5 particle method')
    for variant in range(12):
        calls = [(p, t) for p, (_, t, _) in SITES.items()]
        if variant < 4:
            calls.append((0x251158, 0x22ac80))
        for site, target in calls:
            pages = {p: bytearray(rng.randbytes(n)) for p,n in REGIONS}
            def put(at, value, width=4):
                base = next(p for p,data in pages.items() if p <= at and at + width <= p + len(data))
                pages[base][at-base:at-base+width] = (value & ((1 << (8 * width))-1)).to_bytes(width, 'little')
            gp = [rng.getrandbits(32) for _ in range(8)]
            sp = gp[4] = STACK + 0x400 + variant % 4
            header, table, obj = DATA + 0x140, DATA + 0x240, DATA + 0x800
            alias = variant >= 8
            put(0x4ecbd0, header)
            put(header + 0x44, table)
            put(table + 3 * 12 + 8, obj)
            if target == 0x11e780:
                cluster = (0, 31, 32, -1, -32, -33, 255, 1, 2, 62, 63, 256)[variant]
                gp[0] = sp - 8 if alias else obj
                put(gp[0] + 4, cluster, 2)
                if alias:
                    cluster = struct.unpack('<h', struct.pack('<I', site + 5)[:2])[0]
                game = DATA + 0x500
                put(0x4f3218, game)
                put(game + 0x1178 + (cluster >> 5) * 4, (variant & 1) << (cluster & 31))
            elif target == 0xbbd10:
                gp[1] = 0xc0510003
                if alias:
                    # The walker must load the data pointer after PUSH ESI.
                    gp[6] = table
                    put(0x4ecbd0, sp - 8 - 0x44)
                    put(sp - 8, 0x70100000)
                for child in range(4):
                    row, body = table + 12 * (3 + child), obj + 0x100 * child
                    put(row + 2, 16 if variant % 4 == 0 else 0, 1)
                    put(row + 8, body)
                    put(body + 4, int(variant % 4 == 1 or child == 3 and variant % 4 == 3), 1)
                    put(body + 0x14, 0xffffffff if child == 3 else 0xdd330004 + child)
            elif target == 0xce230:
                gp[0] = 0x80000003
                index = (0, 1, -1, -2, 2, 7, -32768, 32767, 3, 0, -2, 5)[variant]
                gp[1] = gp[1] & 0xffff0000 | (index & 0xffff)
                address = sp - 4 if alias else DATA + 0x1000 + (variant % 4)
                put(table + 3 * 12 + 8, address - 0x218 - index * 4)
                put(address, rng.getrandbits(32))
            elif target == 0x11e060:
                gp[2] = (0, 1, 2, 3, 4, 0xffffffff, 1, 3, 0, 1, 0, 3)[variant]
                gp[6] = sp - 4 - 0x2ac if alias else obj
                put(gp[6] + 0x2a8, (2, 1, 0, -1, 2, 0, 2, 1, 2, 2, 0, 1)[variant])
                put(gp[6] + 0x2ac, 0xfffffff8 if variant % 2 else DATA + 0x1750)
            elif target == 0xcfb40:
                gp[0] = 0xd4510003
                first, second = (0xff if variant % 3 == 1 else 0x80), (0xff if variant % 3 == 2 else 7)
                if alias:
                    put(table + 3 * 12 + 8, sp - 8 - 0x212)
                    gp[3] = gp[3] & 0xffff0000 | first | (second << 8)
                else:
                    put(obj + 0x212, first, 1)
                    put(obj + 0x213, second, 1)
            elif target == 0x13f620:
                # Include a missing game, unaligned fields and a byte
                # replaced by this very CALL before the child reads it.
                game = sp - 9 if alias else (obj + (variant & 3) if variant else 0)
                put(0x51df50, game)
                if game:
                    put(game + 5, (variant * 81) & 255, 1)
            elif target in (0x22ac90, 0x22ac80):
                gp[1] = obj
                gp[2] = sp - 4 - 24 if alias else DATA + 0x1800
                put(gp[2] + 24, target)
                put(obj + 8, sp - 4 - 0x84 if alias else DATA + 0x1601)
            number = len(rows)
            length = 3 if site == 0x251158 else 5
            # HeaderUnanswered::ask consumes the immediate TEST AL,AL too.
            stop = site + length + (2 if site == 0x17c351 else 0)
            rows.append(dict(id=number, name=f'{site:x}-{variant}', entry=site, site=site, target=target,
                gp=gp, alias=alias, eflags=0x202 | (rng.getrandbits(12) & 0x8d5),
                xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in gp],
                before_fp=[(0x7f,0x27f,0x37f)[number % 3] | ((number & 3) << 10),
                           ((variant & 7) << 11) | (number & 63) | 0x4100,
                           0x1f80 | ((number & 3) << 13) | (number & 63) | (0x8040 if number & 4 else 0)],
                live_x87=[], matrix=0, source=0, max_steps=160, stop_before_entries=[stop],
                banks=[dict(address=p, before=data.hex()) for p,data in pages.items()]))
    entries = tuple(dict.fromkeys([parent for parent, _, _ in SITES.values()] + list(RETURNS)))
    results, proof = physical_original(image, rows, work, entries=entries, regions=REGIONS,
                                       capture_boundary_x87=True, preserve_x87_prefix=True)
    total_stores = 0
    for row, end in zip(rows, results['cases'], strict=True):
        site, target = row['site'], row['target']
        sp = row['gp'][4]
        stores = end['writes']
        saved = target in (0xbbd10, 0xcfb40)
        if (not end['completed'] or end['id'] != row['id'] or len(stores) != 1 + saved or
                end['stopped_at'] != row['stop_before_entries'][0] or end['boundary_x87']):
            raise ValueError(f'Incomplete physical call {row["name"]}')
        if (stores[0]['instruction'] != site or stores[0]['address'] != sp - 4 or
                int.from_bytes(bytes.fromhex(stores[0]['written']), 'little') != site + (3 if site == 0x251158 else 5)):
            raise ValueError('Wrong CALL return word')
        if saved and (stores[1]['instruction'] != (0xbbd15 if target == 0xbbd10 else 0xcfb55)
                      or stores[1]['address'] != sp - 8):
            raise ValueError('Wrong local register save')
        ret = end['reads'][-1]
        if ret['address'] != sp - 4 or ret['instruction'] not in RETURNS[target]:
            raise ValueError(f'Wrong RET for {row["name"]}')
        row.update(final_gp=end['boundary_gp'], final_xmm=end['boundary_xmm'], final_fp=end['after_fp'],
                   final_eflags=end['boundary_eflags'], exit=ret['instruction'],
                   jump_table=image.read(0x11e09c, 16).hex(),
                   stores=[[w[key] for key in ('instruction', 'address', 'before', 'written')] for w in stores])
        total_stores += len(stores)
    proof.update(ordered_stores=total_stores, checked_returns=len(rows),
                 cases_sha256=hashlib.sha256(json.dumps(rows,sort_keys=True).encode()).hexdigest())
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
              LIVE, SHADOW, COMBAT, PARTICLE, ENGINE, SANDBOX, DEATH, WORLD, *STORAGE]
    inputs.extend(Path(module.__file__) for module in (combat, misc, hierarchy, birth, finished, firing))
    inputs.extend(ROOT / p for p in (
        'src/physics/runtime/native_tu15_header_unanswered.hpp',
        'src/gameplay/units/native_tu15_effect_activity.hpp',
        'src/gameplay/players/native_tu15_player_weapon_sync.hpp',
        'src/gameplay/multiplayer/native_tu15_action_allowed.hpp',
        'src/gameplay/multiplayer/native_tu15_player_finished_weapon_slot.hpp',
        'src/gameplay/objects/native_tu15_first_person_model_preparation.hpp',
        'src/gameplay/objects/native_tu15_sandbox_object_attachment.hpp',
        'src/gameplay/weapons/native_tu15_projectile_firing_context.hpp',
        'src/physics/runtime/native_tu15_update_command_state.hpp',
        'src/rendering/effects/native_tu15_particle_birth_interface.hpp',
        'src/physics/runtime/native_tu15_cluster_visible.hpp',
        'src/physics/runtime/native_tu15_game_hold.hpp',
        'src/physics/runtime/native_tu15_slot_handle.hpp',
        'src/physics/runtime/native_tu15_kind_entry.hpp',
        'src/physics/runtime/native_tu15_both_slots.hpp',
        'src/rendering/native_observed_object_hierarchy_root.hpp',
        'src/gameplay/units/native_tu15_effect_combat.hpp',
        'src/rendering/native_tu15_object_hierarchy_root_systems.hpp',
        'src/gameplay/units/native_tu15_effect_runtime_call.hpp',
        'src/runtime/source_runtime_write_protection.inc',
        'include/halo2/detail/physics_scalar_memory.hpp',
        'include/halo2/source_runtime_memory.hpp',
        'include/halo2/source_runtime_write_protection.hpp',
        'include/halo2/physics_contact_runtime.hpp',
        'include/halo2/physics_contact_record.hpp',
        'tools/validate_native_tu15_prt_helpers.py',
        'tools/native_frame_update_actions.py',
        'tools/native_player_finished_weapon_slot_replacements.py',
    ))
    inputs.extend(RUNTIME / ('native_tu15_' + name + '.hpp') for name in (
        'frame_integer_queries','frame_integer_queries_scope','motion_transfer_policy','frame_tick',
        'small_queries_systems','kind_entry_systems','object_slots_systems','object_tick','move_queries',
        'update_common','required_owner_policy','world_leaves'))
    inputs.extend(RUNTIME / name for name in ('physics_step_internal.hpp','physics_contact_runtime_internal.hpp',
                                              'physics_world_runtime_internal.hpp','native_crt_stack_store.hpp'))
    def hashes():
        return {str(p.relative_to(ROOT)):sha(p) for p in inputs}
    report = dict(source_sha256=hashes(), xbe_sha256=PIN, sanitizers=args.sanitizers,
                  scope='Eighteen original CALLs, seven native leaves and a controlled World service table.',
                  retained_large_artifacts=[], modes={})
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as directory:
        work = Path(directory)
        report['scratch'] = directory
        report['rejected_calls'] = bindings(work)
        rows, report['physical'] = physical(Xbe(args.xbe), work)
        fixture, binary = work / 'cases.json', work / 'queries'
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
        for switch in ('', 'REFERENCE_FRAME_INTEGER_QUERIES', 'REFERENCE_NATIVE_FRAME_TICK',
                       'REFERENCE_SMALL_QUERIES', 'VERIFY_SMALL_QUERIES', 'REFERENCE_OBJECT_SLOTS',
                       'VERIFY_OBJECT_SLOTS', 'REFERENCE_KIND_ENTRY', 'VERIFY_KIND_ENTRY',
                       'REFERENCE_EFFECT_RUNTIME', 'REFERENCE_OBJECT_HIERARCHY_ROOT', 'REFERENCE_FRAME_WORDS',
                       'REFERENCE_INSTRUCTION_CALLBACKS', 'REFERENCE_LITERAL_INSTRUCTIONS',
                       'REFERENCE_SOURCE_CALL_WORD_STORES','REFERENCE_SCALAR_VECTOR_READS',
                       'INSTRUCTION_CENSUS', 'CENSUS_NATIVE_BRIDGES'):
            env = {**clean, 'HALO2_NATIVE_FRAME_TICK_STATS':'1'}
            if switch:
                env['HALO2_' + switch] = '1'
            run = subprocess.run([binary, fixture, 'off' if switch else 'direct'], env=env, timeout=120,
                                 capture_output=True, text=True)
            if run.returncode:
                raise ValueError(f'{switch or "direct"}: {run.stderr[-2500:]}')
            result = json.loads(run.stdout)
            if bool(result['calls']) == bool(switch) or ('Native frame integer queries:' in run.stderr) == bool(switch):
                raise ValueError(f'Unexpected integer query records for {switch or "direct"}')
            report['modes'][switch or 'direct'] = result
        changed = [p for p,h in hashes().items() if h != report['source_sha256'][p]]
        if changed:
            raise ValueError(f'Integer query inputs changed during comparison {changed}')
        print(report['modes']['direct'])
    report['passed'] = True
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
