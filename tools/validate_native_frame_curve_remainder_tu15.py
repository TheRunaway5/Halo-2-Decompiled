#!/usr/bin/env python3
"""Check LiveSupport 37DC0A remainder against original TU1.5 x87 execution."""
import argparse
from collections import Counter
import json
import os
from pathlib import Path
import random
import struct
import sys
import tempfile
from types import SimpleNamespace
from unittest.mock import patch

import oracle_native_campaign_screen_lifecycle_tu15 as common
from research_mp_sandbox_update_functions import Xbe
from validate_native_collection_math_tu15 import PIN, ROOT, physical_original, sha
from validate_native_frame_camera_inputs_tu15 import STACK, build, digest, run, sources

RANGES = ((0x37dc0a, 24), (0x37d46c, 62), (0x331ecb, 140), (0x331f68, 7), (0x37d536, 96), (0x17f7c5, 5), (0x17f8e9, 5),
          (0x20e88c, 6), (0x17f790, 262))
PINS = ('8088b7440d6cc7538f718631ffbaa89472413b7ef6eb57849d8e0717443a3da2',
        '8258f4dcb449c40f1902f3995b26e59446f730c1a0436e9b9391fb39142eec4d',
        'f8fd850b8d9e9fbce44ba1c4aebf076ddd1527ef2f8386fac634b8ffb275180a',
        'ded8c9e4660670bcd7499da0525dfaa6827ce60e227ab2b4096857f1dc9ddaca',
        '013b05e446427819bcab44105cf94ca5d55505e38971a733c067f4777fc43c29',
        '5d9e35f780eb939f95d8a628ac0e1c2220515dfa7156a67793d0b4bef3d30d80',
        '036cf02ec6d9de5965101ac4549337cacf843e3477d6f7d109baa143187469e3',
        'ad11ff3f09c0684035e92026173fdc9b7d7269aeb850a2b9d1cc3c68e74f8dc0',
        '4f3fc49be682d007a339b21e37b6286cb82041bb9ba20fd58d22d2a6a1ccbb25')
BANKS = (STACK, 0x46a000, 0x46e000, 0x477000, 0x48c000, 0x48d000)
METHODS = (0x331f68, 0x37dc14)
SPECIAL = (0, 0x80000000, 1, 0x80000001, 0x007fffff, 0x80800000,
           0x3f800000, 0xbf800000, 0x7f7fffff, 0xff7fffff,
           0xbfaaaaab, 0x3effffff, 0x4affffff, 0x3f000000, 0x3fffffff)


def extended(bits):
    sign = (bits >> 16) & 0x8000
    exponent = (bits >> 23) & 255
    mantissa = bits & 0x7fffff
    if exponent == 255:
        raise ValueError('Nonfinite test input')
    if not exponent and not mantissa:
        return struct.pack('<QH', 0, sign).hex()
    if exponent:
        mantissa |= 1 << 23
    shift = 64 - mantissa.bit_length()
    bias = 0x3fff + max(exponent, 1) - 127 - (shift - 40)
    return struct.pack('<QH', mantissa << shift, sign | bias).hex()


def samples(image, count):
    constants = {page: bytearray(4096) for page in BANKS[1:]}
    for at, length in ((0x46ecb4, 16), (0x46ecd0, 4), (0x48c8cc, 80), (0x48d4f4, 4),
                       (0x46a590, 4), (0x46a0c4, 4), (0x46a0d0, 4), (0x46a1d0, 8), (0x4772a8, 1024)):
        offset = at & 4095
        constants[at - offset][offset:offset + length] = image.read(at, length)
    output = []
    for i in range(count):
        rng = random.Random(0x37dc0a00 + i)
        numerator = SPECIAL[i % 32] if i % 32 < len(SPECIAL) else rng.randrange(0x7f800000) | (i % 2 << 31)
        for mode, site in (('periodic', 0x17f7c5), ('transition', 0x17f8e9)):
            stack = bytearray(rng.randbytes(4096))
            gp = [rng.getrandbits(32) for _ in range(8)]
            gp[4] = STACK + 0x900 + 4 * (i % 61)
            struct.pack_into('<3I', stack, gp[4] - STACK, site + 5, 0, 0)
            fp = [(0x7f, 0x27f, 0x37f)[i % 3] | ((i % 4) << 10),
                  0x4100 | ((i % 8) << 11) | (i & 63),
                  0x1f80 | (((i // 4) % 4) << 13) | (0, 0x8040, 0x40, 0x8000)[(i // 16) % 4] | (i & 63)]
            xmm = [[rng.getrandbits(32) for _ in range(4)] for _ in range(8)]
            banks = {STACK: stack, **constants}
            output.append(dict(id=len(output), name=f'{mode}-{i}', mode=mode, numerator=numerator, entry=0x37dc0a,
                               stop_before_entries=[site + 5], gp=gp, eflags=0x202 | (rng.getrandbits(12) & 0x8d5),
                               xmm=xmm, live_x87=[extended(0x3f800000), extended(numerator)], before_fp=fp,
                               return_pc=site + 5, matrix=0, source=0, max_steps=160, strict_writes=True,
                               banks=[dict(address=a, before=b.hex()) for a, b in banks.items()]))
        magnitude = numerator & 0x7fffffff
        phase = numerator if not magnitude or 0x00800000 <= magnitude < 0x7c800000 else (
            rng.randrange(0x00800000, 0x7c800000) | ((i % 2) << 31))
        gp = [rng.getrandbits(32) for _ in range(8)]
        gp[0], gp[2], gp[4] = 8, phase, STACK + 0x940 + 4 * (i % 63)
        stack = rng.randbytes(4096)
        head = struct.unpack_from('<3I', stack, gp[4] - STACK)
        banks = {STACK: stack, **constants}
        output.append(dict(id=len(output), name=f'wheel-{i}', mode='wheel', numerator=phase,
                           entry=0x20e88c, stop_before_entries=[0x20e892], gp=gp,
                           eflags=0x202 | (rng.getrandbits(12) & 0x8d5), xmm=xmm, live_x87=[], before_fp=fp,
                           return_pc=head[0], matrix=head[1], source=head[2], max_steps=240, strict_writes=True,
                           banks=[dict(address=a, before=b.hex()) for a, b in banks.items()]))
    return output


def instructions(code, start):
    # The method table has two permitted targets. Do not infer a fallthrough
    # from the indirect jump into the other CRT domains.
    end = start + dict(RANGES)[start]
    sites = []
    while start < end:
        sites.append(start)
        start += code.at(start).size
    if start != end:
        raise ValueError('Unaligned CRT range')
    return SimpleNamespace(code=sites)


def metadata(image, original=common.metadata):
    table = original(image)
    status = {0x331f01, 0x331f19}
    # FNSTSW stores the entire word. LEAVE reads the saved EBP.
    for site in table['sites']:
        pc = site['instruction']
        if pc in status:
            operand, = site['operands']
            if operand['bytes'] != 2:
                raise ValueError('Wrong FNSTSW width')
            operand.update(read=False, write=True)
            status.remove(pc)
        if pc == 0x37d499 and not site['operands']:
            site['operands'].append(dict(base=5, index=-1, scale=1, displacement=0, bytes=4, read=True, write=False))
    if status:
        raise ValueError('Missing x87 status store')
    return table


def compare(row, expected, actual, traced, totals):
    name = row['name']
    wheel = row['mode'] == 'wheel'
    if (expected['id'] != row['id'] or not expected['completed'] or
            expected['stopped_at'] != row['stop_before_entries'][0] or
            actual['pc'] != (0x17f893 if wheel else 0x37d49a)):
        raise ValueError(f'{name} wrong continuation')
    for key, source in (('gp', 'boundary_gp'), ('flags', 'boundary_eflags'),
                        ('xmm', 'boundary_xmm'), ('fp', 'after_fp')):
        if actual[key] != expected[source]:
            raise ValueError(f'{name} {key} native {actual[key]} original {expected[source]}')
    if expected['boundary_x87'] != ([] if wheel else [actual['fraction']]):
        raise ValueError(f'{name} wrong extended result')
    zero = (row['numerator'] & 0x7fffffff) == 0
    children = [0x37dc0a]
    children.extend([0x331ecb, METHODS[0 if zero else 1], 0x37d536])
    if [call['entry'] for call in expected['calls']] != children:
        raise ValueError(f"{name} wrong original method {[hex(c['entry']) for c in expected['calls']]}")
    writes = [[w['address'], w['before'], w['written']] for w in expected['writes']]
    if len(writes) != (21 if wheel else 12) or actual['count'] != len(writes) or (traced and actual['stores'] != writes):
        raise ValueError(f'{name} stores {len(writes)} serial {actual["count"]} direct {actual["stores"]}')
    for old, bank in zip(row['banks'], expected['banks'], strict=True):
        if bank['address'] != old['address'] or bank['after'] != (
                actual['stack'] if bank['address'] == STACK else old['before']):
            raise ValueError(f'{name} bank {bank["address"]:x}')
    totals[row['mode']] += 1
    totals['zero'] += zero
    totals['instructions'] += expected['original_instructions']
    totals['stores'] += len(writes)
    totals['traced_stores'] += len(actual['stores'])


def fingerprints():
    paths = sources()
    for name in ('tools/validate_native_frame_curve_remainder_tu15.py', 'tests/native_tu15_frame_curve_remainder.inc',
                 'src/physics/runtime/native_tu15_update_queries.hpp',
                 'src/rendering/effects/native_tu15_live_support_curve_17f8a0.hpp',
                 'src/physics/vehicles/native_tu15_frame_vehicle_contact.hpp',
                 'src/physics/vehicles/native_tu15_frame_steering_power.hpp',
                 'src/physics/vehicles/native_tu15_vehicle_wheel_curve_20e84a.hpp',
                 'tools/native_vehicle_wheel_curve_20e84a_replacements.py'):
        paths[name] = sha(ROOT/name)
    return paths


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe', required=True, type=Path)
    parser.add_argument('--report', required=True, type=Path)
    parser.add_argument('--compiler', default='clang++')
    parser.add_argument('--count', type=int, default=128)
    parser.add_argument('--trace-direct', action='store_true')
    parser.add_argument('--sanitizers', action='store_true')
    args = parser.parse_args()
    if args.count < 4 or sha(args.xbe) != PIN:
        raise ValueError('Expected original Xbox TU1.5 and at least four inputs')
    image = Xbe(args.xbe)
    if tuple(digest(image.read(a, length)) for a, length in RANGES) != PINS:
        raise ValueError('Changed TU1.5 curve input or remainder owner')
    report = dict(passed=False, argv=sys.argv, source_sha256=fingerprints(), xbe=PIN,
                  scope='Actual 37DC0A after both authored curve CALLs through RET, including 331ECB, the chosen '
                        'method, controls, x87 result, register changes, stack bytes and ordered writes when traced.',
                  ranges=RANGES, pins=PINS, retained_large_artifacts=[])
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as folder:
        work = Path(folder)
        try:
            rows = samples(image, args.count)
            report['input_sha256'] = digest(json.dumps(rows, sort_keys=True).encode())
            binary, report['command'] = build(args, work)
            result = run(binary, rows)
            report['result_sha256'] = digest(json.dumps(result, sort_keys=True).encode())
            checks = report['controls'] = {}
            for switch in ('', 'REFERENCE_FRAME_CURVE_REMAINDER', 'REFERENCE_UPDATE_QUERIES', 'VERIFY_UPDATE_QUERIES',
                           'REFERENCE_LIVE_SUPPORT_CURVE_17F8A0', 'REFERENCE_VEHICLE_X87_DISPATCH_331ECB',
                           'REFERENCE_FRAME_GATHER', 'REFERENCE_NATIVE_FRAME_TICK', 'REFERENCE_WRITE_DISPATCH',
                           'REFERENCE_INSTRUCTION_CALLBACKS', 'INSTRUCTION_CENSUS'):
                subset = rows[:12]
                values = [item['refusals'] for item in run(binary, subset, switch)]
                if values != [2 if switch else (21 if row['mode'] == 'wheel' else 25) for row in subset]:
                    raise ValueError(f'Wrong controls {switch} {values}')
                checks[switch or 'default'] = sum(values)
            for switch in ('REFERENCE_FRAME_WHEEL_CURVE', 'REFERENCE_VEHICLE_EXPLICIT_CALLS', 'REFERENCE_PHANTOM_REMAP'):
                values = [item['refusals'] for item in run(binary, rows[2:12:3], switch)]
                if values != [2] * 4:
                    raise ValueError(f'Wrong controls {switch} {values}')
                checks[switch] = sum(values)
            with patch.object(common, 'complete_body', instructions), patch.object(common, 'metadata', metadata):
                original, _ = physical_original(image, rows, work,
                    entries=tuple(a for a, _ in RANGES[:5] + RANGES[-2:]), regions=tuple((base, 4096) for base in BANKS),
                    trace_calls=[dict(entry=pc, arguments=0, gp=True, xmm=True)
                                 for pc in (0x37dc0a, 0x331ecb, *METHODS, 0x37d536)],
                    trace_extended=True, capture_boundary_x87=True)
            totals = report['totals'] = Counter()
            for row, expected, actual in zip(rows, original['cases'], result, strict=True):
                compare(row, expected, actual, args.trace_direct, totals)
            if fingerprints() != report['source_sha256'] or sha(args.xbe) != PIN:
                raise ValueError('Changed inputs during test')
            report['passed'] = True
            print(json.dumps(totals))
        finally:
            args.report.write_text(json.dumps(report, indent=2)+'\n')


if __name__ == '__main__':
    main()
