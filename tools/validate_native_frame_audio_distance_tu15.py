#!/usr/bin/env python3
"""Compare the live 18EE50 distance calls with original English TU1.5 on i386."""
import argparse
import json
import os
from pathlib import Path
import random
import re
import struct
import subprocess
import tempfile

import validate_native_point_segment_distance_tu15 as leaf
from validate_native_frame_audio_root_tu15 import (
    AUDIO, CALLER, DATA, PIN, RESOLVER, ROOT, STACK, STORAGE, WORLD, Xbe, physical_original, sha,
)

TEST = ROOT / 'tests/native_tu15_frame_audio_distance_tests.cpp'
UPDATE = ROOT / 'src/audio/native_tu15_sound_kernels_object_loop_update.cpp'
DISTANCE = ROOT / 'src/audio/native_tu15_frame_audio_distance.hpp'
REGIONS = ((DATA, 4096), (STACK, 4096))
# Independently derived from the 18EE50, 18E970 and caller prologues, saves,
# arguments and return words. These offsets precede the original 14DD70 CALL.
SITES = ((0x190bb2, 0x5e8), (0x18d9ac, 0x1b4), (0x18de22, 0x694))
CONTROLS = (
    'REFERENCE_FRAME_AUDIO_DISTANCE', 'REFERENCE_FRAME_AUDIO_ROOT', 'REFERENCE_NATIVE_FRAME_TICK',
    'REFERENCE_MATRIX_LEAVES', 'VERIFY_MATRIX_LEAVES', 'REFERENCE_FRAME_AUDIO_EMITTERS',
    'REFERENCE_WORLD_DATUM_LOOKUP', 'REFERENCE_FRAME_OBJECT_AUDIO', 'REFERENCE_FRAME_OBJECT_SOUND',
    'REFERENCE_FRAME_OBJECT_LEAVES', 'NATIVE_OBJECT_LOOP_PARTS', 'LIVE_DISPATCH_STATS',
    'REFERENCE_SOURCE_CALL_WORD_STORES', 'REFERENCE_WRITE_DISPATCH', 'REFERENCE_SMALL_MEMORY_TRANSFERS',
    'CENSUS_NATIVE_BRIDGES', 'REFERENCE_INSTRUCTION_CALLBACKS', 'REFERENCE_LITERAL_INSTRUCTIONS',
    'REFERENCE_FRAME_WORDS', 'REFERENCE_SCALAR_VECTOR_READS', 'INSTRUCTION_CENSUS',
)


def bindings(directory):
    world, frame, update = WORLD.read_text(), CALLER.read_text(), UPDATE.read_text()
    checked, original = RESOLVER.read_text(), AUDIO.read_text()
    grant = 'request.emplace(impl_->effect_frame_owner(),services,*impl_,fp,abi.gp[4],native_object_scalar_transfer::run_audio_authored);'
    root = 'audio_root.emplace(impl_->effect_frame_owner(),services,*impl_,abi.gp[4]);'
    for text, anchor in (
        (world, grant), (world, root),
        (checked, 'c.services.required_owner(c.m,{u32(c.m,a.gp[4])-5u,address,false},a,c.o);'),
        (frame, 'x.call(0x18ee82u,0x18e970u);'),
        (update, 'ext_call(c,a,xm,0x18ea65u,0x18dc70u);'),
        (update, 'ext_call(c,a,xm,0x18ea94u,0x190a80u);'),
        (update, 'ext_call(c,a,xm,0x18ebcfu,0x18d960u);'),
        (update, 'ext_call(c,a,xm,0x18df7du,0x14dd70u);'),
    ):
        if text.count(anchor) != 1:
            raise ValueError(f'Unexpected object-loop binding {anchor}')
    if world.index(grant) >= world.index(root):
        raise ValueError('The request provider must be active before the audio root')
    for site, _ in SITES:
        resume = site + 5
        anchor = (f'const auto target=0x14dd70u;s.push(0x{site:x}u,0x{resume:x}u);'
                  f'dispatch(s,target,0x{site:x}u,false);')
        if original.count(anchor) != 1 or update.count(f'distance_call(c,a,xm,0x{resume:x}u);') != 1:
            raise ValueError(f'Unexpected distance caller at {site:x}')

    # The checked owner runs the same admitted Scene leaf or its complete
    # translated body, including the original literal instruction cursor.
    source = leaf.UNIT.read_text()
    specializer = leaf.specializer()
    body, state = specializer.leaf_body(source, '14dd70').group(0, 1)
    pin = specializer.LEAVES['14dd70'][0]
    if specializer.digest(body.replace(state + ' &s', 'STATE &s')) != pin:
        raise ValueError('Changed TU1.5 14DD70 body')
    for value in set(re.findall(r'selected\((0x[0-9a-f]+u),s.image\)', body)):
        if source.count(f'case {value}:return {value};') != 1:
            raise ValueError(f'Changed Scene operand {value}')
    (directory / 'point_segment_body.inc').write_text(leaf.INSTRUCTION.sub(r's.instruction_literal(\1);', body) + '\n')
    return pin


def physical(image, work):
    rng = random.Random(0x14dd70)
    for site, _ in SITES:
        if image.read(site, 5) != b'\xe8' + struct.pack('<i', 0x14dd70 - site - 5):
            raise ValueError(f'Wrong original CALL at {site:x}')

    def bits(x):
        return struct.unpack('<I', struct.pack('<f', x))[0]

    rows = []
    for i in range(144):
        site, depth = SITES[i % 3]
        memory = {base: bytearray(rng.randbytes(size)) for base, size in REGIONS}

        def put(at, value):
            base = next(p for p, data in memory.items() if p <= at and at + 4 <= p + len(data))
            struct.pack_into('<I', memory[base], at - base, value)

        alias, shifted = 120 <= i < 132, i >= 132
        sp = STACK + 0x800 + (1 + i % 3 if shifted else 0)
        structure, portal, point, collision, planes = (DATA + n * 0x100 for n in range(5))
        k = 1 + i % 7
        if alias:
            # Permit the original saves, spill or CALL word to change a
            # later read. Each must remain on the checked owner.
            if i < 123:
                point = sp - 8
            elif i < 126:
                portal = sp - 0x20
            elif i < 129:
                planes = sp - 12 - 16 * k
            else:
                point = sp - 20
        gp = [rng.getrandbits(32) for _ in range(8)]
        gp[0], gp[1], gp[2], gp[4] = structure, portal, point, sp
        if site in (0x190bb2, 0x18d9ac):
            gp[7] = gp[0 if site == 0x190bb2 else 1]
        put(structure + 0x18, collision)
        put(collision + 12, planes)
        put(portal + 4, k)
        xyz, center, normal = [[bits(x) for x in v] for v in ((4, 10, -7), (3, 1, 7), (1, 0, 0))]
        radius = bits(32 if i < 3 else 3)
        if i >= 6:
            xyz, center, normal = [[bits(rng.uniform(-m, m)) for _ in range(3)] for m in (30, 20, 1)]
            radius = bits(rng.uniform(-30, 30))
            if 72 <= i < 120:
                values = (0, 0x80000000, 1, 0x80000001, 0x7fc12345, 0x7f810001, 0xff800000, 0x7f800000,
                          0x00800000, 0x7f7fffff, 0xffcba987, 0x807fffff)
                (xyz, center, normal)[(i // 12) % 3][i % 3] = values[i % 12]
        for n in range(3):
            put(point + n * 4, xyz[n])
            put(portal + 8 + n * 4, center[n])
            put(planes + 16 * k + n * 4, normal[n])
        put(portal + 0x14, radius)
        # The observer also supports whole functions. Keep these frame locals
        # unchanged by its ordinary argument and return initialization.
        top, middle, bottom = struct.unpack_from('<III', memory[STACK], sp - STACK)
        rows.append(dict(
            id=i, name=f'distance-{i}', entry=site, gp=gp, depth=depth, alias=alias, direct=i < 120,
            eflags=0x202 | (rng.getrandbits(12) & 0x8d5), xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in gp],
            before_fp=[(0x7f, 0x27f, 0x37f)[(i // 3) % 3] | ((i & 3) << 10),
                       ((i & 7) << 11) | (i & 63) | 0x4100,
                       0x1f80 | (((i // 4) & 3) << 13) | (i & 63) | (0x8040 if i & 4 else 0)],
            live_x87=[], return_pc=top, matrix=middle, source=bottom, max_steps=1000, strict_writes=True,
            stop_before_entries=[site + 5], banks=[dict(address=p, before=b.hex()) for p, b in memory.items()]))
    results, proof = physical_original(image, rows, work, entries=(0x18d960, 0x18dc70, 0x190a80, 0x14dd70),
                                       regions=REGIONS, capture_boundary_x87=True, preserve_x87_prefix=True)
    for row, end in zip(rows, results['cases'], strict=True):
        stores, reads = end['writes'], end['reads']
        pc = reads[-1]['instruction']
        expected = [row['entry'], 0x14dd90, 0x14dd97, 0x14de0d, 0x14de41, 0x14de4f if pc == 0x14de5a else 0x14de77]
        if (not end['completed'] or row['id'] != end['id'] or end['stopped_at'] != row['entry'] + 5
                or end['boundary_x87'] or pc not in (0x14de5a, 0x14de82)
                or [w['instruction'] for w in stores] != expected
                or [w['address'] for w in stores] != [row['gp'][4] - j for j in (4, 16, 20, 12, 8, 12)]):
            raise ValueError(f'Original instruction or store mismatch {row["name"]}')
        row.update(final_gp=end['boundary_gp'], final_xmm=end['boundary_xmm'], final_fp=end['after_fp'],
                   final_eflags=end['boundary_eflags'], exit=pc,
                   stores=[[w[k] for k in ('instruction', 'address', 'before', 'written')] for w in stores])
    proof.update(ordered_stores=len(rows) * 6, admissible=sum(r['direct'] for r in rows),
                 aliases=sum(r['alias'] for r in rows), inside=sum(r['exit'] == 0x14de5a for r in rows),
                 c1_raised=sum(bool(r['final_fp'][1] & 0x200) for r in rows))
    if not 0 < proof['c1_raised'] < len(rows):
        raise ValueError('Both final C1 values required')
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
    inputs = [Path(__file__), TEST, UPDATE, DISTANCE, AUDIO, CALLER, RESOLVER, WORLD,
              leaf.UNIT, leaf.HEADER, leaf.SPECIALIZER, Path(leaf.__file__), *STORAGE]
    inputs.extend(ROOT / p for p in (
        'tests/native_tu15_motion_transfer_common.hpp', 'src/audio/native_tu15_frame_audio_root.hpp',
        'src/audio/native_tu15_frame_audio_root_scope.hpp', 'src/audio/native_tu15_sound_object_loop.hpp',
        'src/audio/native_tu15_sound_kernel.hpp', 'src/audio/native_tu15_object_sound_transfer.hpp',
        'src/audio/native_tu15_object_sound_transfer_kernel.hpp', 'src/audio/native_tu15_object_sound_request.hpp',
        'src/audio/native_tu15_object_sound_request_kernel.hpp', 'src/audio/native_tu15_object_sound_leaves.hpp',
        'src/physics/runtime/native_tu15_frame_tick.hpp', 'src/physics/runtime/native_tu15_frame_inputs.hpp',
        'src/physics/runtime/native_tu15_required_owner_policy.hpp', 'src/physics/runtime/physics_step_internal.hpp',
        'src/physics/runtime/physics_contact_runtime_internal.hpp', 'src/physics/runtime/physics_world_runtime_internal.hpp',
        'src/runtime/source_runtime_write_protection.inc', 'include/halo2/source_runtime_memory.hpp',
        'include/halo2/source_runtime_write_protection.hpp', 'include/halo2/physics_contact_runtime.hpp',
        'tools/observe_native_campaign_ai_vector_math_tu15.cpp', 'tools/validate_native_tu15_prt_helpers.py',
        'tools/validate_native_frame_audio_root_tu15.py', 'tools/validate_native_node_rebuild_transfer_tu15.py',
        'tools/validate_native_collection_polygon_tu15.py',
    ))

    def hashes():
        return {str(p.relative_to(ROOT)): sha(p) for p in inputs}

    report = dict(source_sha256=hashes(), xbe_sha256=PIN, sanitizers=args.sanitizers,
                  scope='18D9AC, 190BB2 and 18DE22 through 14DD70 return under a controlled World.',
                  retained_large_artifacts=[], modes={})
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as directory:
        work = Path(directory)
        report['scratch'] = directory
        report['leaf_pin'] = bindings(work)
        rows, report['physical'] = physical(Xbe(args.xbe), work)
        fixture, binary = work / 'cases.json', work / 'audio-distance'
        fixture.write_text(json.dumps(rows))
        command = [args.compiler, '-std=c++20', '-DHALO2_NATIVE_FRAME_TICK=1', '-DNDEBUG',
                   '-O1' if args.sanitizers else '-O3', '-fno-fast-math', '-frounding-math', '-ffp-contract=off',
                   '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-pthread', '-Wno-ignored-attributes',
                   '-I' + str(ROOT / 'include'), '-I' + str(ROOT / 'src'), '-I' + directory, str(TEST),
                   *map(str, STORAGE), '-o', str(binary)]
        if args.sanitizers:
            command.extend(('-fsanitize=address,undefined', '-fno-sanitize-recover=all',
                            '-fno-omit-frame-pointer', '-fno-pie', '-no-pie'))
        report['command'] = command
        subprocess.run(command, check=True, timeout=480)
        clean = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_')}
        for switch in ('', *CONTROLS):
            env = {**clean, 'HALO2_NATIVE_FRAME_TICK_STATS': '1'}
            if switch:
                env['HALO2_' + switch] = '1'
            run = subprocess.run([binary, fixture, 'off' if switch else 'direct'], env=env, timeout=120,
                                 capture_output=True, text=True)
            if run.returncode:
                raise ValueError(f'{switch or "direct"}: {run.stderr[-2500:]}')
            result = json.loads(run.stdout)
            emitted = 'Native frame audio distance: ' in run.stderr
            if emitted == bool(switch) or bool(result['calls']) == bool(switch):
                raise ValueError(f'Unexpected audio distance records for {switch or "direct"}')
            if not switch:
                # Two additional live tests per site and exit exercise a point
                # exactly at the end of its bank and a post-grant mutation.
                if (result['direct'] != report['physical']['admissible'] + 12
                        or any(result[k] != 44 for k in ('pan', 'gain', 'background'))
                        or result['physical'] != 2 * len(rows) or result['observed'] != 5 * len(rows)
                        or result['aliases'] != report['physical']['aliases']
                        or not all(result[k] > 0 for k in ('policy', 'inputs', 'writes', 'faults'))):
                    raise ValueError(f'Incomplete audio distance coverage {result}')
            report['modes'][switch or 'direct'] = result
        changed = [p for p, h in hashes().items() if h != report['source_sha256'][p]]
        if changed:
            raise ValueError(f'Audio distance sources changed during comparison {changed}')
        print(report['modes']['direct'])
    report['passed'] = True
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
