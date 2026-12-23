#!/usr/bin/env python3
"""Compare five BCDF0 calls with the original English TU1.5 instructions and checked SandboxSpecial owner."""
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

from validate_native_frame_audio_root_tu15 import DATA, STACK, PIN, ROOT, STORAGE, Xbe, physical_original, sha

TEST = 'tests/native_tu15_frame_body_query_tests.cpp'
WORLD = 'src/physics/physics_live_world_tu15.cpp'
SCOPE = 'src/physics/runtime/native_tu15_frame_body_query_scope.hpp'
HEADER = 'src/physics/runtime/native_tu15_frame_body_query.hpp'
SEAT = 'src/gameplay/units/native_tu15_seat_mode.hpp'
VEHICLE = 'src/physics/runtime/native_tu15_object_motion_tail.hpp'
WEAPON = 'src/gameplay/weapons/native_tu15_weapon_owner.hpp'
PLACEMENT = 'src/gameplay/objects/native_tu15_placement_request.hpp'
EFFECT = 'src/gameplay/units/native_tu15_effect_runtime_rows.hpp'
PLACEMENT_BINDING = 'tools/native_placement_request_replacements.py'
WEAPON_PIN = 'df8d63fa87e9cded6928521ebfbe94958fc846ce0fed8cb494498a0b57c9c1ab'
SOURCE_BODIES = {
    'src/runtime/source_map_world_support_tu15_generated.cpp': {
        '158340': '81b20e7f5659cae3e162f9ed06141b47b81c579769bc1536b751982d0b9aae12'},
    'src/physics/physics_live_support_tu15_generated.cpp': {
        'fa430': 'ed7e94172ab141e5394bc3ce9641c62f935f31baf1dacba05e2af0c1a857dade',
        'b9960': '9f6fed2031b4b83719f1199ad5ecad8624b1d3359b0d912cc806d10ccf38d1be'},
    'src/gameplay/units/death_cycle_runtime_tu15_generated.cpp': {
        '107080': WEAPON_PIN, '17a420': '25db1b2bdc6e49dd4fde201a7bc5665f68c99ef6f977de62f4cd4c2b7789c799'},
    'src/gameplay/units/source_combat_action_tu15_generated.cpp': {'107080': WEAPON_PIN},
    'src/gameplay/objects/source_sandbox_special_tu15_generated.cpp': {
        'bcdf0': 'c89ceed18105b0a2e54567287527b587944eb96aa38cdedc7f10232bc5513027',
        'b9960': '7e8550d61685861c5ffc6a39f7d8f1df339796c75ab80ce08c345e2c3ddd73d6'},
}
SITES = ((0x158345, 0x15834d, 3), (0xfa432, 0xfa436, 2), (0x1070a7, 0x1070ab, 3),
         (0xb99cc, 0xb99d3, 0xffffffff), (0x17a45a, 0x17a45c, 0xffffffff))
REGIONS = ((0x4ec000, 4096), (DATA, 4096), (STACK, 4096))
CONTROLS = (
    'REFERENCE_FRAME_BODY_QUERY', 'REFERENCE_NATIVE_FRAME_TICK', 'REFERENCE_OBJECT_BODY',
    'REFERENCE_SEAT_MODE', 'VERIFY_SEAT_MODE', 'REFERENCE_OBJECT_MOTION_TAIL', 'VERIFY_OBJECT_MOTION_TAIL',
    'REFERENCE_EFFECT_RUNTIME', 'REFERENCE_FRAME_WORDS', 'REFERENCE_SCALAR_VECTOR_READS',
    'REFERENCE_SCOPED_ACCESS', 'REFERENCE_EMPTY_FP_TRANSFER', 'REFERENCE_SCALAR_STACK_POPS',
    'REFERENCE_WRITE_DISPATCH', 'REFERENCE_SOURCE_CALL_WORD_STORES', 'REFERENCE_SMALL_MEMORY_TRANSFERS',
    'REFERENCE_DIRECT_WRITE_FUSION', 'REFERENCE_WARM_SCALAR_STORE', 'CENSUS_NATIVE_BRIDGES',
    'LIVE_DISPATCH_STATS', 'REFERENCE_INSTRUCTION_CALLBACKS', 'REFERENCE_LITERAL_INSTRUCTIONS', 'INSTRUCTION_CENSUS',
)


def bindings(directory):
    for path, bodies in SOURCE_BODIES.items():
        source = (ROOT / path).read_text()
        for name, pin in bodies.items():
            body, = re.findall(r'^static void run_' + name + r'\(WorldState &s\) \{.*?^\}', source, re.M | re.S)
            if hashlib.sha256(body.encode()).hexdigest() != pin:
                raise ValueError(f'Changed original body {path}:{name}')
    for path, anchor in (
        (WORLD, 'frame_body_queries.emplace(frame_owner, services(), *this);'),
        (WORLD, 'source_run_sandbox_special_tu15(m,c.target,a,fp,services(),o);return;'),
        (PLACEMENT_BINDING, "routed = '<true>' if entry == 'source_run_physics_live_support_tu15' else ''"),
        (PLACEMENT_BINDING, 'native_tu15_placement_request::initialize{routed}(s,'),
        (SEAT, 'native_frame_body_query::call<0x15834du>'),
        (EFFECT, 'if (!admitted<Entry, end>(s, this->cursor)) throw typename Base::Resume{0x17a461};'),
    ):
        if (ROOT / path).read_text().count(anchor) != 1:
            raise ValueError(f'Unexpected BCDF0 binding in {path} at {anchor}')

    # The physical fixture supplies the registers immediately before each
    # mask PUSH. Keep the real classes, frame methods, call and return checks.
    # Cut off only the surrounding gameplay before the PUSH and after RET 4.
    def section(path, prologue, push, resume, next_body):
        source = (ROOT / path).read_text()
        start = source.index(prologue)
        first = source.index(push, start)
        last = source.index(resume, first)
        end = source.index(next_body, last)
        segment = source[first:last]
        if segment.count('native_frame_body_query::') != 1:
            raise ValueError(f'Changed body call in {path}')
        dest = directory / Path(path).relative_to('src')
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_text(source[:start] + segment + source[end:])

    section(VEHICLE, '        auto &v = s.xmm;\n        push(0xfa430u,', '        push(0xfa432u,',
            '        v[5] = _mm_setzero_ps();', '\n    }')
    section(WEAPON, '    definition = frame.read(0x107080u,', '        frame.push(0x1070a7u,',
            '        frame.at(0x1070b0u);', '\n}')
    section(PLACEMENT, '    g[edx] = read(0xb9960u,', '    push(0xb99ccu,', '    at(0xb99d8u);', '\n}')
    section(EFFECT, '        if (!valid_effect()) return finish(end);\n        gp[eax] = flags.plus(gp[eax], load(0x17a440,',
            '        push(0x17a45a,', '        if (!flags.logic(gp[eax], 4)) return finish(end);', '\n    }')


def cases(image, work):
    rng = random.Random(0xbcdf0)
    rows = []
    for start, site, mask in SITES:
        if image.read(site, 5) != b'\xe8' + struct.pack('<i', 0xbcdf0 - site - 5):
            raise ValueError(f'Unexpected original CALL at {site:x}')
        for k in range(40):
            memory = {base: bytearray(rng.randbytes(size)) for base, size in REGIONS}

            def put(at, value):
                base = next(p for p, region in memory.items() if p <= at and at + 4 <= p + len(region))
                struct.pack_into('<I', memory[base], at - base, value & 0xffffffff)

            gp = [rng.getrandbits(32) for _ in range(8)]
            sp = gp[4] = STACK + 0x800 + (k - 35 if 36 <= k <= 38 else 0)
            index = 3
            salt = (1, 0x1234, 0x8000, 0xffff)[k % 4]
            handle = (salt << 16) | index
            kind = (1, 0, 31, 32, 33, 0x7f, 0x80, 0xff)[k % 8]
            count = {3: 3, 4: 0xffffffff, 5: 0x80000000, 9: 0x7fffffff}.get(k, 4)
            stride = {8: 0x80000008, 12: 0}.get(k, 12)
            if k == 2:
                handle = 0xffffffff
            salt = {6: 0, 7: 0x7fff, 11: 0x1234}.get(k, salt)
            pool = DATA + 0x100
            row = DATA + 0x424
            # Salt, kind or body may be changed by PUSH/CALL or the child saves.
            if 29 <= k <= 32:
                row = sp - 4 * (k - 28)
            elif k == 33:
                row = sp - 24
            elif k == 34:
                row = DATA + 4096 - 12
            elif k == 39:
                row = sp - 20
            if k >= 29 or k == 10:
                kind = 1
            put(0x4ecbd0, pool)
            put(pool + 0x38, count)
            put(pool + 0x24, stride)
            put(pool + 0x44, row - stride * index)
            put(row, salt | (rng.randrange(256) << 16) | (kind << 24))
            put(row + 8, 0 if k == 10 else DATA + 0x500)
            if site == 0x15834d:
                gp[3], gp[6] = handle, 0
            elif site == 0x1070ab:
                gp[7] = handle
            elif site == 0xb99d3:
                # B99CF's one-byte store lands in the previously pushed mask.
                gp[5], gp[3] = handle, 0xffffffff
                gp[6] = sp - 4 - 0x14 if k == 35 else DATA + 0x700
            else:
                gp[0] = handle
            top, middle, bottom = struct.unpack_from('<III', memory[STACK], sp - STACK)
            rows.append(dict(
                id=len(rows), name=f'{site:x}-{k}', entry=start, site=site, mask=mask, handle=handle, k=k, gp=gp,
                direct=not (29 <= k <= 33 or k >= 36 or (k == 35 and site == 0xb99d3)),
                eflags=0x202 | (rng.getrandbits(12) & 0x8d5),
                xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in gp],
                before_fp=[(0x7f, 0x27f, 0x37f)[k % 3] | ((k & 3) << 10), ((k & 7) << 11) | (k & 63) | 0x4100,
                           0x1f80 | (((k // 4) & 3) << 13) | (k & 63) | (0x8040 if k & 4 else 0)],
                live_x87=[], return_pc=top, matrix=middle, source=bottom, max_steps=180, strict_writes=True,
                stop_before_entries=[site + 5], banks=[dict(address=p, before=b.hex()) for p, b in memory.items()]))
    count = len(rows)
    for r in rows[:count]:
        if r['k']:
            continue
        for pc in (0xbcdf0, 0xbcdf1, 0xbcdfb, 0xbce01, 0xbce10, 0xbce16, 0xbce19, 0xbce33, 0xbce3d, 0xbce43,
                   0xbce46, 0xbce47, 0xbce48):
            rows.append(dict(r, id=len(rows), name=r['name'] + '-' + hex(pc),
                             stop_before_entries=[pc], stop=pc, direct=False))
    original, proof = physical_original(image, rows, work, entries=tuple(x[0] for x in SITES) + (0xbcdf0,),
                                        regions=REGIONS, capture_boundary_x87=True, preserve_x87_prefix=True)
    for row, end in zip(rows, original['cases'], strict=True):
        stores, reads = end['writes'], end['reads']
        site = row['site']
        expected = [row['entry']]
        if site == 0x15834d:
            expected.append(0x158349)
        if site == 0xb99d3:
            expected.append(0xb99cf)
        expected += [site, 0xbcdf0, 0xbcdf1]
        stop = row.get('stop', 0)
        if stop in expected:
            expected = expected[:expected.index(stop)]
        if (not end['completed'] or end['id'] != row['id'] or end['stopped_at'] != row['stop_before_entries'][0]
                or end['boundary_x87'] or [s['instruction'] for s in stores] != expected
                or (not stop and reads[-1]['instruction'] != 0xbce48)):
            raise ValueError(f'Unexpected original store or result boundary {row["name"]}')
        row.update(final_gp=end['boundary_gp'], final_xmm=end['boundary_xmm'], final_fp=end['after_fp'],
                   final_eflags=end['boundary_eflags'], exit=stop or 0xbce48,
                   stores=[[w[x] for x in ('instruction', 'address', 'before', 'written')] for w in stores],
                   reads=[[w[x] for x in ('instruction', 'address')] for w in reads])
    proof.update(completed=count, admissible=sum(r['direct'] for r in rows), original_prefixes=len(rows) - count,
                 original_stores=sum(len(r['stores']) for r in rows))
    return rows, proof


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
    files = (
        TEST, WORLD, SCOPE, HEADER, SEAT, VEHICLE, WEAPON, PLACEMENT, EFFECT, PLACEMENT_BINDING, *SOURCE_BODIES,
        'tests/native_tu15_motion_transfer_common.hpp', 'include/halo2/native_tu15_object_body_kernel.hpp',
        'src/gameplay/objects/native_tu15_object_body_raw_frame.hpp',
        'src/gameplay/objects/native_tu15_object_scalar_transfer_kernel.hpp',
        'src/gameplay/units/native_tu15_effect_runtime_call.hpp', 'src/gameplay/weapons/native_tu15_weapon_reload.hpp',
        'src/physics/runtime/native_tu15_frame_effect_body.hpp', 'src/physics/runtime/native_tu15_frame_effect_body_kernel.hpp',
        'src/physics/runtime/native_tu15_object_tick.hpp', 'src/physics/runtime/native_tu15_motion_transfer_policy.hpp',
        'src/physics/runtime/native_tu15_move_contacts.hpp', 'src/physics/runtime/native_tu15_motion_call.hpp',
        'src/physics/runtime/physics_contact_runtime_internal.hpp', 'src/physics/runtime/physics_world_runtime_internal.hpp',
        'src/runtime/source_runtime_write_protection.inc', 'include/halo2/source_runtime_write_protection.hpp',
        'include/halo2/source_runtime_memory.hpp', 'tools/validate_native_frame_body_query_tu15.py',
        'tools/validate_native_frame_audio_root_tu15.py', 'tools/validate_native_tu15_prt_helpers.py',
        'tools/observe_native_campaign_ai_vector_math_tu15.cpp', *(str(p.relative_to(ROOT)) for p in STORAGE),
    )

    def sources():
        return {k: sha(ROOT / k) for k in files}

    report = dict(passed=False, source_sha256=sources(), xbe_sha256=PIN, sanitizers=args.sanitizers, modes={},
                  scope='Five original mask pushes through the BCDF0 return in a controlled World.',
                  retained_large_artifacts=[])
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as directory:
        work = Path(directory)
        report['scratch'] = directory
        bindings(work)
        rows, report['physical'] = cases(Xbe(args.xbe), work)
        fixture, binary = work / 'cases.json', work / 'body-query'
        fixture.write_text(json.dumps(rows, separators=(',', ':')))
        report['fixture_sha256'] = sha(fixture)
        command = [args.compiler, '-std=c++20', '-DHALO2_NATIVE_FRAME_TICK=1', '-DNDEBUG',
                   '-O1' if args.sanitizers else '-O3', '-fno-fast-math', '-frounding-math', '-ffp-contract=off',
                   '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-pthread', '-Wno-ignored-attributes',
                   '-I' + directory, '-I' + str(ROOT / 'include'), '-I' + str(ROOT / 'src'),
                   str(ROOT / TEST), *map(str, STORAGE), '-o', str(binary)]
        if args.sanitizers:
            command.extend(('-fsanitize=address,undefined', '-fno-sanitize-recover=all',
                            '-fno-omit-frame-pointer', '-fno-pie', '-no-pie'))
        report['command'] = command
        subprocess.run(command, check=True, timeout=480)
        clean = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_')}
        switches = CONTROLS if args.all_references else CONTROLS[:3]
        for switch in ('', *switches):
            env = {**clean, 'HALO2_NATIVE_FRAME_TICK_STATS': '1'}
            if switch:
                env['HALO2_' + switch] = '1'
            run = subprocess.run([binary, fixture], env=env, capture_output=True, timeout=120, text=True)
            if run.returncode:
                raise ValueError(f'{switch or "direct"}: {run.stderr[-3000:]}')
            result = json.loads(run.stdout)
            report['modes'][switch or 'direct'] = result
            if ('Native frame body queries: ' in run.stderr) == bool(switch) or bool(result['calls']) == bool(switch):
                raise ValueError(f'Incorrect activation for {switch or "direct"}')
            if switch:
                if result['trace_af'] != report['modes']['direct']['trace_af']:
                    raise ValueError(f'Changed traced flags for {switch}')
                continue
            if (result['direct'] != report['physical']['admissible'] or result['completions'] != 800
                    or result['prefixes'] != 200 or result['missing'] != 35
                    or result['calls'] != result['direct'] + result['declined']
                    or result['declined'] != result['policy'] + result['inputs'] + result['writes']
                    or not all(result[k] for k in ('policy', 'inputs', 'writes', 'faults'))
                    or result['stores'] != 2 * result['direct']
                    or not (0 < result['hits'] < result['masks'] < result['direct'])
                    or [result[k] for k in ('seats', 'vehicles', 'weapons', 'placements', 'effects')] != [31, 31, 31, 30, 31]):
                raise ValueError(f'Incomplete BCDF0 coverage {result}')
        if sha(args.xbe) != PIN or sources() != report['source_sha256']:
            raise ValueError('BCDF0 inputs changed during validation')
    report['passed'] = True
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(report['modes']['direct'])


if __name__ == '__main__':
    main()
