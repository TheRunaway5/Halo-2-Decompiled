#!/usr/bin/env python3
"""Check both BD114 to Shadow 14D0E0 transfers against unmodified English Xbox TU1.5."""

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

import native_object_sphere_query_replacements as sphere
import native_tu15_dominant_axis_replacements as axis
from specialize_native_operands import specialize
from validate_native_node_rebuild_transfer_tu15 import PIN, Xbe, physical_original, sha

ROOT = Path(__file__).resolve().parents[1]
COMBAT = 'src/gameplay/units/source_combat_action_tu15_generated.cpp'
SCENE = 'src/rendering/renderer/source_scene_device_constructor_tu15_generated.cpp'
SHADOW = 'src/rendering/shadows/source_shadow_frame_tu15_generated.cpp'
SUPPORT = 'src/physics/physics_live_support_tu15_generated.cpp'
WORLD = 'src/physics/physics_live_world_tu15.cpp'
TEST = 'tests/native_tu15_sphere_flood_transfer_tests.cpp'
RUNTIME = ('src/runtime/source_runtime_memory.cpp', 'src/runtime/source_runtime_snapshot_bytes.cpp',
           'src/assets/cache_file_snapshot.cpp')
SOURCES = (COMBAT, SCENE, SHADOW, SUPPORT, WORLD, TEST, *RUNTIME, 'tests/native_tu15_motion_transfer_common.hpp',
           'tools/native_device_update_replacements.py', 'tools/native_frame_scene_callbacks.py',
           'src/gameplay/multiplayer/native_tu15_frame_player_sphere.hpp',
           'include/halo2/source_runtime_memory.hpp', 'include/halo2/source_combat_action_tu15.hpp',
           'include/halo2/source_scene_device_constructor_tu15.hpp', 'include/halo2/source_shadow_frame_tu15.hpp',
           'src/physics/runtime/native_tu15_device_update.hpp', 'src/physics/runtime/native_tu15_device_update_systems.hpp',
           'src/physics/runtime/native_tu15_object_tick.hpp',
           'src/runtime/source_runtime_write_protection.inc', 'include/halo2/source_runtime_write_protection.hpp',
           'include/halo2/physics_contact_runtime.hpp', 'tools/validate_native_sphere_flood_transfer_tu15.py',
           'tools/validate_native_tu15_prt_helpers.py', 'tools/specialize_native_operands.py',
           'tools/native_object_sphere_query_replacements.py', 'tools/native_bsp_cluster_replacements.py',
           'tools/native_tu15_dominant_axis_replacements.py', 'tools/native_bsp_contact_visit_replacements.py',
           'src/physics/runtime/native_tu15_dominant_axis.hpp', 'src/physics/runtime/native_tu15_raw_x87_scope.hpp',
           'src/physics/runtime/physics_solver_internal.hpp', 'src/physics/runtime/physics_step_internal.hpp',
           'tools/observe_native_campaign_ai_vector_math_tu15.cpp',
           *(f'src/physics/runtime/{p}.hpp' for p in ('native_tu15_object_sphere_query',
             'native_tu15_bsp_cluster_flood', 'native_tu15_sphere_flood_transfer',
             'native_tu15_sphere_flood_transfer_kernel', 'native_tu15_portal_predicate_leaves',
             'native_tu15_matrix_leaves', 'native_tu15_frame_effect_update_state', 'native_tu15_required_owner_policy',
             'physics_contact_runtime_internal', 'physics_world_runtime_internal')))
PAGES = (0x44a000, 0x46a000, 0x4ea000, 0x4ec000, 0x4f3000, 0x600ef000, 0x61000000, 0x61001000)
SP = 0x600eff00
FLOOD = SP - 0x448
STATS = 'HALO2_NATIVE_FRAME_TICK_STATS'


def cases(image, count):
    randoms = random.Random(0xbd114)
    word = lambda: randoms.getrandbits(32)
    bsp = 0x61000000
    clusters, portals, links = bsp + 0x100, bsp + 0x500, bsp + 0x800
    collision, planes, vertices = bsp + 0x900, bsp + 0xa00, bsp + 0xc00
    location, center, output = bsp + 0x1000, bsp + 0x1020, bsp + 0x1100
    for n in range(count):
        pages = {p: bytearray(4096) for p in PAGES}
        pages[SP & ~4095] = bytearray(randoms.randbytes(4096))

        def put(at, value, width=4):
            offset = at & 4095
            pages[at - offset][offset:offset + width] = value.to_bytes(width, 'little')

        def real(at, number):
            put(at, struct.unpack('<I', struct.pack('<f', number))[0])

        # TU1.5's real coordinate-axis selectors and COMISS threshold.
        for at, size in ((0x44ac8c, 36), (0x46a0e8, 4)):
            put(at, int.from_bytes(image.read(at, size), 'little'), size)
        stamp = 0xffffffff if n % 13 == 10 else word()
        put(0x4f3ce4, stamp)
        put(0x4f3ce1, 0xf0, 1)
        put(0x4eabcc, word())
        put(0x4ecc18, bsp)
        put(0x4ecc0c, collision)
        put(bsp + 0x18, collision)
        put(bsp + 0x60, portals)
        put(bsp + 0xa0, clusters)
        put(collision + 12, planes)
        total = 2 + n % 4
        start = 0 if n < 4 else n // 2 % total
        put(location + 4, start, 2)
        for i in range(total):
            # Ring, back edge and self edge. Vary the plane threshold and
            # initial stamps to cover rejected predicates and pruned edges.
            node = clusters + i * 0xb0
            put(node + 0x8c, 0 if n % 12 == 7 else 3)
            put(node + 0x90, links + i * 16)
            if n % 7 == 6 and i == total - 1:
                put(0x4f3ce8 + i * 4, (stamp + 1) & 0xffffffff)
            for j, neighbor in enumerate(((i + 1) % total, (i - 1) % total, i)):
                edge = i * 3 + j
                put(links + i * 16 + j * 2, edge, 2)
                portal = portals + edge * 36
                put(portal, neighbor if j else i, 2)
                put(portal + 2, i if j else neighbor, 2)
                put(portal + 4, edge)
                real(portal + 20, 2)
                put(portal + 28, 0 if n % 11 == 10 else 4)
                put(portal + 32, vertices + edge * 64)
                real(planes + edge * 16, 1)
                real(planes + edge * 16 + 12, 3 if n % 6 == 5 and not j else 0)
                for v in range(4):
                    real(vertices + edge * 64 + v * 12 + 4, -.5 if v < 2 else .5)
                    real(vertices + edge * 64 + v * 12 + 8, -.5 if v in (0, 3) else .5)
        # Distinct lists share handles so the post-flood dedupe and output
        # use the actual cluster words produced by the recursive predicate.
        for k, address in enumerate((0x4eabb0, 0x4eaba4)):
            table = bsp + 0x1200 + 0x300 * k
            put(address, table)
            put(address + 4, table + 0x80)
            put(table + 0x80 + 0x24, 0x20)
            put(table + 0x80 + 0x44, table + 0x100)
            for i in range(total):
                put(table + i * 4, i)
                record = table + 0x100 + i * 0x20
                put(record + 4, 0x5a460000 + i)
                put(record + 8, 0xffffffff)
                put(record + 12, i, 1)
                real(record + 16, 3 if k and n % 4 == 2 else 0)
                real(record + 28, .25)
        args = (n % 4, 0 if n % 3 else 0xffffffff, location, center, 0x3f800000, output, n % 8 + 1)
        for i, value in enumerate((0x63000000, *args)):
            put(SP + i * 4, value)
        gp = [word() for _ in range(8)]
        gp[4] = SP
        yield dict(id=n, name=f'sphere-flood-{n}', entry=0xbd080, gp=gp, eflags=0x202 | (word() & 0x8d5),
                   xmm=[[word() for _ in range(4)] for _ in range(8)],
                   before_fp=[(0x7f, 0x27f, 0x37f)[n % 3] | ((n % 4) << 10),
                              0x4100 | ((n % 8) << 11),
                              0x1f80 | (((n >> 2) % 4) << 13) | (n & 63) | (0x8040 if n & 16 else 0)],
                   live_x87=[], matrix=args[0], source=args[1], stack_arguments=list(args[2:]), max_steps=30000,
                   banks=[dict(address=p, before=page.hex()) for p, page in pages.items()])


def machine_cases(image, count):
    for row in cases(image, count):
        # Live continuation just before the first PUSH at 117CBE. Reserve
        # the original door's return and handle above C8 and its four saves.
        p = next(b for b in row['banks'] if b['address'] == (SP & ~4095))
        stack = bytearray.fromhex(p['before'])
        struct.pack_into('<II', stack, (SP & 4095) + 0xf8, 0x10dd5d, 0x55000003)
        p['before'] = stack.hex()
        row['gp'][4:6] = [SP + 32, 0x61000ff0]
        row['xmm'][0][0] = 0x3f800000
        slots = struct.unpack_from('<3I', stack, (SP & 4095) + 32)
        row.update(id=row['id'] + count, name='machine-' + row['name'], machine=True, entry=0x117cbe,
                   return_pc=slots[0], matrix=slots[1], source=slots[2], stack_arguments=[],
                   stop_before_entries=[0x117ce4])
        yield row


def physical(image, work, count=64):
    rows = [*cases(image, count), *machine_cases(image, count)]
    entries = (0x1179c0, 0xbd080, 0xba970, 0xbaa40, 0x14d0e0, 0x14cea0, 0x123210, 0x243450)
    result, proof = physical_original(image, rows, work, entries=entries,
        regions=tuple((p, 4096) for p in PAGES),
        trace_calls=[dict(entry=p, arguments=k, gp=True, xmm=True) for p, k in ((0x14d0e0, 5), (0x14cea0, 1))],
        trace_extended=True, capture_boundary_x87=True)
    visits = predicates = stores = 0
    fields = set()
    for row, end in zip(rows, result['cases'], strict=True):
        if (row['id'] != end['id'] or not end['completed'] or not end['live_x87_unchanged']
                or end['boundary_gp'][4] != SP + 32 or end['calls'][0]['entry'] != 0x14d0e0):
            raise ValueError(f'Original sphere did not complete {row["name"]}')
        if row.get('machine') and end.get('stopped_at') != 0x117ce4:
            raise ValueError('Machine did not resume at 117CE4')
        call = end['calls'][0]
        if (call['gp'][4] != FLOOD or call['arguments'] !=
                [call['gp'][0], call['gp'][7], call['gp'][2], 512, FLOOD + 72]):
            raise ValueError('Unexpected original BD114 frame')
        writes = [[w['instruction'], w['address'], w['before'], w['written']] for w in end['writes']]
        if row.get('machine') and [w[0] for w in writes[:9]] != [
                0x117cbe, 0x117cc0, 0x117cd1, 0x117cd2, 0x117cd6, 0x117cda, 0x117cdb, 0x117cdd, 0x117cdf]:
            raise ValueError('Unexpected original machine frame')
        begin = next(i for i, w in enumerate(writes) if w[0] == 0xbd104)
        if [w[0] for w in writes[begin:begin + 7]] != [0xbd104, 0xbd105, 0xbd10a, 0xbd10b, 0xbd10c, 0xbd10d, 0xbd114]:
            raise ValueError('Unexpected original sphere stores')
        fields.update((r['instruction'], r['address'] - FLOOD, r['bytes']) for r in end['reads']
                      if 0x14d0e0 <= r['instruction'] <= 0x14d1f6 and 4 <= r['address'] - FLOOD < 24)
        visits += sum(c['entry'] == 0x14d0e0 for c in end['calls'])
        predicates += sum(c['entry'] == 0x14cea0 for c in end['calls'])
        stores += len(writes)
        row.update(final_gp=end['boundary_gp'], final_eflags=end['boundary_eflags'],
                   final_xmm=end['boundary_xmm'], final_fp=end['after_fp'], writes=writes, root=call)
    proof.update(scope='BD080 and 117CBE to 117CE4 through BD080, BA970, BAA40, 14D0E0, 14CEA0, 123210 and 243450',
                 combat=count, machine=count,
                 floods=visits, predicates=predicates, ordered_stores=stores, argument_reads=sorted(fields),
                 case_sha256=hashlib.sha256(json.dumps(rows, sort_keys=True).encode()).hexdigest())
    return rows, proof


def extract(prepared, name, entry, dependencies, work):
    # Keep the generated private state, complete entry and child bodies and
    # public FP/exception wrapper. Remove only unrelated switch targets.
    headers = ['physics/runtime/physics_world_runtime_internal.hpp',
               'physics/runtime/native_tu15_frame_effect_update_state.hpp',
               'physics/runtime/native_tu15_normalize_vector_bridge.hpp',
               'physics/runtime/native_tu15_device_update.hpp',
               'physics/runtime/native_tu15_object_sphere_query.hpp',
               'physics/runtime/native_tu15_bsp_cluster_flood.hpp',
               'physics/runtime/native_tu15_portal_predicate_leaves.hpp',
               f'halo2/source_{name}_tu15.hpp']
    if name == 'shadow_frame':
        headers.append('physics/runtime/native_tu15_dominant_axis.hpp')
    fragments = [*(f'#include "{p}"' for p in headers),
                 'namespace halo2 { namespace { using namespace physics_world_runtime_detail;',
                 re.search(r'struct LiveState : .*?using WorldState=LiveState;', prepared, re.S)[0],
                 re.search(r'std::uint32_t native_single_spill\(.*?\n\}', prepared, re.S)[0],
                 re.search(r'std::uint32_t sign_extend\(.*?\n\}', prepared, re.S)[0]]
    if name in ('combat_action', 'scene_device_constructor'):
        dispatch = re.search(r'^static void dispatch\(WorldState .*', prepared, re.M)[0]
        expected = sphere.COMBAT_LITERAL if name == 'combat_action' else sphere.SCENE_LITERAL
        if (hashlib.sha256(dispatch.encode()).hexdigest() != expected[0]
                or 'target==0x14d0e0u' in dispatch or 'target==0xba970u' in dispatch):
            raise RuntimeError(f'{name} no longer dispatches BD114 and BD1A9 to the required owner')
        fragments.append(dispatch.split('{', 1)[0] + '{' + dispatch[dispatch.rindex('s.required('):])
    for key in (*dependencies, entry):
        fragments.append(sphere.body(prepared, key)[0])
    if name == 'scene_device_constructor':
        # Start and stop at the same boundaries as the original. Keep the
        # real adapter, private state and actual query lambda from 1179C0.
        machine = sphere.body(prepared, '1179c0')[0]
        query = '[](auto &v){run_bd080(v);}'
        if (machine.count(query) != 1 or 's.push(0x117cdfu,0x117ce4u);run_bd080(s);' not in machine or
                'native_device_update_detail::bridge_1179c0' not in machine):
            raise ValueError('Machine BD080 dispatch changed')
        fragments.append('''}
void probe_machine_query(M &m, SourcePhysicsContactRuntimeAbi &abi, FP fp,
                         const SourcePhysicsContactRuntimeServices &services, const O &observe) {
    FpScope scope(fp);LiveState s{m,observe,services,SourcePhysicsContactImage::TitleUpdate15};s.load(abi);
    try {
        auto invoke=''' + query + ''';
        struct Children {decltype(invoke) query;} children{invoke};
        native_device_update_detail::MachineBoundary<LiveState,Children> frame(s,services.instruction_cursor.position,
                                                                             nullptr,children);
        frame.load();
        decltype(frame)::Kept kept{};
        frame.take(kept,frame.turned);
        const auto count=frame.query_units(kept,native_device_update_detail::lane0(s.xmm[0]));
        if(count!=(s.gp[0]&0xffffu))throw std::runtime_error("Machine lost the sphere count");
    } catch(...) {abi=s.save();throw;}
    abi=s.save();
}
namespace {''')
    public = re.search(f'void source_run_{name}_tu15' + r'\(M &m,.*?\n\}', prepared, re.S)[0]
    branch = f'case 0x{entry}u:run_{entry}(s);break;'
    if public.count(branch) != 1:
        raise ValueError(f'{name} missing {branch}')
    fragments.extend(('}', public[:public.index('\ncase ')] + '\n' + branch + '\n'
                      + public[public.index('        default:throw'):], '}'))
    path = work / f'{name}.cpp'
    path.write_text('\n'.join(fragments) + '\n')
    return path


def prepare(work):
    generated, proof = [], {}
    for unit, name, key, children in ((COMBAT, 'combat_action', 'bd080', ('baa40',)),
                                      (SCENE, 'scene_device_constructor', 'bd080', ('baa40',)),
                                      (SHADOW, 'shadow_frame', '14d0e0', ('123210', '243450', '14cea0'))):
        raw = (ROOT / unit).read_text()
        prepared, receipt = specialize(raw)
        second, second_receipt = specialize(raw)
        if unit == SHADOW:
            # Match the final CLI owner even when the checked predicate calls
            # 123210. The installer pins the complete original and its routes.
            prepared, receipt['native_dominant_axis_entries'] = axis.install(
                raw, prepared, axis.SHADOW_FRAME, literal=True)
            second, second_receipt['native_dominant_axis_entries'] = axis.install(
                raw, second, axis.SHADOW_FRAME, literal=True)
            if sphere.body(prepared, '123210')[0] != (
                    'static void run_123210(WorldState &s) {\n'
                    '    halo2::native_tu15_dominant_axis::select<true, 0x123210u>(s);\n}'):
                raise ValueError('Shadow dominant-axis owner changed')
            receipt['specialized_sha256'] = hashlib.sha256(prepared.encode()).hexdigest()
            second_receipt['specialized_sha256'] = hashlib.sha256(second.encode()).hexdigest()
        if second != prepared or receipt != second_receipt:
            raise RuntimeError(f'{unit} preparations disagree')
        path = extract(prepared, name, key, children, work)
        generated.append(path)
        info = dict(preparations=2, installed_sha256=hashlib.sha256(prepared.encode()).hexdigest(),
                    extracted_sha256=sha(path),
                    receipt_sha256=hashlib.sha256(json.dumps(receipt, sort_keys=True).encode()).hexdigest())
        proof[name] = info
        if unit in (COMBAT, SCENE):
            owner = 'combat' if unit == COMBAT else 'machine'
            _, canonical, literal = sphere.OWNERS[owner]
            prefix = sphere.prefix('dispatch', owner)
            plain = prepared.replace(prefix, '', 1)
            if (prepared.count(prefix) != 1 or sphere.owner_pin(plain, owner) != literal or
                    sphere.install(raw, plain) != (prepared, ['bd080']) or
                    sphere.install(raw, prepared) != (prepared, [])):
                raise RuntimeError(f'Prepared {name} transfer missing, duplicated or changed')
            failures = 0
            foreign = 'machine' if owner == 'combat' else 'combat'
            foreign_marker = sphere.OWNERS[foreign][0]
            switched = plain.replace(sphere.OWNERS[owner][0], foreign_marker, 1)
            if switched == plain or sphere.install(raw, switched) != (switched, []):
                raise ValueError(f'{name} binding accepted a different entry owner')
            failures += 1
            for variant in (raw, plain):
                for before, after in (('0xbd114u', '0xbd115u'), ('0x14d0e0u', '0x14d0e1u'),
                                      ('0xbd119u', '0xbd11au'), ('0x4f3ce1u', '0x4f3ce2u'),
                                      ('0x200u', '0x201u'), ('s.required(site,target,tail);',
                                                               's.required(site,target,true);')):
                    block = (sphere.body(variant, 'bd080')[0] if 'required' not in before else
                             re.search(r'^static void dispatch\(WorldState .*', variant, re.M)[0])
                    changed = variant.replace(block, block.replace(before, after, 1), 1)
                    a, b = (changed, plain) if variant is raw else (raw, changed)
                    if variant == changed or sphere.install(a, b) != (b, []):
                        raise ValueError(f'{name} binding accepted a change to {before}')
                    failures += 1
            info.update(rejected=failures, canonical=canonical, literal=literal)
        else:
            # Shadow must still enter the same genuine child closure.
            info['native_dominant_axis_entries'] = receipt['native_dominant_axis_entries']
            for source, digest in (
                    (raw, '6740eb8ffbecbe5578cc8c38df3bfed827f71ffc9bf9a96d2d7595dee8475173'),
                    (prepared, '38507f7cb4f085e9f3ad4127dc6a5b5c7586b866c14b2e2a0546f5a016f22ac2')):
                if hashlib.sha256(sphere.body(source, key)[0].encode()).hexdigest() != digest:
                    raise ValueError('Shadow 14D0E0 binding changed')
            if 'native_tu15_leaves::kernel_14cea0' not in sphere.body(prepared, '14cea0')[0]:
                raise ValueError('Prepared Shadow predicate missing')
    support = (ROOT / SUPPORT).read_text()
    (work / 'sphere_list.inc').write_text(sphere.body(support, 'ba970')[0] + '\n')
    world = (ROOT / WORLD).read_text()
    block = world[world.index('if(source_combat_action_tu15_owns_entry(c.target))'):]
    fragment = re.search(r'            std::optional<native_frame_sphere_flood::Scope> sphere;.*?'
                         r'sphere.emplace\(effect_frame_owner\(\),services\(\),this,valid_frame_transfer,fp\);',
                         block, re.S)[0]
    (work / 'sphere_world.inc').write_text(fragment + '\n')
    block = world[world.index('if(source_scene_device_constructor_tu15_owns_entry(c.target))'):]
    fragment = re.search(r'            std::optional<native_frame_sphere_flood::Scope> machine_query;.*?'
                         r'native_frame_sphere_flood::Caller::machine,a.gp\[4\]\);', block, re.S)[0]
    (work / 'sphere_machine.inc').write_text(fragment + '\n')
    return generated, proof


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--sanitizers', action='store_true')
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    if not os.environ.get('HALO2_TEST_SCRATCH'):
        parser.error('Run through tools/run_test.py')
    if sha(args.xbe) != PIN:
        raise ValueError('Expected the English Xbox TU1.5 executable')
    controls = (('FRAME_SPHERE_FLOOD', 'ordinary'), ('', 'direct'), ('NATIVE_FRAME_TICK', 'off'),
                ('OBJECT_SPHERE_QUERY', 'off'), ('BSP_CLUSTER_FLOOD', 'off'), ('MATRIX_LEAVES', 'off'),
                ('SOURCE_CALL_WORD_STORES', 'off'), ('INSTRUCTION_CALLBACKS', 'off'),
                ('LITERAL_INSTRUCTIONS', 'off'), ('SMALL_MEMORY_TRANSFERS', 'off'),
                ('DEVICE_UPDATE', 'device'), ('VERIFY_DEVICE_UPDATE', 'device'))
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as tmp:
        work = Path(tmp)
        report = dict(source_sha256={p: sha(ROOT / p) for p in SOURCES}, scratch=tmp, xbe_sha256=PIN,
                      sanitizers=args.sanitizers, retained_large_artifacts=[], modes={})
        units, report['preparation'] = prepare(work)
        rows, report['physical'] = physical(Xbe(args.xbe), work)
        fields = [(0x14d0e8, 4, 2), (0x14d102, 16, 4), (0x14d10e, 20, 4), (0x14d15b, 4, 2),
                  (0x14d198, 12, 4), (0x14d1a1, 8, 4), (0x14d1ae, 12, 4), (0x14d1b2, 8, 4),
                  (0x14d1c0, 20, 4), (0x14d1d2, 16, 4), (0x14d1ec, 20, 2)]
        if report['physical']['argument_reads'] != fields:
            raise RuntimeError('Guest input and feedback reads changed')
        fixture, binary = work / 'cases.json', work / 'check'
        fixture.write_text(json.dumps(rows))
        command = [args.compiler, '-std=c++20', '-DHALO2_NATIVE_FRAME_TICK=1', '-DNDEBUG',
                   '-O1' if args.sanitizers else '-O3', '-fno-fast-math', '-frounding-math', '-ffp-contract=off',
                   '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-pthread',
                   '-I' + str(ROOT / 'include'), '-I' + str(ROOT / 'src'), '-I' + tmp,
                   *(str(ROOT / p) for p in (TEST, *RUNTIME)), *map(str, units), '-o', str(binary)]
        if args.sanitizers:
            command.extend(('-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer'))
        report['compiler_command'] = command
        subprocess.run(command, check=True, timeout=720)
        reference = work / 'original.bin'
        direct = work / 'direct.bin'
        clean = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_') or k == 'HALO2_TEST_SCRATCH'}
        for switch, mode in controls:
            key = ('HALO2_' if switch.startswith('VERIFY_') else 'HALO2_REFERENCE_') + switch if switch else ''
            path = reference if mode == 'ordinary' else direct
            run = subprocess.run([binary, fixture, mode, path], timeout=180, capture_output=True, text=True,
                                 env={**clean, STATS: '1', **({key: '1'} if key else {})})
            if run.returncode:
                raise RuntimeError(f"{key or 'direct'} failed\n{run.stdout}\n{run.stderr}")
            if mode == 'direct' and (not direct.stat().st_size or direct.read_bytes() != reference.read_bytes()):
                raise RuntimeError('Direct and ordinary sphere observations differ')
            report['modes'][key or 'direct'] = dict(counts=json.loads(run.stdout), stats=run.stderr.splitlines(),
                                                   outcomes_sha256=sha(path))
            print(switch or 'direct', run.stdout.strip(), flush=True)
        changed = [path for path, digest in report['source_sha256'].items() if sha(ROOT / path) != digest]
        if changed:
            raise RuntimeError(f'Sources changed during sphere handoff validation: {changed}')
    if args.report:
        args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
