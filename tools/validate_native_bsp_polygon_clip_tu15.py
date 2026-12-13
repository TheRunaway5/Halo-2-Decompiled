#!/usr/bin/env python3
"""Compare the TU1.5 signed 2D clip with the unchanged i386 routine."""

import argparse
from copy import deepcopy
from hashlib import sha256
import json
import os
from pathlib import Path
import random
import struct
import subprocess

from generate_physics_live_support_tu15 import complete_body
from oracle_sandbox_first_person_hardware_tu15 import execute
from oracle_smg_firing_1_1 import Xbe, _Code
from research_mp_sandbox_update_functions import NEW_DEFAULT, NEW_PIN
from validate_native_bsp_surface_scan_tu15 import DRIVER
from validate_native_tu15_crt_divide import ABI_KEYS, fixture as initial_abi


ENTRY, CHILD, CALL, RESUME = 0x2439e0, 0x32a660, 0x2439eb, 0x2439f0
SOURCE = Path('src/physics/runtime/native_bsp_polygon_clip.hpp')
BODY_BYTES = 'e78f16541fda9733694925e183f6837c151a2f3aec79f8f1cdb678146a826a92'
REPEAT_SITES = {0x243a21, 0x243a28, 0x243d18, 0x243d1f, 0x243d51}


def fixture(image, index):
    case = initial_abi(index, ENTRY, 0, 0)
    rng = random.Random(ENTRY + index)
    kind, floating = divmod(index, 4)
    source, target, plane, mask, crossing = 0x1111000, 0x1111800, 0x1112000, 0x1112010, 0x1112020
    if kind in (4, 5, 12):
        target = source
    abi = case['entry_abi']
    abi['gp'][2] = target
    abi['eflags'] &= ~0x400
    if kind == 12:
        abi['eflags'] |= 0x400
    abi['x87_control_word'] = (0x27f, 0x37f, 0x77f, 0xb7f)[floating]
    stack = abi['gp'][4]
    square = [(-2, -2), (2, -2), (2, 2), (-2, 2)]
    # Crossing, wholly kept, wholly rejected, capacity exhaustion, aliases,
    # near-duplicate first/last, boundary vertices, and zero/negative counts.
    contours = {
        6: [(0, 0), (0, 0.125), (2, 2), (2, -2), (0, 0)],
        7: [(1, 1), (1, 1.125), (2, 2), (2, -2), (1, 1)],
        8: [(1, 1), (-1, 1), (2, 2), (1, 1), (2, -2)],
        9: [(0, 0), (0, 2), (0, -2)],
        10: [(2, 2), (2, -2)],
        11: [(-2, 0), (2, 0), (2, 0.25), (-2, 0.25)],
        13: [(0, 1), (-1, 1.125), (1, 1), (0, 1.125), (2, 2)],
        14: [(0, 0), (0.5, 0), (2, 0.25), (0.5, 0.25), (0, 0.25)],
        15: [(1, float('nan')), (-1, 1), (2, 2), (0, -1)],
        16: [(-1, -1), (1, 1), (1, 1.125), (-1, -1.125)],
    }
    points = contours.get(kind, square)
    count = {17: 0, 18: -1, 19: 0}.get(kind, len(points))
    width = {3: 1, 5: 0, 19: 1, 20: 0, 21: 1}.get(kind, 20)
    threshold = {1: -4, 2: 4, 5: -4, 12: -4, 19: -4, 20: -4}.get(kind, 0)
    coefficients = (1, 0, threshold) if kind != 14 else (0, 1, 0.125)
    epsilon = 0.25 if kind in (6, 7, 8, 11, 13, 14, 16) else 0.0
    supply_mask = kind not in (2, 6, 10, 17)
    supply_crossing = kind not in (4, 7, 15, 17)
    params = (case['return_address'], count & 0xffff, source, plane, width,
              mask if supply_mask else 0, crossing if supply_crossing else 0,
              struct.unpack('<I', struct.pack('<f', epsilon))[0])
    stack_payload = rng.randbytes(0x1600) + struct.pack('<8I', *params)
    geometric = bytearray(rng.randbytes(0x1200))
    base = 0x1110f00
    for n, point in enumerate(points):
        struct.pack_into('<ff', geometric, source - base + 8*n, *point)
    struct.pack_into('<3f', geometric, plane-base, *coefficients)
    if kind == 22:
        # Cancellation at adjacent binary32 values reaches the exact
        # noninterpolating transition. Keep its authored binary32 words.
        struct.pack_into('<8I', geometric, source-base, 0xbf7fffff, 0x3f7fffff, 0x02081cea, 0x006ce3ee,
                         0xbf800000, 0x02081cea, 0x006ce3ee, 0x006ce3ee)
        struct.pack_into('<3I', geometric, plane-base, 0xbf800000, 0xbf800000, 0x82081cea)
    struct.pack_into('<I', geometric, mask-base, (0, 3, 0x55555555, 0xffffffff)[kind%4])
    case['initial_banks'] = [
        dict(address=stack - 0x1600, hex=stack_payload.hex()),
        dict(address=base, hex=geometric.hex()),
        dict(address=0x46a0d0, hex=image.read(0x46a0d0, 4).hex()),
    ]
    return case


def physical(scratch, inputs, boundaries):
    image = Xbe(NEW_DEFAULT)
    assert sha256(image.data).hexdigest() == NEW_PIN
    code = _Code(image, '.text')
    parent = sorted(complete_body(code, ENTRY).code)
    assert len(parent) == 286
    assert sha256(b''.join(code.at(pc).bytes for pc in parent)).hexdigest() == BODY_BYTES
    all_sites = set(parent) | set(complete_body(code, CHILD).code)
    paired = dict(address_map={}, entries={f'{pc:x}': pc for pc in all_sites},
                  instruction_map={f'{pc:x}': pc for pc in all_sites})
    cases = [fixture(image, index) for index in inputs]

    def observe(rows, label):
        return execute(dict(image='1.5', cases=rows), paired, scratch / label)

    result = observe(cases, 'original')
    for case in result['cases']:
        case['children'] = []
    if boundaries:
        before = observe([dict(case, exit_entry=CALL) for case in cases], 'stack-probe-call')
        after = observe([dict(case, exit_entry=RESUME) for case in cases], 'stack-probe-return')
        result['single_stepped_original_instructions'] += (
            before['single_stepped_original_instructions'] + after['single_stepped_original_instructions'])
        for case, prefix, returned in zip(result['cases'], before['cases'], after['cases'], strict=True):
            entry = deepcopy(prefix['exit'])
            entry['gp'][4] -= 4
            writes = returned['writes'][len(prefix['writes']):]
            push, *writes = writes
            assert (push['instruction'], push['address'], push['written']) == (
                CALL, entry['gp'][4], struct.pack('<I', RESUME).hex())
            assert returned['instructions'][len(prefix['instructions']):len(prefix['instructions'])+2] == [CALL, CHILD]
            assert case['instructions'][case['instructions'].index(CALL) + 1] == CHILD
            case['children'].append(dict(site=CALL, target=CHILD, entry=entry, exit=returned['exit'], writes=writes))
        faults = []
        for site in (0x243a21, 0x243d18, 0x243d51):
            seen = set()
            for original, reference in zip(cases, result['cases'], strict=True):
                backward = bool(original['entry_abi']['eflags'] & 0x400)
                count = sum(event['instruction'] == site for event in reference['writes'])
                if count < 2 or backward in seen:
                    continue
                seen.add(backward)
                for committed in (0, 1, count - 1):
                    if committed == 1 and count == 2:
                        continue
                    faults.append((reference, dict(original, id=100+len(faults), exit_entry=site,
                                                   stop_occurrence=committed+1)))
        if faults:
            prefixes = observe([request for _, request in faults], 'repeat-prefixes')
            result['single_stepped_original_instructions'] += prefixes['single_stepped_original_instructions']
            for (reference, request), prefix in zip(faults, prefixes['cases'], strict=True):
                site = request['exit_entry']
                committed = request['stop_occurrence'] - 1
                assert sum(event['instruction'] == site for event in prefix['writes']) == committed
                assert prefix['exit']['gp'][1] > 0
                prefix.update(children=reference['children'], denied_write=prefix['exit']['gp'][7],
                              rep_prefix_committed=committed)
                prefix['instructions'].append(site)
                result['cases'].append(prefix)
    for case in result['cases']:
        case['instructions'] = [pc for pc in case['instructions'] if pc in parent]
        case['writes'] = [store for store in case['writes'] if store['instruction'] in parent]
    return result, parent


def test(scratch, result, compiler):
    source = DRIVER.read_text().replace('native_tu15_vehicle_component_shapes', 'native_bsp_polygon_clip')
    source = source.replace('Vehicle refresh', 'BSP polygon clip').replace('vehicle component', 'BSP polygon clip')
    source = source.replace(
        '    services.instruction = [&](Word site) { instructions.push_back(site); };',
        '    unsigned repeat = 0;\n'
        '    services.instruction = [&](Word site) {\n'
        '        instructions.push_back(site);\n'
        '        if (request.contains("denied_write") && site == request.at("exit_entry") &&\n'
        '            ++repeat == request.at("stop_occurrence"))\n'
        '            memory.denied_write = request.at("denied_write");\n'
        '    };')
    source = source.replace('        stopped = true;\n    }',
                            '        stopped = true;\n'
                            '    } catch (const std::runtime_error &error) {\n'
                            '        if (!request.contains("denied_write") || '
                            'std::string_view(error.what()) != "Authored write rejected") throw;\n'
                            '        stopped = true;\n'
                            '    }')
    assert source.count('memory.denied_write = request.at("denied_write");') == 1
    driver = scratch / 'clip.cpp'
    driver.write_text(source)
    binary = scratch / f'{compiler}-clip'
    command = [compiler, '-std=c++20', '-O1', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
               '-Isrc', '-Iinclude', '-Itests', str(driver), '-o', str(binary)]
    subprocess.run(command, check=True, timeout=140)
    inputs = scratch / 'clip-cases.json'
    inputs.write_text(json.dumps(result['cases'], separators=(',', ':')))
    checked = json.loads(subprocess.check_output([binary, inputs], timeout=160))
    for case, outputs in zip(result['cases'], checked, strict=True):
        for mode, output in zip(('raw', 'selected'), outputs, strict=True):
            label = (compiler, mode, case['id'])
            for key in ABI_KEYS:
                actual, expected = output[key], case['exit'][key]
                if key == 'eflags':
                    assert (actual ^ expected) & ~0x10 == 0, (label, key, actual, expected)
                else:
                    assert actual == expected, (label, key, actual, expected)
            for key in ('instructions', 'writes', 'final_banks'):
                if output[key] != case[key]:
                    first = next((i for i,(a,b) in enumerate(zip(output[key],case[key])) if a!=b),
                                 min(len(output[key]),len(case[key])))
                    raise AssertionError((label, key, first, output[key][first:first+2], case[key][first:first+2]))
    return command


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cases', type=int, nargs='+', default=[*range(88), 90])
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--trace-only', action='store_true')
    args = parser.parse_args()
    if 'HALO2_TEST_SCRATCH' not in os.environ:
        parser.error('Run through tools/run_test.py')
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    result, parent = physical(scratch, args.cases, not args.trace_only)
    reached = set().union(*(case['instructions'] for case in result['cases']))
    if not args.trace_only and args.cases == [*range(88), 90]:
        assert reached == set(parent), [hex(pc) for pc in sorted(set(parent) - reached)]
    commands = [] if args.trace_only else [test(scratch, result, compiler) for compiler in ('g++', 'clang++')]
    report = dict(scratch=str(scratch), original_sha256=NEW_PIN, original_body_sha256=BODY_BYTES,
                  native_sha256=sha256(SOURCE.read_bytes()).hexdigest(), original_patches=[],
                  source_sites=len(parent), physically_reached=len(reached),
                  reached_repeat_sites=[hex(pc) for pc in sorted(REPEAT_SITES & reached)],
                  original_steps=result['single_stepped_original_instructions'],
                  untested_sites=[hex(pc) for pc in sorted(set(parent) - reached)],
                  child_boundaries=sum(len(case['children']) for case in result['cases']),
                  rep_write_rejections=[(hex(case['exit_entry']), case['rep_prefix_committed'],
                                         bool(case['entry_abi']['eflags'] & 0x400))
                                        for case in result['cases'] if 'rep_prefix_committed' in case],
                  comparisons=len(result['cases']) * len(commands) * 2, commands=commands,
                  compared_outputs=list(ABI_KEYS) + ['instructions', 'writes', 'whole retained banks'])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(f'Polygon clip reached {len(reached)}/{len(parent)}, {report["comparisons"]} comparisons.')


if __name__ == '__main__':
    main()
