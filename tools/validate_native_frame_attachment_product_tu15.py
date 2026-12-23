#!/usr/bin/env python3
"""Compare the 16B6E6 in-place attachment matrix with the checked World service and physical i386."""
import argparse
import json
import os
from pathlib import Path
import random
import re
import struct
import subprocess
import tempfile
from unittest.mock import patch

import oracle_native_campaign_screen_lifecycle_tu15 as common
from validate_native_frame_camera_product_tu15 import ROOT, CONTROLS, RUNTIME
from validate_native_node_rebuild_transfer_tu15 import PIN, Xbe, physical_original, sha

TEST = 'tests/native_tu15_frame_attachment_product_tests.cpp'
HEADERS = ('src/gameplay/objects/native_tu15_frame_gather.hpp',
           'src/gameplay/objects/native_tu15_sandbox_object_attachment.hpp',
           'src/gameplay/objects/native_tu15_sandbox_object_attachment_systems.hpp',
           'src/gameplay/weapons/native_tu15_effect_transform_product.hpp',
           'src/gameplay/weapons/native_weapon_marker_math_tu15_internal.hpp',
           'src/physics/runtime/native_tu15_frame_gather_kernel.hpp',
           'src/physics/runtime/native_tu15_frame_marker_product.hpp',
           'src/physics/runtime/native_tu15_matrix_leaves.hpp',
           'src/physics/runtime/native_tu15_object_tick.hpp',
           'src/physics/runtime/native_tu15_required_owner_policy.hpp',
           'src/physics/runtime/physics_world_runtime_internal.hpp',
           'src/physics/runtime/physics_contact_runtime_internal.hpp',
           'src/runtime/source_runtime_write_protection.inc',
           'include/halo2/source_runtime_write_protection.hpp')
SWITCHES = tuple(key.replace('CAMERA_PRODUCT', 'ATTACHMENT_PRODUCT')
                    .replace('FIRST_PERSON_MODEL_PREPARATION', 'SANDBOX_OBJECT_ATTACHMENT') for key in CONTROLS)


def physical(image, scratch):
    rng = random.Random(0x16b6e6)
    page, sp, marker, left = 0x600ef000, 0x600ef800, 0x600ef100, 0x600ef300
    output = sp + 0x40
    rows = []
    special = [0, 0x80000000, 1, 0x80000001, 0x007fffff, 0x00800000, 0x3f800000, 0xbf800000,
               0x7f800000, 0xff800000, 0x7fc01234, 0x7fc05678, 0x7f801234, 0xff805678, 0x7f7fffff, 0x00800001]
    for n in range(192):
        gp = [rng.getrandbits(32) for _ in range(8)]
        gp[3:6] = [marker, sp, sp + 0xa0]
        node = (0, 1, 31, 127, 128, 255, 12, 73)[n % 8]
        source = left + n % 4
        fields = ([special[(i+n) % len(special)] for i in range(26)] if n % 3 == 0 else
                  [rng.getrandbits(32) for _ in range(26)])
        bank = bytearray(4096)
        bank[marker - page + 2] = node
        struct.pack_into('<I', bank, sp - page + 0xac, source - 12 - node * 52)
        struct.pack_into('<13I', bank, source - page, *fields[:13])
        struct.pack_into('<13I', bank, output - page, *fields[13:])
        rows.append(dict(id=n, name=f'attachment-product-{n}', entry=0x16b6d1,
                         node=node, source_address=source, fields=fields, gp=gp,
                         eflags=0x202 | (rng.getrandbits(12) & 0xcd5),
                         xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in range(8)],
                         before_fp=[(0x7f, 0x27f, 0x37f)[n % 3] | ((n % 4) << 10),
                                    0x4100 | ((n % 8) << 11),
                                    0x1f80 | (((n >> 2) % 4) << 13) | (n & 63) | (0x8040 if n & 16 else 0)],
                         live_x87=[], matrix=0, source=0, max_steps=110, return_pc=0,
                         stop_before_entries=[0x16b6eb], banks=[dict(address=page, before=bank.hex())]))
    # Capstone reports MOVHPS m64,xmm as a read. Authenticate each actual
    # destination instruction before correcting the observer metadata.
    metadata = common.metadata

    def matrix_metadata(original):
        table = metadata(original)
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

    with patch.object(common, 'metadata', matrix_metadata):
        result, proof = physical_original(image, rows, scratch, entries=(0x16b4e8, 0x145560), regions=((page, 4096),),
            trace_calls=[dict(entry=0x16b6e6, arguments=0, gp=True, xmm=True)], trace_extended=True,
            preserve_x87_prefix=True, capture_boundary_x87=True)
    for row, end in zip(rows, result['cases'], strict=True):
        if (row['id'] != end['id'] or not end['completed'] or not end['live_x87_unchanged']
                or end.get('stopped_at') != 0x16b6eb or [c['entry'] for c in end['calls']] != [0x16b6e6]
                or end['boundary_gp'][0:3] != [output, row['source_address'], output] or end['boundary_gp'][4] != sp):
            raise ValueError('Missing original attachment product ' + row['name'])
        writes = [[w['instruction'], w['address'], w['before'], w['written']] for w in end['writes']]
        if len(writes) != 11 or writes[0][:2] != [0x16b6d7, sp - 4] or writes[1][:2] != [0x16b6e6, sp - 8]:
            raise ValueError(f"Unexpected PUSH/CALL sequence {row['name']} {writes!r}")
        row.update(final_gp=end['boundary_gp'], final_eflags=end['boundary_eflags'],
                   final_xmm=end['boundary_xmm'], final_fp=end['after_fp'], writes=writes)
        del row['banks']
    proof.update(scope='16B6D1 through 145560 returning to 16B6EB',
                 flags='Physical IMUL comparison excludes architecturally undefined SF ZF AF PF. '
                       'The checked owner comparison includes all flags.',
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
               'tools/validate_native_frame_attachment_product_tu15.py')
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
            match = re.search(r'Native frame attachment product: ((?:[a-z_]+=\d+\s*)+)', result.stderr)
            if control:
                if match or detail['accepted']:
                    raise RuntimeError('Direct composition survived ' + control)
            else:
                if not match or detail['physical'] != len(rows) or not detail['faults']:
                    raise RuntimeError('Missing physical, refusal or accounting coverage ' + result.stderr)
                c = detail['statistics'] = {k: int(v) for k, v in re.findall(r'([a-z_]+)=(\d+)', match[1])}
                if (not all(c.values()) or c['calls'] != detail['accepted'] or
                        c['stores'] != 11 * c['calls'] or c['inputs'] != 2 * c['calls']):
                    raise RuntimeError('Attachment product accounting mismatch')
        if {path: sha(ROOT / path) for path in sources} != report['source_sha256']:
            raise ValueError('Attachment product source changed during validation')
    report['passed'] = not scratch.exists()
    if not report['passed']:
        raise RuntimeError('Attachment product scratch directory remains')
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report['modes']['direct']))


if __name__ == '__main__':
    main()
