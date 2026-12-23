#!/usr/bin/env python3
"""Compare both attachment marker transforms at 16B6B2 with the original Xbox instructions."""
import argparse
import json
import os
from pathlib import Path
import random
import re
import struct
import subprocess
import tempfile

from validate_native_frame_camera_product_tu15 import ROOT, CONTROLS, RUNTIME
from validate_native_node_rebuild_transfer_tu15 import PIN, Xbe, physical_original, sha

TEST = 'tests/native_tu15_frame_attachment_resets_tests.cpp'
HEADERS = ('src/gameplay/objects/native_tu15_frame_gather.hpp',
           'src/gameplay/objects/native_tu15_sandbox_object_attachment.hpp',
           'src/gameplay/objects/native_tu15_sandbox_object_attachment_systems.hpp',
           'src/gameplay/weapons/native_tu15_effect_transform_product.hpp',
           'src/gameplay/weapons/native_weapon_marker_math_tu15_internal.hpp',
           'src/physics/runtime/native_tu15_frame_gather_kernel.hpp',
           'src/physics/runtime/native_tu15_frame_marker_rotation.hpp',
           'src/physics/runtime/native_tu15_frame_attachment_resets.hpp',
           'src/physics/runtime/native_tu15_matrix_reset.hpp',
           'src/physics/runtime/native_tu15_matrix_reset_systems.hpp',
           'src/rendering/renderer/native_tu15_quaternion_matrix_systems.hpp',
           'src/physics/runtime/native_tu15_frame_marker_product.hpp',
           'src/physics/runtime/native_tu15_matrix_leaves.hpp',
           'src/physics/runtime/native_tu15_object_tick.hpp',
           'src/physics/runtime/native_tu15_required_owner_policy.hpp',
           'src/physics/runtime/physics_world_runtime_internal.hpp',
           'src/physics/runtime/physics_contact_runtime_internal.hpp',
           'src/runtime/source_runtime_write_protection.inc',
           'include/halo2/source_runtime_write_protection.hpp')
SWITCHES = tuple(key.replace('CAMERA_PRODUCT', 'ATTACHMENT_RESETS')
                    .replace('FIRST_PERSON_MODEL_PREPARATION', 'SANDBOX_OBJECT_ATTACHMENT') for key in CONTROLS) + (
    'HALO2_REFERENCE_MATRIX_RESET', 'HALO2_VERIFY_MATRIX_RESET', 'HALO2_REFERENCE_WEAPON_MARKER_QUATERNION',
    'HALO2_REFERENCE_QUATERNION_MATRIX', 'HALO2_VERIFY_QUATERNION_MATRIX')


def physical(image, scratch):
    rng = random.Random(0x16b6b2)
    page, sp, base = 0x600ef000, 0x600ef800, 0x46a000
    constants = bytearray(4096)
    for at in (0x46a0d0, 0x46a0ec, 0x46a11c):
        constants[at-base:at-base+4] = image.read(at, 4)
    rows = []
    special = [0, 0x80000000, 1, 0x80000001, 0x007fffff, 0x00800000, 0x3f800000, 0xbf800000,
               0x7f800000, 0xff800000, 0x7fc01234, 0x7fc05678, 0x7f801234, 0xff805678, 0x7f7fffff, 0x00800001]
    for n in range(192):
        left, right = page + 0x100 + n % 4, page + 0x200 + (n // 4) % 4
        gp = [rng.getrandbits(32) for _ in range(8)]
        gp[3:6] = [right, sp, sp + 0xa0]
        gp[7] = left
        bank = bytearray(4096)
        fields = [rng.getrandbits(32) for _ in range(14)]
        if n % 3 == 0:
            fields = [special[(n+i) % 16] for i in range(14)]
        elif n % 3 == 1:
            fields = [struct.unpack('<I', struct.pack('<f', rng.uniform(-3., 3.)))[0] for _ in range(14)]
        if n < 4:
            fields[3:7] = [special[n]] * 4
        struct.pack_into('<7I', bank, left + 4 - page, *fields[:7])
        struct.pack_into('<7I', bank, right + 4 - page, *fields[7:])
        bank[sp-page-20:sp-page] = rng.randbytes(20)
        bank[sp-page+12:sp-page+116] = rng.randbytes(104)
        rows.append(dict(id=n, name=f'attachment-resets-{n}', entry=0x16b6b2, gp=gp,
                         eflags=0x202 | (rng.getrandbits(12) & 0xcd5),
                         xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in range(8)],
                         before_fp=[(0x7f, 0x27f, 0x37f)[n % 3] | ((n % 4) << 10),
                                    0x4100 | ((n % 8) << 11),
                                    0x1f80 | (((n >> 2) % 4) << 13) | (n & 63) | (0x8040 if n & 16 else 0)],
                         live_x87=[], matrix=0, source=0, max_steps=280, return_pc=0,
                         stop_before_entries=[0x16b6d1], banks=[dict(address=base, before=constants.hex()),
                                                                dict(address=page, before=bank.hex())]))
    result, proof = physical_original(image, rows, scratch, entries=(0x16b4e8, 0x144cb0, 0x144910),
        regions=((base, 4096), (page, 4096)),
        trace_calls=[dict(entry=at, arguments=0, gp=True, xmm=True) for at in (0x16b6be, 0x144cb3, 0x16b6cc)],
        trace_extended=True, preserve_x87_prefix=True, capture_boundary_x87=True)
    for row, end in zip(rows, result['cases'], strict=True):
        writes = [[w['instruction'], w['address'], w['before'], w['written']] for w in end['writes']]
        if (row['id'] != end['id'] or not end['completed'] or not end['live_x87_unchanged']
                or end.get('stopped_at') != 0x16b6d1 or end['boundary_gp'][4] != sp
                or [c['entry'] for c in end['calls']] != [0x16b6be, 0x144cb3, 0x16b6cc, 0x144cb3]):
            raise ValueError('Missing original marker reset pair ' + row['name'])
        if (len(writes) != 42 or [writes[i][:2] for i in (0, 1, 21, 22)] !=
                [[0x16b6be, sp-4], [0x144cb3, sp-8], [0x16b6cc, sp-4], [0x144cb3, sp-8]]):
            raise ValueError(f"Unexpected CALL sequence {row['name']} {writes!r}")
        row.update(final_gp=end['boundary_gp'], final_eflags=end['boundary_eflags'],
                   final_xmm=end['boundary_xmm'], final_fp=end['after_fp'], writes=writes)
    proof.update(scope='16B6B2 through both calls to 144CB0 and 144910, stopping before 16B6D1',
                 ordered_stores=sum(len(r['writes']) for r in rows))
    return rows, proof


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--sanitizers', action='store_true')
    args = parser.parse_args()
    if sha(args.xbe) != PIN:
        raise ValueError('Expected the original TU1.5 executable')
    sources = (TEST, 'tests/native_tu15_motion_transfer_common.hpp', *RUNTIME, *HEADERS,
               'tools/validate_native_tu15_prt_helpers.py', 'tools/validate_native_frame_camera_product_tu15.py',
               'tools/validate_native_frame_attachment_resets_tu15.py')
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as work:
        scratch = Path(work)
        report = dict(source_sha256={path: sha(ROOT / path) for path in sources}, scratch=work,
                      xbe_sha256=PIN, retained_large_artifacts=[], sanitizers=args.sanitizers)
        rows, report['physical'] = physical(Xbe(args.xbe), scratch)
        fixture, binary = scratch / 'cases.json', scratch / 'check'
        fixture.write_text(json.dumps(rows))
        command = [args.compiler, '-std=c++20', '-DHALO2_NATIVE_FRAME_TICK=1', '-DNDEBUG',
                   '-O1' if args.sanitizers else '-O3', '-fno-fast-math', '-frounding-math', '-ffp-contract=off',
                   '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-pthread',
                   '-I' + str(ROOT / 'include'), '-I' + str(ROOT / 'src'), '-I' + work,
                   *(str(ROOT / path) for path in (TEST, *RUNTIME)), '-o', str(binary)]
        if args.sanitizers:
            command.extend(('-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer'))
        report['compiler_command'] = command
        subprocess.run(command, check=True, timeout=420)
        clean = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_') or k == 'HALO2_TEST_SCRATCH'}
        report['modes'] = {}
        for control in ('', *SWITCHES):
            result = subprocess.run([binary, fixture, 'control' if control else 'direct'], timeout=120,
                                    capture_output=True, text=True, env={**clean, 'HALO2_NATIVE_FRAME_TICK_STATS': '1',
                                                                       **({control: '1'} if control else {})})
            if result.returncode:
                raise RuntimeError(result.stderr[-4000:])
            detail = report['modes'][control or 'direct'] = json.loads(result.stdout)
            match = re.search(r'Native frame attachment resets: ((?:[a-z_]+=\d+\s*)+)', result.stderr)
            if control:
                if match or detail['accepted']:
                    raise RuntimeError('Direct reset survived ' + control)
            else:
                if not match or detail['physical'] != len(rows) or not detail['faults']:
                    raise RuntimeError('Missing physical, refusal or accounting coverage ' + result.stderr)
                c = detail['statistics'] = {k: int(v) for k, v in re.findall(r'([a-z_]+)=(\d+)', match[1])}
                if (not all(c.values()) or c['calls'] != detail['accepted'] or
                        c['stores'] != 42 * c['calls'] or c['inputs'] != 5 * c['calls']):
                    raise RuntimeError('Attachment resets accounting mismatch')
        if {path: sha(ROOT / path) for path in sources} != report['source_sha256']:
            raise ValueError('Attachment resets source changed during validation')
    report['passed'] = not scratch.exists()
    if not report['passed']:
        raise RuntimeError('Attachment resets scratch directory remains')
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report['modes']['direct']))


if __name__ == '__main__':
    main()
