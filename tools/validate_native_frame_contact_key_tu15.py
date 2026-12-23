#!/usr/bin/env python3
"""Test original TU1.5 contact matching and the selected 22DF44 comparison."""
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

import native_convex_process_prefix_2f8b60_replacements as convex
import native_frame_misc_replacements as misc
import native_moving_shape_frame_replacements as moving
import specialize_native_operands as operands
import native_frame_update_actions as actions
import native_seat_candidate_replacements as live_entry
import validate_native_frame_world_contacts as contacts
from validate_native_node_rebuild_transfer_tu15 import PIN, Xbe, physical_original, sha
from validate_native_collection_polygon_tu15 import ROOT, STORAGE

RUNTIME = ROOT / 'src/physics/runtime'
WORLD = ROOT / 'src/physics/physics_live_world_tu15.cpp'
LIVE = ROOT / 'src/physics/physics_live_support_tu15_generated.cpp'
TEST = ROOT / 'tests/native_tu15_frame_contact_key_tests.cpp'
DATA, STACK = 0x61000000, 0x62000000
REGIONS = tuple((base, 8192 if base == DATA else 4096) for base in
                (0x450000, 0x46a000, 0x4ec000, 0x52b000, 0x56b000, DATA, STACK))
CODE = {
    0x22def0: (0x10c, '3eefa78962ba14bbf1ec4ed248b8e066a64370308e0b1b12c7418477644402be'),
    0x22e040: (0x8d, 'd7f909a6b3af093867334a3acdc34589e42391a7e2fb5b828e38faa161faa453'),
    0x22e000: (0x33, '0811a808f65a6237f2e83f4dc8e8d1818f3dd532261460587352977fc38f9230'),
    0x22e0d0: (0xe0, '63ca5b81ba09b09455cc7f04a1420c2407d86c7cb0ed22156783638e402abbf4'),
}


ROOT_CODE = {
    0x2e5320: (895, 'd48f564e7eceb5c6a8baaedef4c92498da0934c723d0b8c671becc043a82d699'),
    0x2f8b60: (843, 'ce7999c60cae1acf2392b7a5899bb07f9d02a127634f23ba5be33099cdf49c37'),
}
MOVING_CONTROLS = ('REFERENCE_FRAME_MOVING_CONTACT_KEY', 'REFERENCE_FRAME_MOVING_SHAPE_TYPES',
    'REFERENCE_MOVING_SHAPE_FRAME', 'REFERENCE_CONVEX_PROCESS_PREFIX_2F8B60',
    'VERIFY_CONVEX_PROCESS_PREFIX_2F8B60', 'REFERENCE_CONTACT_CACHE_UPDATE_30CD00',
    'VERIFY_CONTACT_CACHE_UPDATE_30CD00', 'REFERENCE_CONTACT_PROPERTIES')


def moving_stack(image):
    # Verify both complete parent bodies, then the stack cleanups before
    # 2F8E04. The physical comparator starts at 22DEF0, below these callers.
    for pc, (length, digest) in ROOT_CODE.items():
        if hashlib.sha256(image.read(pc, length)).hexdigest() != digest:
            raise ValueError(f'Unexpected parent at {pc:x}')
    for pc, count in ((0x2e4645, 8), (0x30914a, 12), (0x309290, 12), (0x30f6dd, 20),
                      (0x30d38e, 12), (0x30d3c7, 12), (0x30d3e0, 12), (0x30d5b9, 12),
                      (0x30d5c2, 12), (0x2e47a4, 8)):
        if image.read(pc, 3) != bytes([0xc2, count, 0]):
            raise ValueError(f'Changed stack cleanup at {pc:x}')
    if image.read(0x1dd77a, 5) != bytes.fromhex('e871070500'):
        raise ValueError('Changed 1DD77A to 22DEF0 contact scan')
    for root in (0x1200, 0x2200):
        entry = STACK - root
        aligned = (entry - 4) & ~15
        query = aligned - 0x64 - 12 - 4
        convex_entry = aligned - 0x64 - 12 - 20
        confirmation = ((convex_entry - 4) & ~15) - 0x224 - 12 - 32
        if query - confirmation != 0x26c or entry - confirmation != 0x2f0:
            raise ValueError('Unexpected convex frame')
    return {'root_sha256': {hex(k): v[1] for k, v in ROOT_CODE.items()},
            'confirmation': '2F8E04 to 30CD00 with return 2F8E09', 'aligned_entry_distance': 0x2f0}


def physical(image, work):
    for pc, (length, digest) in CODE.items():
        if hashlib.sha256(image.read(pc, length)).hexdigest() != digest:
            raise ValueError(f'Unexpected TU1.5 code at {pc:x}')
    rows = []
    rng = random.Random(0x22df44)
    for i in range(120):
        banks = {base: bytearray(rng.randbytes(size)) for base, size in REGIONS}

        def put(at, value, kind='I'):
            base = next(p for p, buf in banks.items() if p <= at < p + len(buf))
            struct.pack_into('<' + kind, banks[base], at - base, value)

        gp = [rng.getrandbits(32) for _ in range(8)]
        alias, shifted = 96 <= i < 108, i >= 108
        sp = gp[4] = STACK + 0x800 + (i % 3 + 1 if shifted else 0)
        # Both records may share read-only storage. Either one colliding
        # with a stack write must observe the original instruction order.
        c = gp[3] = sp - 92 if alias and i & 1 else DATA + 0x400
        v = gp[6] = sp - 16 if alias and not i & 1 else c if 90 <= i < 96 else DATA + 0x200
        for at, address in ((0x4ecbd0, DATA + 0x1000), (0x52be5c, DATA + 0x1200)):
            put(at, address)
            put(address + 0x44, address + 0x100)
        for slot in (1, 2):
            put(DATA + 0x1308 + 160 * slot, slot)
            put(DATA + 0x1304 + 160 * slot, (0 if i % 7 == slot else 1) << 11)
            put(DATA + 0x1103 + 12 * slot, (i // slot) & 1, 'B')
        for at, value in ((0x46a130, 0.25), (0x4500b4, 16.), (0x56b170, 0.5)):
            put(at, value, 'f')
        for off in (0, 4, 8):
            put(c + 104 + off, 0., 'f')
            put(v + 28 + off, (0., 0.5, 1., 4., 5.)[i % 5] if off == 0 else 0., 'f')
            put(c + 92 + off, float(off == 0), 'f')
            put(v + 40 + off, float(off == 0 and i % 3 != 1), 'f')
        a, b = 0x93d80001, 0xc1900002
        x, y = 0x8f31, 0xfffe
        case = i % 16
        if case == 1:
            b, y = a, x
        if case == 2:
            a = 0xffffffff
        if i % 2:
            a, b = b, a
        if i % 3:
            x, y = y, x
        material, hierarchy = (-128, -1, 0, 127)[i % 4], (-32768, -1, 0, 32767)[(i // 4) % 4]
        put(v + 4, a)
        put(v + 16, b)
        put(v + 12, x, 'H')
        put(v + 24, y, 'H')
        put(v + 52, (material + 256 * (case in (5, 11))) & 0xffffffff)
        put(v + 56, 0x80 if case >= 9 else 0, 'B')
        put(v + 58, (hierarchy + (case in (4, 11))) & 0xffff, 'H')
        ca, cb = (b, a) if case % 3 else (a, b)
        cx, cy = (y, x) if case % 4 else (x, y)
        put(c + 36, ca ^ (0x10000 if case in (6, 10) else 0))
        put(c + 40, cb ^ (1 if case in (7, 11) else 0))
        put(c + 44, cx ^ int(case in (3, 12)), 'H')
        put(c + 46, cy ^ int(case in (13, 14)), 'H')
        put(c + 13, material, 'b')
        put(c + 14, 0x7f if case == 8 or case >= 10 else 0, 'B')
        put(c + 156, hierarchy, 'h')
        put(sp, 0x63000000)
        put(sp + 4, (i // 16) % 2)
        for prefix in ((True,) if alias or v == c else (True, False)):
            rows.append(dict(id=len(rows), name=f'key-{i}-{prefix}', entry=0x22def0, prefix=prefix,
                direct=i < 96, gp=gp, eflags=0x202 | (rng.getrandbits(12) & 0x8d5),
                xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in gp],
                before_fp=[(0x7f,0x27f,0x37f)[i % 3] | ((i & 3) << 10), ((i & 7) << 11) | (i & 63) | 0x4100,
                           0x1f80 | ((i & 3) << 13) | (i & 63) | (0x8040 if i & 4 else 0)],
                live_x87=[], matrix=(i // 16) % 2, source=struct.unpack_from('<I', banks[STACK], sp + 8 - STACK)[0],
                max_steps=600, strict_writes=True, **(dict(stop_before_entries=[0x22df49]) if prefix else {}),
                banks=[dict(address=p, before=data.hex()) for p,data in banks.items()]))
    result, proof = physical_original(image, rows, work, entries=tuple(CODE), regions=REGIONS,
        trace_calls=[dict(entry=pc, arguments=count, gp=True) for pc,count in
                     ((0x22e040,11),(0x22e000,4),(0x22e0d0,1))], capture_boundary_x87=True)
    total = 0
    for row, end in zip(rows, result['cases'], strict=True):
        stores, reads = end['writes'], end['reads']
        calls = [call['entry'] for call in end['calls']]
        prefix = row['prefix']
        pair, eligible = 0x22e000 in calls, 0x22e0d0 in calls
        words = end['calls'][0]['arguments']
        indexed = bool((words[7] & 255) and (words[8] & 255))
        if (not end['completed'] or end['id'] != row['id'] or end['boundary_x87']
                or calls != [0x22e040] + [0x22e000]*pair + [0x22e0d0]*eligible
                or prefix and end['stopped_at'] != 0x22df49
                or end['boundary_gp'][4] != row['gp'][4] + (-12 if prefix else 8)
                or len(stores) != 18 + 6*pair + 6*eligible
                or reads[-1]['instruction'] not in ((0x22e0c3,0x22e0ca) if prefix else (0x22dff1,0x22dff9))):
            raise ValueError(f'Incomplete original {row["name"]}')
        matched = bool(end['boundary_gp'][0] & 255) if prefix else any(r['instruction'] == 0x22df51 for r in reads)
        row.update(pair=pair, eligible=eligible, indexed=indexed, matched=matched, final_gp=end['boundary_gp'],
                   final_xmm=end['boundary_xmm'], final_fp=end['after_fp'], final_eflags=end['boundary_eflags'],
                   exit=reads[-1]['instruction'], stores=[[w[k] for k in
                   ('instruction', 'address', 'before', 'written')] for w in stores])
        total += len(stores)
    proof.update(ordered_stores=total, **{k:sum(row[k] for row in rows)
                 for k in ('pair','indexed','prefix','eligible','direct','matched')})
    return rows, proof


def moving_calls(live, world):
    if moving.install(live, live)[1] != ['2e5320']:
        raise ValueError('Missing selected moving-shape caller')
    original = convex.function(live, convex.NAME)
    prepared, _ = operands.group_literal_stack_pops(operands.INSTRUCTION.sub(r's.instruction_literal(\1);', original))
    if not convex.install(live, live.replace(original, prepared))[1]:
        raise ValueError('Missing selected convex caller')
    required = re.search(r'^static void dispatch\(WorldState &s,.*$', live, re.M)[0]
    if 'case 0x30cd00u:' in required or not required.endswith('default:s.required(site,target,tail);return;}}'):
        raise ValueError('Changed 30CD00 owner')
    mutations = []
    for anchor in (convex.CALL_SITE, 'dispatch(s,target,0x2f8e04u,false);'):
        if live.count(anchor) != 1:
            raise ValueError('Missing caller')
        changed = live.replace(anchor, '')
        try:
            convex.install(changed, changed.replace(original, prepared))
        except ValueError:
            mutations.append(anchor)
        else:
            raise ValueError('Changed parent admitted')
    branch = world.split('std::optional<native_frame_moving_shape_types::Scope<Impl>> moving_shape_types;')
    if len(branch) != 2:
        raise ValueError('Unexpected number of moving scopes')
    for marker in ('if(entry==0x2e5320u && !actual_store_observer && !observer_is_composed &&',
                   '!body_pose_publication_active && unobserved_render_root(a,2) &&',
                   '(a.gp[4]==stack-0x1200u || a.gp[4]==stack-0x2200u)',
                   'moving_shape_types.emplace(effect_frame_owner(),services(),*this,fp,a.gp[4]);'):
        if branch[1].split('#endif', 1)[0].count(marker) != 1:
            raise ValueError(f'Unexpected moving scope at {marker}')
    return mutations


def bindings(work):
    source = contacts.UNIT.read_text()
    installed, receipt = contacts.specialize.specialize(source)
    name = '2295f0'
    rules = contacts.rules
    owner = rules.OWNERS[name]
    caller, next_test = rules.body(installed, name), rules.body(installed, '2297d0')
    if (receipt['native_frame_owners'][owner.entry] != 'Native TU1.5 World ' + owner.description
            or caller.count(rules.bridge(name)) != 1 or next_test.count('.eligible()') != 1):
        raise ValueError('Expected selected World contact route')
    state = source[source.index('struct ObservedWorldState'):source.index('// END authenticated physics world')]
    sign = re.search(r'^std::uint32_t sign_extend\([^\n]+\n.*?\n}', source, re.M | re.S)[0]
    selector = re.search(r'^std::uint32_t selected\([^\n]+', source, re.M)[0]
    for pc, target in ((0x229740,0x22e040),(0x229649,0x22df49),(0x2297d0,0x22e0d0),(0x2296e8,0x22dfe8)):
        if selector.count(f'case 0x{pc:x}u:return 0x{target:x}u;') != 1:
            raise ValueError(f'Unexpected mapping at {pc:x}')
    prefix, suffix = rules.body(source, name).split('if(s.services.instruction){s.services.instruction('
                                                  'world_observation_pc(0x229649u,')
    prefix = prefix.replace('run_2295f0', 'original_prefix') + '\n}'
    if not prefix.endswith('dispatch(s,target,0x229644u,false);}\n\n}') or not suffix.startswith('0x22df49u'):
        raise ValueError('Changed 22DF44 dispatch')
    dispatch = re.search(r'^static void dispatch\(ObservedWorldState &s,.*$', source, re.M)[0]
    if not dispatch.endswith('s.required(site,target,tail);}') or 'selected(0x229740u,' in dispatch:
        raise ValueError('World contact predicate no longer uses a required owner')

    def reject(text, anchor):
        if text.count(anchor) != 1:
            raise ValueError(f'Missing operand {anchor}')
        return text.replace(anchor, '')
    rejected = ['selected(0x229740u,s.image)', 'selected(0x229649u,s.image)']
    for anchor in rejected:
        if rules.digest(reject(rules.body(source, name), anchor)) == owner.canonical:
            raise ValueError('Changed World route accepted')
    live = LIVE.read_text()
    bound, labels = misc.install(live, live, ['22e000','22e040'])
    if labels != ['22e000','22e040']:
        raise ValueError('Missing installed Live Support contact predicates')
    live_state = re.search(r'^struct LiveState : .*?^};', live, re.M | re.S)[0]
    owns = re.search(r'^bool source_physics_live_support_tu15_owns_entry\(.*$', live, re.M)[0]
    if (live.count(live_entry.ENTRY) != 1 or live_entry.public_digest(live) != live_entry.PUBLIC
            or owns.count('case 0x22e040u:') != 1):
        raise ValueError('Unexpected Live Support public dispatcher')
    lines = [state, sign, selector, 'void dispatch(ObservedWorldState &s,Word target,Word site,bool tail) {'
        'require(site==0x229644 && target==0x22e040 && !tail, "Unexpected child");'
        's.required(site,target,tail);}', prefix, next_test, caller]
    for child, at in (('22e000','22e010'), ('22e040','22e09a')):
        original = misc.body(live, child, complete_cfg=True)[0]
        anchor = f's.push(0x{at}u'
        if (not misc.admitted(live, child)
                or misc.admitted(live.replace(original, reject(original, anchor)), child)):
            raise ValueError(f'Changed predicate {child} accepted')
        rejected.append(anchor)
        ref = re.search(r'^void native_frame_misc_reference_'+child+r'\(WorldState &s\) \{.*?^\}',
                        bound, re.M | re.S)[0]
        lines.extend((ref, misc.body(bound, child, complete_cfg=True)[0]))
    # Retain the selected LiveState, FP scope and exception writeback
    # verbatim, excluding unrelated entries from the local test binary.
    public = re.search(r'^void source_run_physics_live_support_tu15\(.*?^}', live, re.M | re.S)[0]
    public = public.replace(live_entry.ENTRY, live_entry.NATIVE_ENTRY)
    public = public.replace('source_run_physics_live_support_tu15', 'selected_live', 1)
    public = re.sub(r'^case (?!0x22e040u:).*\n', '', public, flags=re.M)
    if public.count('case ') != 1 or 'case 0x22e040u:run_22e040(s);break;' not in public:
        raise ValueError('Missing public 22E040 branch')
    lines.extend((live_state, public))
    text = '\n'.join(lines)
    (work / 'contact_reference.inc').write_text(text)
    world = WORLD.read_text()
    route = world.split('if(source_physics_live_support_tu15_owns_entry(c.target)) {')[1].split('\n        }')[0]
    if route.count('source_run_physics_live_support_tu15(m,c.target,a,fp,services(),o);return;') != 1:
        raise ValueError('Unexpected required-owner route')
    for anchor in ('#include "physics/runtime/native_tu15_frame_contact_key_scope.hpp"',
                   'std::optional<native_frame_contact_key::Scope<Impl>> contact_key;',
                   'contact_key.emplace(frame,active,*this);'):
        if anchor not in world:
            raise ValueError(f'Unbound World contact owner {anchor}')
    nested = world.split('if(entry==0x304350u && image==SourcePhysicsContactImage::TitleUpdate15 &&')[1]
    nested = nested.split('source_run_physics_world_runtime_selected_observations(')[0]
    for anchor in ('!actual_store_observer && !physics_store_observer && !observer_is_composed',
                   '!native_collection_exchange::reference()', 'WorldRequiredOwner::matches(owner.required_owner,this)',
                   'if(collection && !node_rebuild_bypass && collection->stack==a.gp[4] &&',
                   'collection->receiver==a.gp[1] && !native_collection_exchange::reference_inputs()',
                   'route->module==physics_live_entries_tu15::Module::World',
                   'route->actual==collection->entry && route->canonical==0x300870u',
                   'collection_exchange->bind(*collection);', 'if(unobserved_render_root(a,2))',
                   'collection_key.emplace(effect_frame_owner(),owner,*this,*collection,a);'):
        if nested.count(anchor) != 1:
            raise ValueError(f'Unexpected collection owner {anchor}')
    if world.count('collection_key.emplace(') != 1:
        raise ValueError('Unexpected additional collection contact owner')
    rejected.extend(moving_calls(live, world))
    return dict(caller=owner.canonical, fixture=rules.digest(text), rejected_mutations=rejected)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--sanitizers', action='store_true')
    args = parser.parse_args()
    if sha(args.xbe) != PIN:
        raise ValueError('Expected unchanged original English TU1.5')
    inputs = [Path(__file__), TEST, TEST.with_name('native_tu15_motion_transfer_common.hpp'),
              WORLD, LIVE, contacts.UNIT, Path(contacts.rules.__file__), Path(contacts.specialize.__file__),
              ROOT / 'include/halo2/native_tu15_collection_inputs.hpp',
              ROOT / 'src/physics/native_tu15_world_integration_residuals.cpp',
              ROOT / 'src/physics/physics_live_entries_tu15.hpp', RUNTIME / 'native_tu15_collection_exchange.hpp',
              Path(convex.__file__), Path(moving.__file__), Path(operands.__file__),
              Path(misc.__file__), Path(actions.__file__), Path(live_entry.__file__), *STORAGE,
              ROOT / 'src/runtime/source_runtime_write_protection.inc',
              ROOT / 'include/halo2/source_runtime_write_protection.hpp',
              ROOT / 'tools/validate_native_tu15_prt_helpers.py',
              ROOT / 'tools/observe_native_campaign_ai_vector_math_tu15.cpp']
    inputs.extend(RUNTIME / f'native_tu15_{name}.hpp' for name in (
        'frame_moving_shape_types','frame_moving_shape_types_scope','convex_process_frame',
        'convex_process_prefix','moving_shape_frame','register_block','matrix_leaves',
        'frame_contact_key','frame_contact_key_scope','frame_world_contacts','frame_world_queries_boundary',
        'frame_tick','frame_inputs','required_owner_policy','motion_transfer_policy','contact_notifications',
        'observed_contact_frame','contact_properties_frame','update_common','update_service','update_event_service','live_support_fp_scope'))
    inputs.extend(RUNTIME / name for name in ('physics_step_internal.hpp','physics_contact_runtime_internal.hpp',
                                              'physics_world_runtime_internal.hpp'))

    def hashes():
        return {str(p.relative_to(ROOT)):sha(p) for p in inputs}

    report = dict(source_sha256=hashes(), xbe_sha256=PIN, sanitizers=args.sanitizers,
                  scope='TU1.5 22DEF0 caller and both real 22E040, 22E000 predicates under a controlled World.',
                  retained_large_artifacts=[], modes={})
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as directory:
        work = Path(directory)
        report['scratch'] = directory
        report['bindings'] = bindings(work)
        image = Xbe(args.xbe)
        report['parent_stack'] = moving_stack(image)
        rows, report['physical'] = physical(image, work)
        fixture, binary = work / 'cases.json', work / 'contact-key'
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
        for switch in ('', 'REFERENCE_FRAME_CONTACT_KEY', 'REFERENCE_FRAME_WORLD_CONTACTS',
                       'REFERENCE_UPDATE_COMMON', 'VERIFY_UPDATE_COMMON', 'REFERENCE_FRAME_WORLD_UPDATE',
                       'REFERENCE_SOURCE_CALL_WORD_STORES', 'REFERENCE_WRITE_DISPATCH',
                       'REFERENCE_SMALL_MEMORY_TRANSFERS', 'REFERENCE_FRAME_WORDS', 'REFERENCE_SCALAR_VECTOR_READS',
                       'CENSUS_NATIVE_BRIDGES', 'REFERENCE_NATIVE_FRAME_TICK', 'REFERENCE_INSTRUCTION_CALLBACKS',
                       'REFERENCE_LITERAL_INSTRUCTIONS', 'INSTRUCTION_CENSUS', 'REFERENCE_OBJECT_MOTION_TAIL',
                       'VERIFY_OBJECT_MOTION_TAIL', *MOVING_CONTROLS):
            muted = switch in MOVING_CONTROLS
            env = {**clean, 'HALO2_NATIVE_FRAME_TICK_STATS':'1'}
            if switch:
                env['HALO2_' + switch] = '1'
            run = subprocess.run([binary, fixture, 'no-moving' if muted else 'off' if switch else 'direct'], env=env, timeout=120,
                                 capture_output=True, text=True)
            if run.returncode:
                raise ValueError(f'{switch or "direct"}: {run.stderr[-2500:]}')
            result = json.loads(run.stdout)
            disabled = bool(switch and not muted)
            if bool(result['calls']) == disabled or ('Native frame contact key:' in run.stderr) == disabled:
                raise ValueError(f'Unmatched contact counters for {switch or "direct"}')
            if result['observed'] != report['physical']['ordered_stores']:
                raise ValueError('Wrong observed store count')
            expected = 0 if disabled else report['physical']['direct']
            # Two rows in one scan, plus the interrupted post-lookup caller.
            moving_expected = 0 if switch else expected + 3
            if (result['direct'] != 2 * expected + moving_expected or result['collection_direct'] != expected or
                    result['moving_direct'] != moving_expected or (switch and result['moving_calls'])):
                raise ValueError('Missing selected comparisons')
            report['modes'][switch or 'direct'] = result
        changed = [p for p,h in hashes().items() if h != report['source_sha256'][p]]
        if changed:
            raise ValueError(f'Contact inputs changed during comparison {changed}')
        print(report['modes']['direct'])
    report['passed'] = True
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
