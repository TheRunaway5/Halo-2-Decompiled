#!/usr/bin/env python3
"""Check the TU1.5 1D7224 component acceleration through 1D723A and return to 1D723F."""
import argparse
import json
import os
from pathlib import Path
import random
import re
import shlex
import struct
import subprocess
import sys
import tempfile

import native_body_updates_tu15 as updates
import native_frame_misc_replacements as misc
import native_frame_scene_callbacks as callbacks
import native_object_component_tick_replacements as component_tick
import native_phantom_island_replacements as islands
import native_world_update_queries_replacements as queries
import specialize_native_operands as operands
from validate_native_frame_audio_root_tu15 import DATA, STACK, Xbe, PIN, ROOT, STORAGE, WORLD, LIVE, RUNTIME, physical_original, sha
from validate_native_frame_motion_vector_tu15 import SCENE, FORCE, selected, visits

TEST = ROOT / 'tests/native_tu15_frame_acceleration_tests.cpp'
TICK = RUNTIME / 'native_tu15_object_component_tick.hpp'
REGIONS = ((DATA, 4096), (STACK, 4096), (0x474000, 4096))
SITES = (0x1d7224, 0x1d92c0, 0x1d9080, 0x315c90, 0x3239f0, 0x323a00, 0x315cb0)
STORES = (0x1d723a, 0x1d92c3, 0x1d92c7, 0x1d9335, 0x1d933a, 0x1d9340, 0x1d9346, 0x1d934c, 0x1d9080,
          0x1d9095, 0x1d90a5, 0x1d90b0, 0x1d90bf, 0x1d90c8, 0x1d90cb, 0x1d90d1, 0x315ca8, 0x1d90f2,
          0x1d90f3, 0x3239f7, 0x3239f7)
STOPS = (0x1d723a, 0x1d92c0, 0x1d92c3, 0x1d92c7, 0x1d92c8, 0x1d92ce, 0x1d92d2, 0x1d92d9, 0x1d92dc, 0x1d92e1,
         0x1d92e6, 0x1d931b, 0x1d9323, 0x1d932c, 0x1d9335, 0x1d933a, 0x1d9340, 0x1d9346, 0x1d934c, 0x1d9080,
         0x1d9089, 0x1d908c, 0x1d9095, 0x1d9096, 0x1d909a, 0x1d90a1, 0x1d90a5, 0x1d90ab, 0x1d90b0, 0x1d90b6,
         0x1d90bf, 0x1d90c8, 0x1d90cb, 0x1d90d1, 0x315c90, 0x315ca1, 0x315ca4, 0x315ca8, 0x315caa, 0x1d90d6,
         0x1d90e9, 0x1d90ec, 0x1d90f2, 0x1d90f3, 0x3239f0, 0x3239f4, 0x3239f7, 0x3239fb, 0x1d90f6, 0x1d90f9,
         0x1d90fa, 0x1d9351, 0x1d9352, 0x1d9356)
CONTROLS = (
    'REFERENCE_FRAME_ACCELERATION', 'REFERENCE_FRAME_MOTION_VECTOR', 'REFERENCE_FRAME_BODY_SNAPSHOT',
    'REFERENCE_BODY_UPDATES', 'REFERENCE_PHANTOM_ISLAND', 'LIVE_DISPATCH_STATS',
    'REFERENCE_BODY_PLACE_2E58F0', 'REFERENCE_DIRECT_WRITE_FUSION', 'REFERENCE_EMPTY_FP_TRANSFER',
    'REFERENCE_FRAME_WORDS', 'REFERENCE_INSTRUCTION_CALLBACKS', 'REFERENCE_ITEM_LIGHT_AIM',
    'REFERENCE_ITEM_LIGHT_PLACE', 'REFERENCE_LITERAL_INSTRUCTIONS', 'REFERENCE_NATIVE_FRAME_TICK',
    'REFERENCE_OBJECT_COMPONENT_TICK', 'REFERENCE_OBJECT_MOTION_TAIL', 'REFERENCE_OBJECT_TICK',
    'REFERENCE_PHANTOM_REMAP', 'REFERENCE_PHYSICS_WORLD_LEAVES', 'REFERENCE_SCALAR_STACK_POPS',
    'REFERENCE_SCALAR_VECTOR_READS', 'REFERENCE_SCOPED_ACCESS', 'REFERENCE_SMALL_MEMORY_TRANSFERS',
    'REFERENCE_SOURCE_CALL_WORD_STORES', 'REFERENCE_VEHICLE_CONTACT_UPDATES', 'REFERENCE_WARM_SCALAR_STORE',
    'REFERENCE_WRITE_DISPATCH', 'CENSUS_NATIVE_BRIDGES', 'INSTRUCTION_CENSUS', 'VERIFY_ITEM_LIGHT_AIM',
    'VERIFY_ITEM_LIGHT_PLACE', 'VERIFY_OBJECT_MOTION_TAIL', 'VERIFY_OBJECT_TICK', 'VERIFY_PHYSICS_WORLD_LEAVES')
INDEPENDENT = ('REFERENCE_FRAME_MOTION_ANGLE', 'REFERENCE_FRAME_MOTION_CENTER', 'REFERENCE_TINY_LEAVES', 'VERIFY_TINY_LEAVES')


def bindings(work):
    """Use the original component caller and authenticated selected SceneDevice and Phantom children."""
    gate, world, scene = visits.GATE.read_text(), WORLD.read_text(), SCENE.read_text()
    live = LIVE.read_text()
    for key, path in (('frame_tick', LIVE), ('frame_scene', SCENE), ('frame_force', FORCE),
                      ('pair_world', visits.WORLD), ('wheel_entries', visits.ENTRIES), ('wheel_phantom', visits.PHANTOM)):
        if f'{key}_hash STREQUAL "{sha(path)}"' not in gate:
            raise ValueError(f'Changed World binding for {path}')
    owners = re.search(r'^bool source_scene_device_constructor_tu15_owns_entry\(.*$', scene, re.M)[0]
    route = r'^static void dispatch\(.*\)\{.*$'
    caller = re.search(route, live, re.M)[0]
    setters = selected(scene, re.search(route, scene, re.M)[0])
    if ('s.required(site,target,tail);' not in caller or 'case 0x1d92c0u:' in caller or
            's.required(site,target,tail);' not in setters or 'target==0x3239f0u' in setters or
            'target==0x323a00u' in setters):
        raise ValueError('1D723A or 1D90F3 no longer uses the World required owner')
    # Scene takes precedence over the duplicate 1D92C0 in the Phantom table.
    if ('case 0x1d92c0u:' not in owners or 'case 0x3239f0u:' in owners or
            world.index('if(source_scene_device_constructor_tu15_owns_entry(c.target))') > world.index('case Module::Phantom:') or
            'COMPILE_DEFINITIONS HALO2_NATIVE_FRAME_MOTION_VECTOR=1' not in gate or
            'body_snapshot.emplace(frame,active,*this);' not in world or
            'motion_vectors.emplace(frame,active,*this,fp);' not in world or
            '{0x3239f0u,0x3239f0u,Module::Phantom}' not in visits.ENTRIES.read_text()):
        raise ValueError('Changed owner or activation for 1D723A')
    # Bind the selected owner with its native entries and their literal fallbacks.
    prepared = callbacks.scene_allocation_observations(scene)
    parts = [prepared[prepared.index('struct LiveState :'):prepared.index('using WorldState=LiveState;') + len('using WorldState=LiveState;')],
             'void dispatch(WorldState &s,Word target,Word site,bool tail){s.required(site,target,tail);}']
    for entry in ('3165d0', '316d40'):
        parts.append(f'void run_{entry}(WorldState &){{throw std::runtime_error("Unexpected wake {entry}");}}')
    found = misc.body(scene, '1d9080')
    if not found or not misc.admitted(scene, '1d9080'):
        raise ValueError('Unrecognized SceneDevice 1D9080')

    def prepare(body):
        # The selected SceneDevice uses the literal instruction cursor. Its
        # verify replay stays callback-based and is installed separately.
        return operands.INSTRUCTION.sub(r's.instruction_literal(\1);', selected(scene, body))

    parts.append(selected(scene, misc.reference('1d9080', found)))
    for entry, module in (('315c90', islands), ('315cb0', queries), ('1d92c0', updates)):
        installed, entries = module.install(scene, scene)
        if entry not in entries:
            raise ValueError(f'Missing SceneDevice binding for {entry}')
        if entry == '1d92c0':
            parts.append(prepare(found[0]).replace('{\n', '{' + misc.prefix('1d9080', found) + '\n', 1))
        parts.append(prepare(updates.body(installed, entry)[0]))
    force = FORCE.read_text()
    for entry in ('3239f0', '323a00'):
        parts.append(re.search(r'^void run_' + entry + r'\(MathState &s\) \{.*?^}', force, re.M | re.S)[0])
    child = work / 'velocity_scene.inc'
    child.write_text('\n'.join(parts) + '\n')

    if 'native_object_component_tick::bridge(s, dispatch, run_fa430)' not in component_tick.replace_object_component_tick(live):
        raise ValueError('Missing LiveSupport object component tick')
    tick = TICK.read_text()
    caller = tick[tick.index('        at(0x1d7222u);'):tick.index('\n    }\n    bool advance_body()')]
    if caller.count('native_frame_body_snapshot::accelerate(') != 1 or caller.count('call(0x1d723au,0x1d723fu,0x1d92c0u);') != 1:
        raise ValueError('Missing component transfer')
    # Expose only this range in a copy of the real component Frame. The test
    # records the admission result before the original fallback can run.
    entry = '    void update() {'
    method = '    template<class Attempt> void acceleration_slice(Attempt attempt) {\n'
    if tick.count(entry) != 1:
        raise ValueError('Missing component frame entry')
    parent = work / 'velocity_tick.inc'
    parent.write_text(tick.replace(entry, method + caller.replace('native_frame_body_snapshot::accelerate(', 'attempt(')
                                   + '\n    }\n' + entry))
    return {child.name: sha(child), parent.name: sha(parent)}


def cases(image, work):
    if image.read(0x1d723a, 5) != b'\xe8' + struct.pack('<i', 0x1d92c0 - 0x1d723f):
        raise ValueError('Wrong TU1.5 acceleration target')
    rng = random.Random(0x1d723a)
    rows = []
    values = ((0x3f800000, 0x40000000), (0x80000000, 0), (0x7fc01234, 0xffc0cba9), (0x7f800042, 0x7f800011),
              (0x7f7fffff, 0x7f7fffff), (0x00000001, 0x807fffff), (0x7f800000, 0xff800000),
              (0x00800001, 0x80800000), (0x3f800000, 0x33800000), (0x7f800042, 0x7fc01111))
    for k in range(104):
        memory = {p: bytearray(rng.randbytes(n)) for p, n in REGIONS}

        def put(address, value):
            page = next(p for p, size in REGIONS if p <= address and address + 4 <= p + size)
            struct.pack_into('<I', memory[page], address - page, value & 0xffffffff)

        gp = [rng.getrandbits(32) for _ in range(8)]
        sp = gp[4] = STACK + 0x880 + (k & 3) * 4 + (k - 95 if 96 <= k <= 98 else 0)
        bp = gp[5] = (k // 4) % 6
        offset = gp[3] = bp * 0x60
        component = gp[7] = DATA + 0x80
        base, body, motion, table, island = (DATA + a for a in (0x200, 0x540, 0x700, 0x900, 0xa00))
        if k == 90:
            island = 0
        elif k == 91:
            table = sp - 0x40  # Method field in the caller's stack.
        elif k == 92:
            motion = sp + 0x40  # Adjacent, disjoint stack-backed inputs remain admissible.
        elif k == 93:
            body = sp + 0xa0
        elif k == 94:
            gp[5] = bp + 1
        elif k == 95:
            gp[5] = bp + 0x8000000  # Original wrapped multiplication maps to the same slot.
        elif k == 99:
            base = sp - 8 - offset - 0x40  # Z spill replaces the row before 1D9096.
        elif k == 100:
            base = sp + 12 - offset - 0x40
        elif k == 101:
            island = sp - 0x29 + 0x24
        elif k == 103:
            component = gp[7] = sp + 0x14 - 0x70
        put(component + 0x70, base)
        put(base + offset + 0x40, body)
        if k == 94:
            put(base + (bp + 1) * 0x60 + 0x40, body)
        put(body + 0x3c, motion)
        put(body + 0x40, int(k == 89))
        put(body + 0x44, island)
        if island:
            put(island + 0x29, (1, 2, 0xff, 0x80)[k & 3])
        if k == 102:
            put(island + 0x29, 0)  # Inactive, calls 315CB0. No dependent wake target.
            put(body + 8, 0)
        put(motion, table)
        put(table + 0x50, 0x323a00 if k == 88 else 0x3239f0)
        put(0x474d04, DATA + 0xe00)
        for n in range(3):
            if 32 <= k < 76:
                a, b = rng.getrandbits(32), rng.getrandbits(32)
            else:
                a, b = values[0 if k < 4 else (k + n) % len(values)]
            if k == 99 and n == 2:
                a, b = DATA + 0xc00, 0
                put(a + 0x3c, motion)
                put(a + 0x40, 0)
                put(a + 0x44, island)
            put(motion + 0x40 + n * 4, a)
            put(sp + 0x30 + n * 4, b)
        top, middle, bottom = struct.unpack_from('<III', memory[STACK], sp - STACK)
        rows.append(dict(
            id=k, name=f'linear-{k}', k=k, entry=SITES[0], site=0x1d723a, gp=gp, direct=(k < 88 or k in (92, 93)),
            eflags=0x202 | (rng.getrandbits(12) & 0x895),
            xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in gp],
            before_fp=[(0x7f, 0x27f, 0x37f)[k % 3] | ((k & 3) << 10), 0x4100 | (k & 63),
                       0x1f80 | (((k // 4) & 3) << 13) | (k & 63) | (0x8040 if k & 4 else 0)],
            live_x87=[], return_pc=top, matrix=middle, source=bottom, strict_writes=True, max_steps=200,
            stop_before_entries=[0x1d723f], banks=[dict(address=p, before=b.hex()) for p, b in memory.items()]))
    count = len(rows)
    for pc in STOPS:
        rows.append(dict(rows[0], name=f'stop-{pc:x}', id=len(rows), stop=pc, direct=False, stop_before_entries=[pc]))
    original, proof = physical_original(
        image, rows, work, entries=SITES, regions=REGIONS, capture_boundary_x87=True,
        trace_calls=[dict(entry=pc, arguments=1 if pc not in (0x1d92c0, 0x315cb0) else 0, gp=True, xmm=True)
                     for pc in SITES[1:]])
    for row, end in zip(rows, original['cases'], strict=True):
        # The storage observer records a 16-byte MOVAPS as two consecutive qwords.
        stores = [[w['instruction'], w['address'] + i, w['before'][2*i:2*i+16], w['written'][2*i:2*i+16]]
                  for w in end['writes'] for i in range(0, len(w['written']) // 2, 8)]
        if (not end['completed'] or end['id'] != row['id'] or end['stopped_at'] != row['stop_before_entries'][0]
                or end['boundary_x87']):
            raise ValueError(f'Unexpected physical boundary {row["name"]}')
        targets = tuple(c['entry'] for c in end['calls'])
        if row['direct'] and (tuple(w[0] for w in stores) != STORES or targets != SITES[1:5] or
                              end['boundary_gp'][4] != row['gp'][4]):
            raise ValueError(f'Wrong physical stores or calls {row["name"]}')
        if row['k'] == 102 and 0x315cb0 not in targets:
            raise ValueError('Missing inactive body branch')
        row.update(final_gp=end['boundary_gp'], final_xmm=end['boundary_xmm'], final_fp=end['after_fp'],
                   final_eflags=end['boundary_eflags'], exit=row.get('stop') or (0x1d7230 if row['k'] == 89 else 0x1d9356),
                   stores=stores)
    proof.update(completed=count, admissible=sum(r['direct'] for r in rows), original_prefixes=len(STOPS),
                 original_stores=sum(len(r['stores']) for r in rows))
    return rows, proof


def check_modes(binary, fixture, report, args):
    clean = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_') and k != 'EXPECT_DISABLED'}
    modes = report['modes']
    switches = (*CONTROLS, *INDEPENDENT) if args.all_references else CONTROLS[:3]
    for switch in ('', *switches):
        env = dict(clean, HALO2_NATIVE_FRAME_TICK_STATS='1')
        disabled = switch in CONTROLS
        if switch:
            env['HALO2_' + switch] = '1'
        if disabled:
            env['EXPECT_DISABLED'] = '1'
        run = subprocess.run([binary, fixture], env=env, capture_output=True, timeout=120, text=True)
        if run.returncode:
            raise ValueError(f'{switch or "direct"} failed {run.stderr[-3000:]}')
        result = json.loads(run.stdout)
        modes[switch or 'direct'] = result
        logs = [line for line in run.stderr.splitlines() if line.startswith('Native frame acceleration:')]
        expected = 0 if disabled else report['physical']['admissible']
        if (result['direct'] != expected or len(logs) != int(not disabled) or
                result['checked'] + expected != report['physical']['completed'] or
                result['completions'] != 416 or result['prefixes'] != 108 or
                result['controls'] != 264 or result['missing'] != 11 or not result['faults'] or
                not result['unchanged_refusals'] or result['trace_af'] != modes['direct']['trace_af'] or
                (not args.sanitizers and result['ordered_stores'] != 21 * expected)):
            raise ValueError(f'Incomplete coverage {switch or "direct"} {result}')
        if disabled:
            continue
        values = {key: int(value) for key, value in re.findall(r'(\w+)=(\d+)', logs[0])}
        parts = [values[k] for k in ('direct', 'policy', 'inputs', 'target', 'writes')]
        motion = next(line for line in run.stderr.splitlines() if line.startswith('Native motion vectors:'))
        setters = int(re.search(r'object_linear=(\d+)', motion)[1])
        if (values['calls'] != sum(parts) or not all(parts) or values['direct'] != expected or
                values['stores'] != 21 * expected or setters < expected):
            raise ValueError(f'Incorrect transfer accounting {values}')
        result.update(counters=values, object_linear=setters)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--compiler', default=os.getenv('CXX', 'c++'))
    parser.add_argument('--sanitizers', action='store_true')
    parser.add_argument('--all-references', action='store_true')
    args = parser.parse_args()
    if sha(args.xbe) != PIN:
        parser.error('The original English TU1.5 XBE is required')
    files = {TEST, TICK, WORLD, LIVE, SCENE, FORCE, visits.GATE, visits.ENTRIES, visits.PHANTOM, visits.WORLD, *STORAGE,
             ROOT / 'tools/observe_native_campaign_ai_vector_math_tu15.cpp'}
    files.update(path for module in tuple(sys.modules.values()) if getattr(module, '__file__', None)
                 and (path := Path(module.__file__).resolve()).is_relative_to(ROOT / 'tools'))

    def sources():
        return {str(path.relative_to(ROOT)): sha(path) for path in sorted(files)}

    report = dict(passed=False, source_sha256=sources(), xbe_sha256=PIN, sanitizers=args.sanitizers, modes={},
                  scope='TU1.5 1D7224 through 1D723A return in a controlled World.', retained_large_artifacts=[])
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as directory:
        work = Path(directory)
        report['scratch'] = directory
        report['bindings'] = bindings(work)
        rows, report['physical'] = cases(Xbe(args.xbe), work)
        fixture, binary = work / 'cases.json', work / 'acceleration'
        fixture.write_text(json.dumps(rows, separators=(',', ':')))
        report['fixture_sha256'] = sha(fixture)
        command = [args.compiler, '-std=c++20', '-DHALO2_NATIVE_FRAME_TICK=1', '-DHALO2_NATIVE_FRAME_MOTION_VECTOR=1',
                   '-DNDEBUG', '-O1' if args.sanitizers else '-O3', '-fno-fast-math', '-frounding-math', '-ffp-contract=off',
                   '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-pthread', '-Wno-ignored-attributes',
                   '-I' + directory, '-I' + str(ROOT / 'include'), '-I' + str(ROOT / 'src'),
                   str(TEST), *map(str, STORAGE)]
        if args.sanitizers:
            command.extend(('-fsanitize=address,undefined', '-fno-sanitize-recover=all',
                            '-fno-omit-frame-pointer', '-fno-pie', '-no-pie'))
        else:
            command.extend(('-DHALO2_TEST_ACCELERATION_STORES=1', '-fno-builtin-memmove', '-Wl,--wrap=memmove'))
        # Pin the actual production headers included by this compiler as well as the extracted owners.
        deps = subprocess.check_output([*command, '-MM'], timeout=120, text=True)
        if sources() != report['source_sha256']:
            raise ValueError('Inputs changed during fixture preparation')
        for name in shlex.split(deps.replace('\\\n', ' ')):
            path = Path(name).resolve()
            if Path(name).is_absolute() and path.is_relative_to(ROOT) and not path.is_relative_to(work):
                files.add(path)
        report['source_sha256'] = sources()
        report['command'] = [*command, '-o', str(binary)]
        subprocess.run(report['command'], check=True, timeout=480)
        check_modes(binary, fixture, report, args)
        if sha(args.xbe) != PIN or sources() != report['source_sha256']:
            raise ValueError('Inputs changed during acceleration validation')
    report['passed'] = True
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(report['modes']['direct'])


if __name__ == '__main__':
    main()
