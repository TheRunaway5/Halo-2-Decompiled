#!/usr/bin/env python3
"""Compare the TU1.5 vehicle refresh parent and its child boundaries on i386."""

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


ENTRY = 0x1dd9a0
SOURCE_CHILDREN = (0x1ddbf0, 0x32a660, 0x212c70, 0x3061f0, 0x315700, 0x31fcf0,
                   0x31fca0, 0x31fcd0, 0x31c3b0, 0xf3880, 0x20d7d0,
                   0x149da0, 0x233250, 0x3154e0, 0x1dc610, 0x1d8b90, 0x1dc680,
                   0x184e20, 0x315ba0, 0x31c8b0, 0x3153a0, 0xad710, 0x31cae0,
                   0x149e00, 0x233420)
PARENT_BYTES = '66f7287b782c4b2ee5ff4c4707b6dcc9ebb397555ec42422bfca7d0ecf69e99f'
OWNER_PATH = Path('src/physics/runtime/native_tu15_vehicle_component_shapes.hpp')
# Each child that actually ran on i386 gets its own synchronized entry and
# returned ABI. Calls to allocation and frame construction stop at the entry.
CALLS = {
    0x1dd9f7: (0x1ddbf0, 0x1dd9fc), 0x1dda4c: (0x3061f0, 0x1dda4f),
    0x1dda63: (0x315700, 0x1dda68), 0x1dda6d: (0x1dc610, 0x1dda72),
    0x1dda8f: (0x184e20, 0x1dda94), 0x1ddaa3: (0x149da0, 0x1ddaa6),
    0x1ddab3: (0x315ba0, 0x1ddab8),
    0x1ddae4: (0x149e00, 0x1ddae7),
    0x1ddb02: (0xf3880, 0x1ddb07), 0x1ddb15: (0x20d7d0, 0x1ddb1a),
    0x1ddb26: (0x31c3b0, 0x1ddb2b), 0x1ddb9f: (0x149da0, 0x1ddba2),
    0x1ddbaf: (0x3154e0, 0x1ddbb4),
    0x1ddbda: (0x149e00, 0x1ddbdd),
}


def fixture(image, case):
    data = row(case, ENTRY, 0x01101200)
    sp = data['entry_abi']['gp'][4]
    caller = data['return_address']
    variant = case // 4
    rng = random.Random(ENTRY + case)
    base = 0x01100000
    pool, objects, vehicle, tags, component, shapes, allocator = (
        base + 0x200 + offset * 0x400 for offset in range(7))
    assert data['entry_abi']['gp'][0] == component
    bank = bytearray(0x3000)
    rigid_body, motion, body_slot = base + 0x2400, base + 0x2600, base + 0x2800
    pool_allocator, pool_table = base + 0x4000, base + 0x3000
    allocated_shape, allocated_bounds = base + 0x2a00, base + 0x2b00

    def write(at, value, width=4):
        bank[at - base:at - base + width] = value.to_bytes(width, 'little')

    write(pool + 0x44, objects)
    write(objects + 2, case & 1, 1)
    write(objects + 3, 1, 1)
    write(objects + 8, vehicle)
    write(vehicle, 0x98e70002)
    write(vehicle + 0x38, 0xffffffff)
    write(vehicle + 0x348, (case & 2) * 2, 1)
    write(tags + 2 * 16 + 8, vehicle)
    write(component + 8, 0xc4830000)
    write(component + 0x18, 0xff if variant in (0, 1) else 0, 1)
    write(component + 0x19, 0xff, 1)
    write(component + 0x70, body_slot)
    write(component + 0x74, 0 if variant in (2, 3) else 1)
    write(body_slot + 0x40, rigid_body)
    write(rigid_body + 0x3c, motion)
    for offset in (0x80, 0x94, 0xa8):
        write(motion + offset, 0x3f800000)
    write(vehicle + 0x2f8, 0 if variant in (4, 5, 8) else 1)
    write(vehicle + 0x2fc, shapes)
    write(shapes, 0x461f98)
    write(shapes + 6, 1, 2)
    write(shapes + 0x10, 1 if variant in (12, 14, 17) else 3)
    write(shapes + 0x60, 0x462060)
    write(shapes + 0x66, 1, 2)
    write(shapes + 0x38, 1 if 12 <= variant <= 17 else 0)
    flags = {5: 0, 6: 1, 7: 1, 8: 0, 9: 0, 10: 1, 16: 2, 17: 2, 18: 1}
    write(shapes + 0x3c, flags.get(variant, 3))
    write(vehicle + 0x10a, 4 if variant in (7, 9) else 0, 1)
    write(vehicle + 0x1f0, 4, 2)
    write(vehicle + 0x218, 1, 2)
    for lane, bits in enumerate((0x7fa00000, 0x80000000, 0x00000001,
                                 0xff800000, 0x3f800000, 0x7fc00001)):
        write(shapes + 0x48 + lane * 4, bits)
    write(allocator, 0x45f4cc)
    # Exercise the original pool's two populated size-class free lists.
    pool_bank = bytearray(0x2f0)
    for offset, value in ((0, pool_table), (0x24, allocated_shape), (0x28, allocated_bounds)):
        struct.pack_into('<I', pool_bank, offset, value)
    pool_bank[0xac + 0x90] = 1
    pool_methods = bytearray(0x18)
    struct.pack_into('<I', pool_methods, 0x10, 0x233250)
    struct.pack_into('<I', pool_methods, 0x14, 0x233420)
    property_data = pool_allocator + 0x4540
    boundaries = {1: 0x1ddbf0, 6: 0x149da0, 10: 0x149da0, 11: 0x149da0,
                  12: 0x1dc610, 13: 0x1dc610, 14: 0x315700, 15: 0x315700}
    data['exit_entry'] = boundaries.get(variant, caller)
    data['entry_abi']['x87_control_word'] = (0x27f, 0x37f, 0x77f, 0xb7f)[case % 4]
    payload = rng.randbytes(0x5200) + struct.pack('<I', caller) + rng.randbytes(32)
    # The shape child performs an original REP MOVSD. Its valid caller has DF clear.
    data['entry_abi']['eflags'] &= ~0x400
    data['initial_banks'] = [
        dict(address=sp - 0x5200, hex=payload.hex()), dict(address=base, hex=bank.hex()),
        dict(address=pool_table, hex=pool_methods.hex()),
        dict(address=pool_allocator, hex=pool_bank.hex()),
        dict(address=property_data, hex='0000000000000000'),
        dict(address=pool_allocator + 0xf0388, hex=struct.pack('<II', 1, 1).hex()),
        dict(address=data['entry_abi']['fs_base'], hex=struct.pack('<I', 0xffffffff).hex()),
        *(dict(address=address, hex=struct.pack('<I', value).hex())
          for address, value in ((0x4ecbd0, pool), (0x4f0414, tags), (0x48c938, allocator),
                                 (0x486064, 1), (0x486068, pool_allocator), (0x48606c, pool_allocator))),
        *(dict(address=address, hex=image.read(address, size).hex())
          for address, size in ((0x45f4cc, 0x2c), (0x461f98, 0x2c), (0x462060, 0x2c), (0x46a0d0, 4))),
    ]
    return data


def physical(scratch):
    image = Xbe(NEW_DEFAULT)
    assert sha256(image.data).hexdigest() == NEW_PIN
    code = _Code(image, '.text')
    parents = sorted(complete_body(code, ENTRY).code)
    assert len(parents) == 162
    assert sha256(b''.join(code.at(pc).bytes for pc in parents)).hexdigest() == PARENT_BYTES
    sites = set(parents).union(*(complete_body(code, entry).code for entry in SOURCE_CHILDREN))
    paired = dict(address_map={}, entries={f'{ENTRY:x}': ENTRY},
                  instruction_map={f'{pc:x}': pc for pc in sorted(sites)})
    inputs = [fixture(image, index) for index in range(80)]
    traced = execute(dict(image='1.5', cases=inputs), paired, scratch / 'original')
    hardware_steps = traced['single_stepped_original_instructions']
    resume_at = {}
    # Supply a retained property array at each real constructor return, then
    # let the unmodified parent and original pool release retire that array.
    for index, at, capacity in ((64, 0x1ddab8, 0x84), (72, 0x1ddbb4, 0x44)):
        original = inputs[index]
        first = execute(dict(image='1.5', cases=[dict(original, exit_entry=at)]), paired,
                        scratch / f'original-release-prefix-{at:x}')
        prefix, = first['cases']
        ranges = deepcopy(prefix['final_banks'])
        local = prefix['exit']['gp'][4]
        property_data = 0x01108540
        stack = ranges[0]
        stack_bytes = bytearray.fromhex(stack['hex'])
        struct.pack_into('<III', stack_bytes, local + capacity - 8 - stack['address'],
                         property_data, 1, 1)
        stack['hex'] = stack_bytes.hex()
        restored = dict(prefix['exit'], fs_base=original['entry_abi']['fs_base'])
        continuation = dict(original, entry=at, entry_abi=restored, initial_banks=ranges)
        continuation_paired = dict(paired, entries={**paired['entries'], f'{at:x}': at})
        second = execute(dict(image='1.5', cases=[continuation]), continuation_paired,
                         scratch / f'original-release-resume-{at:x}')
        complete, = second['cases']
        # The comparison retains a single call trace. Recover snapshots of its
        # initial prefix from the original fixture and of the cleanup child
        # from the owned continuation.
        case_id = 100 + len(resume_at)
        complete.update(id=case_id, entry=original['entry'], entry_abi=original['entry_abi'],
                        initial_banks=original['initial_banks'],
                        instructions=prefix['instructions'] + complete['instructions'],
                        writes=prefix['writes'] + complete['writes'],
                        release=dict(at=at, capacity=local+capacity, data=property_data))
        traced['cases'].append(complete)
        inputs.append(dict(original, id=case_id))
        resume_at[case_id] = continuation
        hardware_steps += first['single_stepped_original_instructions'] + second['single_stepped_original_instructions']
    capture = []
    resume_capture = []
    resume_entries = {}
    for request, result in zip(inputs, traced['cases'], strict=True):
        for pc in result['instructions']:
            if pc not in CALLS:
                continue
            target, next_site = CALLS[pc]
            if result.get('release') and pc >= result['release']['at']:
                resume = resume_at[result['id']]
                resume_entries[f'{resume["entry"]:x}'] = resume['entry']
                resume_capture.append(dict(resume, id=len(resume_capture), exit_entry=pc))
                resume_capture.append(dict(resume, id=len(resume_capture), exit_entry=next_site))
                continue
            capture.append(dict(request, id=len(capture), exit_entry=pc))
            if result['exit_entry'] != target:
                capture.append(dict(request, id=len(capture), exit_entry=next_site))
    observed = execute(dict(image='1.5', cases=capture), paired, scratch / 'original-boundaries')
    resumed = execute(dict(image='1.5', cases=resume_capture),
                      dict(paired, entries={**paired['entries'], **resume_entries}), scratch / 'release-boundaries')
    captures = iter(observed['cases'])
    resumes = iter(resumed['cases'])
    for result in traced['cases']:
        children = []
        for index, pc in enumerate(result['instructions']):
            if pc not in CALLS:
                continue
            target, next_site = CALLS[pc]
            destination = (result['instructions'] + [result['exit_entry']])[index + 1]
            assert destination == target
            resumed_case = result.get('release') and pc >= result['release']['at']
            stream = resumes if resumed_case else captures
            before = next(stream)
            # Distinguish two allocations on one parent call. CALL changes
            # only ESP and the return word. The independently stepped instruction
            # stream and exact stack store witness both effects for each call.
            entry = deepcopy(before['exit'])
            entry['gp'][4] -= 4
            if resumed_case:
                # All parent PCs are unique in a case.
                push, = [store for store in result['writes'] if store['instruction'] == pc]
            else:
                push = result['writes'][len(before['writes'])]
            assert push['instruction'] == pc and push['address'] == entry['gp'][4]
            assert push['written'] == struct.pack('<I', next_site).hex()
            child = dict(site=pc, target=target, entry=entry)
            if result['exit_entry'] != target:
                after = next(stream)
                child.update(exit=after['exit'], writes=after['writes'][len(before['writes']) + 1:])
                if result.get('release') and next_site == result['release']['at']:
                    release = result['release']
                    child['property_array'] = dict(address=release['capacity'] - 8,
                                                   hex=struct.pack('<III', release['data'], 1, 1).hex())
            children.append(child)
        result['children'] = children
        result['instructions'] = [pc for pc in result['instructions'] if pc in parents]
        result['writes'] = [store for store in result['writes'] if store['instruction'] in parents]
    assert next(captures, None) is None and next(resumes, None) is None
    traced['single_stepped_original_instructions'] = hardware_steps + resumed['single_stepped_original_instructions']
    observed['cases'] += resumed['cases']
    return traced, observed


def compare(scratch, result, compiler, flags):
    binary = scratch / f'{compiler}-vehicle-refresh'
    sources = ['tests/native_tu15_vehicle_component_shapes_probe.cpp']
    command = [compiler, '-std=c++20', '-O1', '-fno-fast-math', '-ffp-contract=off',
               '-frounding-math', '-Isrc', '-Iinclude', '-Itests', *flags,
               *sources, '-o', str(binary)]
    subprocess.run(command, check=True, timeout=180)
    data = scratch / 'physical-cases.json'
    data.write_text(json.dumps(result['cases'], separators=(',', ':')))
    compared = json.loads(subprocess.check_output([binary, data], timeout=180))
    for case, results in zip(result['cases'], compared, strict=True):
        for mode, actual in zip(('raw', 'selected'), results, strict=True):
            label = (compiler, mode, case['id'], hex(case['exit_entry']))
            for key in ABI_KEYS:
                expected = case['exit'][key]
                # Logical TEST/AND/OR leave AF undefined. The parent uses
                # only defined arithmetic flags to select all branches.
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
    args = parser.parse_args()
    if 'HALO2_TEST_SCRATCH' not in os.environ:
        parser.error('Run through tools/run_test.py')
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    result, boundaries = physical(scratch)
    args.report.parent.mkdir(exist_ok=True, parents=True)
    commands = [compare(scratch, result, 'g++', ())]
    commands.append(compare(scratch, result, 'clang++',
                            ('-fsanitize=address,undefined', '-fno-sanitize-recover=all')))
    visited = set(pc for case in result['cases'] for pc in case['instructions'])
    report = dict(passed=True, original_image_sha256=NEW_PIN, original_parent_bytes_sha256=PARENT_BYTES,
                  original_parent_sites=162, visited_parent_sites=len(visited), cases=len(result['cases']),
                  processor_instructions=result['single_stepped_original_instructions'] +
                  boundaries['single_stepped_original_instructions'],
                  child_boundaries=len(boundaries['cases']), native_parent_comparisons=len(result['cases']) * 4,
                  ordered_parent_stores=sum(len(case['writes']) for case in result['cases']),
                  verified_child_targets=sorted({f'{child["target"]:x}' for case in result['cases']
                                                for child in case['children']}),
                  original_instruction_patches=[], test_source_sha256=sha256(Path(__file__).read_bytes()).hexdigest(),
                  native_kernel_sha256=sha256(OWNER_PATH.read_bytes()).hexdigest(),
                  test_driver_sha256=sha256(Path('tests/native_tu15_vehicle_component_shapes_probe.cpp').read_bytes()).hexdigest(),
                  compilers=commands, scratch=str(scratch), retained_large_artifacts=[],
                  scope='Unchanged host i386 code. Child outputs come from separately single-stepped original boundaries. '
                        'No simulated allocator result, native transitive-child claim, or live mission claim.')
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(f"Vehicle refresh matched {report['native_parent_comparisons']} parent comparisons "
          f"across {len(visited)} observed instructions")


if __name__ == '__main__':
    main()
