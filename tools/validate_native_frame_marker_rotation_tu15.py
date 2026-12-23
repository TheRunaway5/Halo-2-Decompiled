#!/usr/bin/env python3
"""Compare sealed marker and audio scopes against unchanged English TU1.5 18FCE2 through 18FCF1."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import random
import struct
import subprocess
import tempfile
from unittest.mock import patch

import oracle_native_campaign_screen_lifecycle_tu15 as common
from validate_native_node_rebuild_transfer_tu15 import PIN, Xbe, physical_original, sha
from validate_native_object_sound_transfer_tu15 import AUDIO, RESOLVER, ROOT, one
from validate_native_frame_camera_product_tu15 import RUNTIME

TEST = 'tests/native_tu15_frame_marker_rotation_tests.cpp'
SOURCES = (TEST, 'tests/native_tu15_motion_transfer_common.hpp', AUDIO, RESOLVER, *RUNTIME,
           'src/audio/native_tu15_sound_object_loop.hpp', 'src/audio/native_tu15_sound_kernel.hpp',
           'src/audio/native_tu15_object_sound_transfer.hpp', 'src/audio/native_tu15_object_sound_transfer_kernel.hpp',
           'src/audio/native_tu15_object_sound_request_kernel.hpp',
           'src/gameplay/objects/native_tu15_frame_gather.hpp',
           'src/gameplay/weapons/native_tu15_frame_marker.hpp',
           'src/gameplay/weapons/native_tu15_frame_marker_kernel.hpp',
           'src/gameplay/weapons/native_tu15_frame_marker_lookup.hpp',
           'src/gameplay/weapons/native_weapon_marker_matrix_kernel_tu15_internal.hpp',
           'src/gameplay/weapons/native_weapon_marker_emit_kernel_tu15_internal.hpp',
           'src/gameplay/weapons/native_weapon_marker_math_tu15_internal.hpp',
           'src/physics/runtime/native_tu15_frame_gather_kernel.hpp',
           'src/physics/runtime/native_tu15_frame_marker_rotation.hpp',
           'src/physics/runtime/native_tu15_frame_marker_product.hpp',
           'src/physics/runtime/native_tu15_frame_marker_emission.hpp',
           'src/physics/runtime/native_tu15_required_owner_policy.hpp',
           'src/physics/runtime/physics_contact_runtime_internal.hpp',
           'src/rendering/renderer/native_tu15_quaternion_matrix_systems.hpp',
           'src/runtime/source_runtime_write_protection.inc',
           'include/halo2/source_runtime_write_protection.hpp',
           'tools/validate_native_tu15_prt_helpers.py', 'tools/validate_native_frame_marker_rotation_tu15.py')
REGIONS = (0x46a000, 0x4ec000, 0x4f0000, 0x600ef000, 0x61000000)
CHILDREN = (0xbad60, 0xbacd0, 0x1e11b0, 0x1e1200, 0x144910, 0x145560)
STATS = 'HALO2_NATIVE_FRAME_TICK_STATS'


def caller(work):
    audio = (ROOT / AUDIO).read_text()
    lo8 = one(r'^inline std::uint32_t lo8\([^\n]+', audio)
    fragment = one(r'^    if\(!native_object_sound_transfer::transfer\(m,c.services,a,c.o,'
                   r'native_object_sound_transfer::Call::marker\)\) \{.*?^    \}', audio)
    resolver = one(r'^    if\(!c.services.required_owner\)throw FormatError\("Object loop callee has no live owner"\);\n'
                   r'    c.services.required_owner\(c.m,\{u32\(c.m,a.gp\[4\]\)-5u,address,false\},a,c.o\);',
                   (ROOT / RESOLVER).read_text())
    path = work / 'marker_caller.inc'
    path.write_text('void object_loop_call(LoopContext &c, Abi &a, std::uint32_t address) {\n' + resolver +
                    '\n}\n' + lo8 + '\nvoid test_marker(LoopContext &c, Abi &a) {\n'
                    '    auto &m=c.m;auto &g=a.gp;\n' + fragment + '\n}\n')
    return sha(path)


def cases(image, count=128):
    rng = random.Random(0x1e12a6)
    word = lambda: rng.getrandbits(32)
    base, sp = REGIONS[-1], 0x600eff70
    headers, tags, definition, body, model, groups, row = (base + n for n in
        (0x80, 0x120, 0x200, 0x300, 0x700, 0x800, 0x900))
    special = [0, 0x80000000, 1, 0x80000001, 0x007fffff, 0x00800000, 0x3f800000, 0xbf800000,
               0x7f800000, 0xff800000, 0x7fc01234, 0x7fc05678, 0x7f801234, 0xff805678, 0x7f7fffff, 0x00800001]
    for n in range(count):
        def put(address, value, width=4):
            offset = address & 4095
            pages[address - offset][offset:offset + width] = value.to_bytes(width, 'little')

        pages = {p: bytearray(4096) for p in REGIONS}
        pages[REGIONS[-2]][-512:] = rng.randbytes(512)
        for pos in (0x46a0d0, 0x46a0ec, 0x46a11c):
            put(pos, int.from_bytes(image.read(pos, 4), 'little'))
        put(0x4ecbd0, base)
        put(0x4f0414, tags)
        put(base + 0x44, headers)
        put(headers + 4*12 + 8, body)
        put(body, 1)
        put(body + 4, (n & 1) << 10)
        put(body + 0x14, 0xffffffff)
        put(body + 0xaa, 2, 1)
        put(body + 0x114, 3*52, 2)
        put(body + 0x116, 0x200, 2)
        put(body + 0x11a, 0x1c0, 2)
        put(tags + 0x18, definition)
        put(definition + 0x38, 2)
        put(tags + 0x28, definition + 0x80)
        put(definition + 0x84, 3)
        put(tags + 0x38, model)
        put(model + 0x58, 1)
        put(model + 0x5c, groups)
        put(groups, 0x5a466002)
        put(groups + 4, 1)
        put(groups + 8, row)
        put(row, 255, 1)
        put(row + 2, n % 3, 1)
        for i in range(39):
            put(body + 0x200 + i * 4, word())
        for i in range(1, 9):
            put(row + i * 4, word())
        if n % 3:
            quaternion = [special[(n + i) % 16] for i in range(4)] if n % 3 == 1 else [0, 0, 0, 0x3f800000]
            for i, value in enumerate(quaternion):
                put(row + 16 + i*4, value)
        gp = [word() for _ in range(8)]
        gp[0], gp[1], gp[4] = 0x5a466002, 0x26000004, sp
        slots = struct.unpack_from('<3I', pages[sp & ~4095], sp & 4095)
        yield dict(id=n, name=f'audio-marker-{n}', entry=0x18fce2, gp=gp, eflags=0x202 | (word() & 0x8d5),
                   xmm=[[word() for _ in range(4)] for _ in range(8)],
                   before_fp=[(0x7f, 0x27f, 0x37f)[n % 3] | ((n % 4) << 10),
                              0x4100 | ((n % 8) << 11),
                              0x1f80 | (((n >> 2) % 4) << 13) | (n & 63) | (0x8040 if n & 16 else 0)],
                   live_x87=[], return_pc=slots[0], matrix=slots[1], source=slots[2], max_steps=800,
                   stop_before_entries=[0x18fcf1], banks=[dict(address=p, before=page.hex()) for p, page in pages.items()])


def original_marker_call(image, work, rows, owner, stop, pushes):
    metadata = common.metadata

    def corrected(original):
        table = metadata(original)
        # Capstone labels the m64 destinations as reads. Check the entire
        # original opcode before correcting only the observer's direction.
        stores = {0x1455d2: '0f17402c', 0x145605: '0f174020', 0x145638: '0f174014', 0x145666: '0f174008'}
        for site in table['sites']:
            expected = stores.pop(site['instruction'], None)
            if expected:
                if site['bytes'] != expected or len(site['operands']) != 1 or site['operands'][0]['bytes'] != 8:
                    raise ValueError('Unexpected MOVHPS destination')
                site['operands'][0].update(read=False, write=True)
        if stores:
            raise ValueError('Missing matrix output instructions')
        return table

    with patch.object(common, 'metadata', corrected):
        result, proof = physical_original(image, rows, work, entries=(owner, *CHILDREN),
            regions=tuple((p, 4096) for p in REGIONS),
            trace_calls=[dict(entry=p, arguments=k, gp=True, xmm=True) for p, k in
                         zip(CHILDREN, (3, 1, 0, 6, 0, 1), strict=True)],
            trace_extended=True, preserve_x87_prefix=True, capture_boundary_x87=True)
    for row, end in zip(rows, result['cases'], strict=True):
        if (row['id'] != end['id'] or not end['completed'] or not end['live_x87_unchanged']
                or end.get('stopped_at') != stop or tuple(c['entry'] for c in end['calls']) != CHILDREN
                or end['boundary_gp'][4] != row['gp'][4] or end['boundary_gp'][0] != 1):
            raise ValueError(f'Unexpected path {row["name"]} {[hex(c["entry"]) for c in end["calls"]]}')
        writes = [[w['instruction'], w['address'], w['before'], w['written']] for w in end['writes']]
        if [w[0] for w in writes[:4]] != pushes:
            raise ValueError('Unexpected marker pushes')
        if sum(w[0] == 0x1e12a6 or 0x144910 <= w[0] <= 0x144a5c for w in writes) != 13:
            raise ValueError('Lost quaternion frame/output')
        entry = end['calls'][3]['gp'][4]
        row['marker_inputs'] = [[r['instruction'], r['address'] - entry, r['bytes']] for r in end['reads']
                                if 0x1e1200 <= r['instruction'] <= 0x1e135a and 4 <= r['address'] - entry < 68]
        row.update(final_gp=end['boundary_gp'], final_eflags=end['boundary_eflags'],
                   final_xmm=end['boundary_xmm'], final_fp=end['after_fp'], writes=writes, calls=end['calls'])
    proof.update(scope=f'{rows[0]["entry"]:X} through BAD60, BACD0, 1E11B0, 1E1200, 144910 and 145560 returning to {stop:X}',
                 child_calls=sum(len(r['calls']) for r in rows), ordered_stores=sum(len(r['writes']) for r in rows),
                 case_sha256=hashlib.sha256(json.dumps(rows, sort_keys=True).encode()).hexdigest())
    return rows, proof


def physical(image, work):
    return original_marker_call(image, work, list(cases(image)), 0x18f9b0, 0x18fcf1,
                                [0x18fce2, 0x18fce4, 0x18fce5, 0x18fcec])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--sanitizers', action='store_true')
    args = parser.parse_args()
    if sha(args.xbe) != PIN:
        raise ValueError('Expected the original English TU1.5 executable')
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as tmp:
        work = Path(tmp)
        controls = (('AUDIO_PARENT_FP', 'parent-fp-off'),
                    ('FRAME_AUDIO_MARKERS', 'audio-off'), ('FRAME_MARKER_ROTATION', 'rotation-off'),
                    ('WEAPON_MARKER_QUATERNION', 'rotation-off'), ('QUATERNION_MATRIX', 'rotation-off'),
                    ('FRAME_GATHER', 'math-off'), ('FRAME_MARKER_PRODUCT', 'product-off'),
                    ('FRAME_MARKER_FIELDS', 'fields-off'), ('FRAME_MARKER_EMISSION', 'emission-off'),
                    ('FRAME_MARKERS', 'markers-off'), ('FRAME_OBJECT_MARKER', 'outer-off'),
                    ('FRAME_OBJECT_SOUND', 'outer-off'), ('NATIVE_FRAME_TICK', 'outer-off'))
        report = dict(source_sha256={path: sha(ROOT / path) for path in SOURCES}, scratch=tmp,
                      xbe_sha256=PIN, retained_large_artifacts=[], sanitizers=args.sanitizers,
                      caller_sha256=caller(work))
        rows, report['physical'] = physical(Xbe(args.xbe), work)
        fixture, binary = work / 'cases.json', work / 'check'
        fixture.write_text(json.dumps(rows))
        command = [args.compiler, '-std=c++20', '-DHALO2_NATIVE_FRAME_TICK=1', '-DNDEBUG',
                   '-O1' if args.sanitizers else '-O3', '-fno-fast-math', '-frounding-math', '-ffp-contract=off',
                   '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-pthread',
                   '-I' + str(ROOT / 'include'), '-I' + str(ROOT / 'src'), '-I' + tmp,
                   *(str(ROOT / path) for path in (TEST, *RUNTIME)), '-o', str(binary)]
        if args.sanitizers:
            command.extend(('-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer'))
        report['compiler_command'] = command
        subprocess.run(command, check=True, timeout=480)
        clean = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_') or k == 'HALO2_TEST_SCRATCH'}
        report['modes'] = {}
        for switch, mode in (('', 'direct'), *controls):
            key = 'HALO2_REFERENCE_' + switch if switch else ''
            result = subprocess.run([binary, fixture, mode], timeout=120, capture_output=True, text=True,
                                    env={**clean, STATS: '1', **({key: '1'} if key else {})})
            if result.returncode:
                raise RuntimeError(f"{key or 'direct'} failed\n{result.stdout}\n{result.stderr}")
            report['modes'][key or 'direct'] = dict(counts=json.loads(result.stdout), stats=result.stderr.splitlines())
            print(switch or 'direct', result.stdout.strip(), flush=True)
        if any(sha(ROOT / path) != digest for path, digest in report['source_sha256'].items()):
            raise RuntimeError('Sources changed during marker validation')
    if args.report:
        args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
