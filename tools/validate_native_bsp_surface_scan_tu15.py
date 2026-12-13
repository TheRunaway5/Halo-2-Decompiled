#!/usr/bin/env python3
"""Check the TU1.5 BSP contact surface scan and its child ABI on physical i386."""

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
from validate_native_stack_probe_observed_tu15 import row
from validate_native_tu15_crt_divide import ABI_KEYS


ENTRY = 0x180c10
SOURCE = Path('src/physics/runtime/native_bsp_surface_scan.hpp')
BODY_BYTES = '05b83a667edfca994d76024d606f6014948fb8033b69dae1f77589d668bcce2a'
DRIVER = Path('tests/native_tu15_vehicle_component_shapes_probe.cpp')
CALLS = {
    0x180c64: 0x14ce30, 0x180c72: 0x11f910, 0x180cab: 0x180790,
    0x180e78: 0x2439e0, 0x180f17: 0x120fa0, 0x1810e3: 0x123150, 0x18123d: 0x120fa0,
}


def fixture(image, index):
    case = row(index, ENTRY, 0x2300)
    rng = random.Random(ENTRY + index)
    mode, rounding = divmod(index, 4)
    source, surfaces, planes, edges, vertices, placement, result, adjacent, outside, adjacent_count, outside_count = (
        0x1120000, 0x1120100, 0x1120200, 0x1120300, 0x1120400, 0x1120600,
        0x1130000, 0x1140000, 0x1142000, 0x1144010, 0x1144014)
    stack = case['entry_abi']['gp'][4]
    stack_payload = rng.randbytes(0x1800)
    case['entry_abi']['eflags'] &= ~0x400
    case['entry_abi']['x87_control_word'] = (0x27f, 0x37f, 0x77f, 0xb7f)[rounding]
    side = 0x8000 if mode == 13 else 0
    orientations = (0, 1) if mode % 2 else (1, 0)
    count = 0x400 if mode in (5, 9) else (1 if mode in (8, 10, 16) else 0)
    primary = mode not in (2, 3, 4, 5, 6, 7, 10, 16)
    neighbors = int(mode not in (1, 2, 12))
    radius = 0.25 if not primary and mode != 16 else 64.0
    params = (source, placement, result, 0xffffffff if mode == 0 else 0, neighbors,
              struct.unpack('<I', struct.pack('<f', radius))[0], 0, adjacent, adjacent_count, outside, outside_count)
    stack_payload += struct.pack('<12I', case['return_address'], *params)
    geometry = bytearray(0x800)

    def put(base, fmt, *values):
        struct.pack_into('<' + fmt, geometry, base - source, *values)

    for offset, address in ((0xc, planes), (0x2c, surfaces), (0x34, edges), (0x3c, vertices)):
        put(source + offset, 'I', address)
    put(surfaces, 'HHB', side, 0, 0x2b if mode in (6, 11) else 0)
    normal = -1.0 if side else 1.0
    put(planes, '4f', -0.0 if side else 0.0, -0.0 if side else 0.0, normal, 0.0)
    z = 0 if primary else (10 if mode == 16 else 1)
    corners = ((-2, -2), (2, -2), (2, 2), (-2, 2))
    if mode in (1, 8, 9, 11, 15, 17, 18):
        corners = corners[::-1]
    for edge, xy in enumerate(corners):
        # Orientation can vary between edges of a coherent ring. The
        # neighbor is repeated across rows to exercise uniqueness checks.
        direction = orientations[edge % 2]
        reverse = (1 + edge) % 4
        endpoints = (reverse, edge) if direction else (edge, reverse)
        adjacent_surfaces = (7 if mode not in (4, 14) else -1, 0)
        if not direction:
            adjacent_surfaces = adjacent_surfaces[::-1]
        put(edges + edge * 12, '4H2h', *endpoints, reverse, reverse, *adjacent_surfaces)
        put(vertices + edge * 16, '3f', *xy, z)
    if mode == 12:
        put(vertices + 16, '3f', -2, -2, z)
    put(placement + 0x28, '3f', (-2 if mode == 7 else 0.25), 0.25, z)
    put(placement + 0x44, '3I', 0, 0, 0x3f800000)
    put(placement + 0x54, 'HB', 2, int(mode in (6, 14, 18)))
    polygon = (-1, -1, 1, -1, 1, 1, -1, 1)
    if mode in (15, 18):
        polygon = (-3, -3, 3, -3, 3, 3, -3, 3)
    if mode >= 19:
        # Coincident square boundary and polygon exercise retained vertices
        # on both exactly zero and positive clipping-plane distances.
        polygon = (-2, -2, 2, -2, 2, 2, -2, 2)
    put(placement + 0x58, '8f', *polygon)
    put(placement + 0x78, '5f', 0.0, 1.0, 0.0, 1.0, 1.0)

    result_bank = bytearray(0x5820)
    struct.pack_into('<H', result_bank, 0x5000, 1022 if mode == 9 else 0)
    outputs = bytearray(0x4020)
    struct.pack_into('<I', outputs, 0, 7)
    struct.pack_into('<HHH', outputs, adjacent_count - adjacent, count, 0x9090, 0x400 if mode == 5 else 0)
    case['initial_banks'] = [
        dict(address=stack-0x1800, hex=stack_payload.hex()),
        dict(address=source, hex=geometry.hex()),
        dict(address=result, hex=result_bank.hex()),
        dict(address=adjacent, hex=outputs.hex()),
        dict(address=0x56e8e8, hex=bytes(192).hex()),
        *(dict(address=address, hex=image.read(address, size).hex()) for address, size in (
            (0x44ac8c, 36), (0x44eb30, 64), (0x45695c, 4), (0x46a0d0, 32), (0x46a12c, 4),
            (0x46a164, 4), (0x46a4d4, 4))),
    ]
    return case


def original(scratch, indices, *, boundary_proof=True):
    image = Xbe(NEW_DEFAULT)
    assert sha256(image.data).hexdigest() == NEW_PIN
    code = _Code(image, '.text')
    parents = sorted(complete_body(code, ENTRY).code)
    assert len(parents) == 431
    assert sha256(b''.join(code.at(pc).bytes for pc in parents)).hexdigest() == BODY_BYTES
    sites = set(parents).union(*(complete_body(code, entry).code for entry in set(CALLS.values()) | {0x32a660}))
    paired = dict(address_map={}, entries={f'{pc:x}': pc for pc in sites},
                  instruction_map={f'{pc:x}': pc for pc in sites})
    inputs = [fixture(image, index) for index in indices]
    result = execute(dict(image='1.5', cases=inputs), paired, scratch / 'original')
    physical_steps = result['single_stepped_original_instructions']
    cases = {case['id']: case for case in result['cases']}
    for case in cases.values():
        case['children'] = []
        case['parent_calls'] = [pc for pc in case['instructions'] if pc in CALLS]
    if not boundary_proof:
        return result, parents

    # For recurrent calls, continue with the exact bank and register capture
    # from the preceding child's return. A pre-CALL stop sees the original
    # flags and both floating-point register files on each invocation.
    continuations = inputs
    for depth in range(max(len(case['parent_calls']) for case in cases.values())):
        before_requests = [dict(request, exit_entry=cases[request['id']]['parent_calls'][depth])
                           for request in continuations if len(cases[request['id']]['parent_calls']) > depth]
        before = execute(dict(image='1.5', cases=before_requests), paired, scratch / f'call-{depth}')
        after_requests = [dict(request, entry=request['exit_entry'],
                               entry_abi=dict(actual['exit'], fs_base=request['entry_abi']['fs_base']),
                               initial_banks=actual['final_banks'], exit_entry=request['exit_entry'] + 5)
                          for request, actual in zip(before_requests, before['cases'], strict=True)]
        after = execute(dict(image='1.5', cases=after_requests), paired, scratch / f'return-{depth}')
        physical_steps += before['single_stepped_original_instructions'] + after['single_stepped_original_instructions']
        for prior, returned in zip(before['cases'], after['cases'], strict=True):
            site = prior['exit_entry']
            entry = deepcopy(prior['exit'])
            entry['gp'][4] -= 4
            push, *stores = returned['writes']
            assert (push['instruction'], push['address'], push['written']) == (
                site, entry['gp'][4], struct.pack('<I', site + 5).hex())
            assert returned['instructions'][:2] == [site, CALLS[site]]
            cases[prior['id']]['children'].append(dict(
                site=site, target=CALLS[site], entry=entry, exit=returned['exit'], writes=stores))
        continuations = [dict(request, entry=request['exit_entry'], initial_banks=actual['final_banks'],
                              entry_abi=dict(actual['exit'], fs_base=request['entry_abi']['fs_base']))
                         for request, actual in zip(after_requests, after['cases'], strict=True)]
    for case in cases.values():
        case['instructions'] = [pc for pc in case['instructions'] if pc in parents]
        case['writes'] = [store for store in case['writes'] if store['instruction'] in parents]
    fault_sites = {0x180c13, 0x180c64, 0x180e78, 0x180ff9, 0x181159}
    prefixes = {}
    for case in cases.values():
        for site in sorted(fault_sites.intersection(case['instructions'])):
            prefixes.setdefault(site, case)
    stops = [dict(request, exit_entry=site)
             for site, case in prefixes.items() for request in inputs if request['id'] == case['id']]
    for i, request in enumerate(stops):
        request['id'] += 100 + i * 100
    if stops:
        faults = execute(dict(image='1.5', cases=stops), paired, scratch / 'write-prefixes')
        physical_steps += faults['single_stepped_original_instructions']
        for request, capture in zip(stops, faults['cases'], strict=True):
            prior = cases[request['id'] % 100]
            site = request['exit_entry']
            gp = capture['exit']['gp']
            address = gp[4] - 4 if site in (0x180c13, 0x180c64, 0x180e78) else (
                gp[0] + 0x5802 if site == 0x180ff9 else gp[1] + 0x5000)
            before_call_sites = [pc for pc in capture['instructions'] if pc in CALLS]
            children = prior['children'][:len(before_call_sites)]
            assert [child['site'] for child in children] == before_call_sites
            capture.update(
                denied_write=address, children=children, parent_calls=before_call_sites,
                instructions=[pc for pc in capture['instructions'] if pc in parents] + [site],
                writes=[store for store in capture['writes'] if store['instruction'] in parents])
            result['cases'].append(capture)
    result['single_stepped_original_instructions'] = physical_steps
    return result, parents


def compare(scratch, result, compiler, flags=()):
    # The retained vehicle test driver already implements complete ABI and
    # store replay at a typed parent/child boundary. Adapt only the route and
    # error labels in a disposable source. Neither production owner is mocked.
    driver = scratch / 'scan_probe.cpp'
    body = DRIVER.read_text()
    assert body.count('native_tu15_vehicle_component_shapes::run<Literal>(state, child_route);') == 1
    body = (body.replace('native_tu15_vehicle_component_shapes', 'native_bsp_surface_scan')
            .replace('Vehicle refresh', 'BSP surface scan').replace('vehicle component', 'BSP surface scan'))
    # The rejected address must be armed at the exact original instruction:
    # earlier calls may already have used the same stack word.
    body = body.replace(
        '    services.instruction = [&](Word site) { instructions.push_back(site); };',
        '    services.instruction = [&](Word site) {\n'
        '        instructions.push_back(site);\n'
        '        if (request.contains("denied_write") && site == request.at("exit_entry"))\n'
        '            memory.denied_write = request.at("denied_write");\n'
        '    };')
    body = body.replace('        stopped = true;\n    }',
                        '        stopped = true;\n'
                        '    } catch (const std::runtime_error &error) {\n'
                        '        if (!request.contains("denied_write") || '
                        'std::string_view(error.what()) != "Authored write rejected") throw;\n'
                        '        stopped = true;\n'
                        '    }')
    assert body.count('memory.denied_write = request.at("denied_write");') == 1
    driver.write_text(body)
    binary = scratch / f'{compiler}-native-scan'
    command = [compiler, '-std=c++20', '-O1', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
               '-Isrc', '-Iinclude', '-Itests', *flags, str(driver), '-o', str(binary)]
    subprocess.run(command, check=True, timeout=180)
    inputs = scratch / 'physical-cases.json'
    inputs.write_text(json.dumps(result['cases'], separators=(',', ':')))
    compared = json.loads(subprocess.check_output([binary, inputs], timeout=180))
    for case, traces in zip(result['cases'], compared, strict=True):
        for mode, actual in zip(('raw', 'selected'), traces, strict=True):
            label = (compiler, mode, case['id'])
            for key in ABI_KEYS:
                expected = case['exit'][key]
                if key == 'eflags':
                    assert (actual[key] ^ expected) & ~0x10 == 0, (label, key, actual[key], expected)
                else:
                    assert actual[key] == expected, (label, key, actual[key], expected)
            for key in ('instructions', 'writes', 'final_banks'):
                assert actual[key] == case[key], (label, key)
    return command


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--cases', type=int, nargs='+', default=range(80))
    parser.add_argument('--trace-only', action='store_true')
    args = parser.parse_args()
    if 'HALO2_TEST_SCRATCH' not in os.environ:
        parser.error('Run through tools/run_test.py')
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    result, ports = original(scratch, args.cases, boundary_proof=not args.trace_only)
    reached = set().union(*(case['instructions'] for case in result['cases'])) & set(ports)
    if not args.trace_only and list(args.cases) == list(range(80)):
        assert reached == set(ports)
        assert {child['site'] for case in result['cases'] for child in case['children']} == CALLS.keys()
    commands = [] if args.trace_only else [
        compare(scratch, result, 'g++'), compare(scratch, result, 'clang++'),
    ]
    report = dict(original_sha256=NEW_PIN, parent_sha256=BODY_BYTES,
                  native_sha256=sha256(SOURCE.read_bytes()).hexdigest(),
                  proof_driver_sha256=sha256(DRIVER.read_bytes()).hexdigest(), scratch=str(scratch),
                  source_sites=len(ports), physically_compared_sites=len(reached),
                  unreached_sites=[hex(pc) for pc in sorted(set(ports) - reached)],
                  original_steps=result['single_stepped_original_instructions'],
                  original_patches=result['original_instruction_patches'],
                  fixtures=dict((str(case['id']), [hex(pc) for pc in case['parent_calls']])
                                for case in result['cases']),
                  child_boundaries=sum(len(case['children']) for case in result['cases']),
                  independent_write_rejections=sum('denied_write' in case for case in result['cases']),
                  comparisons=len(result['cases']) * 2 * len(commands), commands=commands,
                  compared_outputs=list(ABI_KEYS) + ['instructions', 'writes', 'whole retained banks'],
                  scope='TU1.5 physical i386 parent and genuine child ABI on authored geometry and placement inputs')
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(f'BSP surface scan: {len(reached)}/{len(ports)} sites, {report["comparisons"]} comparisons')


if __name__ == '__main__':
    main()
