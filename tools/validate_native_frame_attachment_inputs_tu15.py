#!/usr/bin/env python3
"""Compare 16B567 and 16B587 with their original Xbox TU1.5 instruction streams."""
import argparse
from collections import Counter
import json
import os
from pathlib import Path
import random
import struct
import sys
import tempfile

from research_mp_sandbox_update_functions import Xbe
from validate_native_collection_math_tu15 import PIN, ROOT, physical_original, sha
from validate_native_frame_camera_inputs_tu15 import STACK, DATA, CONSTANT, build, digest, run, sources

RANGES = ((0x16b561, 0x16b591), (0xb87b0, 0xb87cd), (0x1e1620, 0x1e16dc),
          (0x110fc0, 0x110ffb), (0x1e1920, 0x1e1972))
PINS = ('d077d3350b720dbf20f5e55127b7543f84bc8c1b62fb5e7d095c9b762ebe41a9',
        'e81b788d5efda0725627ffaf4154c7fc83bf9f11f01602f1dbe7e30ce22f7525',
        'c6e2223384ffa66a4d02110a4f1ab755944f9d0b0722f93b950f2dd24c35c745',
        '1f87a43b312cbcab14589109562fbac11538c60efba7ba44208cea4057c30e47',
        '909f6fbde947ca51effe0b244756583d66a95ae505200230da0da2bb49403eee')
CHILD = {'presence': 0xb87b0, 'weight': 0x1e1620}


def inputs(count):
    rows = []
    for i in range(count):
        rng = random.Random(0x16b56100 + i)
        top = STACK + 0x800 + 4 * (i % 16)
        flags = 0x202 | (rng.getrandbits(12) & 0x8d5)
        fp = [(0x7f, 0x27f, 0x37f)[i % 3] | ((i % 4) << 10),
              0x4100 | ((i % 8) << 11) | (i & 63),
              0x1f80 | (((i // 4) % 4) << 13) | (0, 0x8040, 0x40, 0x8000)[(i // 16) % 4] | (i & 63)]
        xmm = [[rng.getrandbits(32) for _ in range(4)] for _ in range(8)]
        manager = 0x200 + (i % 13)
        transition = 0x400 + (i % 17)
        data = bytearray(rng.randbytes(4096))
        constants = bytearray(4096)
        for offset, constant in ((0xd0, 1.), (0x11c, 2.), (0xe4, 3.), (0x110, 10.), (0x108, 15.), (0x10c, 6.)):
            struct.pack_into('<f', constants, offset, constant)
        # Each of the three tests is the first failure in a separate case.
        for j, (offset, width) in enumerate(((0x68, 4), (0, 4), (6, 2))):
            v = (1 << (8 * width)) - 1
            val = v if i % 4 == j else rng.randrange(v)
            data[manager + offset:manager + offset + width] = val.to_bytes(width, 'little')
        elapsed = (0, 1, 127, 128, 255, rng.randrange(256))[i % 6]
        duration = (1, 2, 15, 127, 128, 255, rng.randrange(1, 256))[(i // 2) % 7]
        curve = (0, 1, 2, 3, 4, 5, 127, 128, 255)[i % 9]
        data[transition:transition+3] = bytes((elapsed, duration, curve))
        banks = [(STACK, rng.randbytes(4096)), (DATA, data), (CONSTANT, constants)]
        for mode, at in [('presence', 0x16b567), ('weight', 0x16b587)]:
            gp = [rng.getrandbits(32) for _ in range(8)]
            gp[3:7] = [DATA + transition - 0x80, top, top + 0xa0, DATA + manager - 0x14]
            gp[0] = DATA + (manager if mode == 'presence' else transition)
            head = struct.unpack_from('<3I', banks[0][1], top-STACK)
            rows.append(dict(id=len(rows), name=f'{mode}-{i}', mode=mode, curve=curve, entry=at, stop_pc=at+5,
                             gp=gp, eflags=flags, xmm=xmm, live_x87=[], before_fp=fp,
                             return_pc=head[0], matrix=head[1], source=head[2], max_steps=128,
                             strict_writes=True, banks=[dict(address=k, before=b.hex()) for k,b in banks]))
    return rows


def compare(row, expected, actual, traced, totals):
    mode, name = row['mode'], row['name']
    writes = [[w['address'], w['before'], w['written']] for w in expected['writes']]
    calls = [CHILD[mode]]
    if mode == 'weight' and row['curve'] in (1, 2):
        calls.append(0x110fc0 if row['curve'] == 1 else 0x1e1920)
        totals['nested'] += 1
    if [call['entry'] for call in expected['calls']] != calls:
        raise ValueError(f'{name} child entry')
    if not expected['live_x87_unchanged'] or expected['boundary_x87']:
        raise ValueError(f'{name} live x87')
    for key, source in [('gp', 'boundary_gp'), ('flags', 'boundary_eflags'), ('xmm', 'boundary_xmm'), ('fp', 'after_fp')]:
        if actual[key] != expected[source]:
            raise ValueError(f'{name} {key} native {actual[key]} original {expected[source]}')
    if len(writes) != len(calls) or actual['count'] != len(calls) or (traced and actual['stores'] != writes):
        raise ValueError(f'{name} write trace')
    for bank, old in zip(expected['banks'], row['banks'], strict=True):
        if bank['address'] != old['address'] or bank['after'] != (
                actual['stack'] if bank['address'] == STACK else old['before']):
            raise ValueError(f'{name} bank {bank["address"]:x}')
    if mode == 'presence':
        exit_pc = 0xb87c9 if expected['boundary_gp'][0] else 0xb87cc
        totals['active'] += expected['boundary_gp'][0]
    else:
        exit_pc = 0x1e16c0 if expected['boundary_eflags'] & 1 == 0 and expected['boundary_xmm'][0][0] == 0 and not expected['boundary_eflags'] & 0x40 else 0x1e16c9
    if actual['pc'] != exit_pc:
        raise ValueError(f'{name} cursor {actual["pc"]:x} expected {exit_pc:x}')
    totals[mode] += 1
    totals['instructions'] += expected['original_instructions']
    totals['stores'] += len(writes)
    totals['traced_stores'] += len(actual['stores'])


def fingerprints():
    paths = sources()
    for name in ('tools/validate_native_frame_attachment_inputs_tu15.py', 'tests/native_tu15_frame_attachment_inputs.inc'):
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
    if args.count < 1 or sha(args.xbe) != PIN:
        raise ValueError('Expected original Xbox TU1.5 and positive sample count')
    image = Xbe(args.xbe)
    if tuple(digest(image.read(a, b-a)) for a, b in RANGES) != PINS:
        raise ValueError('Changed attachment producer')
    report = dict(passed=False, argv=sys.argv, source_sha256=fingerprints(), xbe=PIN, regions=RANGES,
                  pins=PINS, retained_large_artifacts=[])
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as folder:
        work = Path(folder)
        try:
            rows = inputs(args.count)
            # Original has the table in its text mapping. Mount only that table for the native test.
            table = dict(address=0x1e16cc, before=image.read(0x1e16cc, 16).hex())
            host = [dict(row, banks=row['banks']+[table]) for row in rows]
            report['input_sha256'] = digest(json.dumps(host, sort_keys=True).encode())
            binary, report['command'] = build(args, work)
            result = run(binary, host)
            report['result_sha256'] = digest(json.dumps(result, sort_keys=True).encode())
            checks = report['controls'] = {}
            for switch in ('', 'REFERENCE_FRAME_ATTACHMENT_INPUTS', 'REFERENCE_FRAME_FIRST_PERSON_MODELS',
                           'REFERENCE_OBJECT_ANIMATION', 'REFERENCE_TRANSITION_FRACTION', 'VERIFY_TRANSITION_FRACTION',
                           'REFERENCE_SANDBOX_OBJECT_ATTACHMENT', 'VERIFY_SANDBOX_OBJECT_ATTACHMENT',
                           'REFERENCE_SMOOTH_CURVES', 'VERIFY_SMOOTH_CURVES',
                           'REFERENCE_FRAME_GATHER', 'REFERENCE_NATIVE_FRAME_TICK', 'REFERENCE_WRITE_DISPATCH',
                           'REFERENCE_FIRST_PERSON_MODEL_PREPARATION', 'VERIFY_FIRST_PERSON_MODEL_PREPARATION',
                           'REFERENCE_INSTRUCTION_CALLBACKS', 'INSTRUCTION_CENSUS'):
                values = [r['refusals'] for r in run(binary, host[:2], switch)]
                if values != ([2, 2] if switch else [15, 17]):
                    raise ValueError(f'Wrong controls {switch} {values}')
                checks[switch or 'default'] = sum(values)
            original, _ = physical_original(image, rows, work, entries=(0x16b4e8, 0xb87b0, 0x1e1620, 0x110fc0, 0x1e1920),
                regions=tuple((b, 4096) for b in (STACK, DATA, CONSTANT)),
                trace_calls=[dict(entry=pc, arguments=0, gp=True, xmm=True) for pc in (*CHILD.values(), 0x110fc0, 0x1e1920)],
                trace_extended=True, capture_boundary_x87=True)
            totals = report['totals'] = Counter()
            for row, expected, actual in zip(rows, original['cases'], result, strict=True):
                compare(row, expected, actual, args.trace_direct, totals)
            if fingerprints() != report['source_sha256'] or sha(args.xbe) != PIN:
                raise ValueError('Changed inputs during test')
            report['passed'] = True
            print(json.dumps(totals))
        except Exception as exc:
            report['error'] = str(exc)
            raise
        finally:
            args.report.write_text(json.dumps(report, indent=2)+'\n')


if __name__ == '__main__':
    main()
