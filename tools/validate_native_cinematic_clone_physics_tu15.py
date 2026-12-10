#!/usr/bin/env python3
"""Qualify the clone's weapon physics refresh and zero-duration scale interpolation."""

import argparse
import hashlib
import json
import os
import struct
from pathlib import Path

from original_audio_cpu import OriginalAudioCpu
from oracle_smg_firing_1_1 import _Code
from validate_native_campaign_cache_header_validation_tu15 import step
from validate_native_campaign_menu_local_users_tu15 import REGS, destinations, frame
from validate_native_cinematic_clone_weapon_tu15 import NEW_DEFAULT, NEW_PIN, ROOT, Xbe, digest, run

CALLER, REFRESH, REFRESH_RETURN = 0xbb89b, 0x1cc290, 0xbb8a0
GUARD_CALLER, GUARD, GUARD_RETURN, PRESSURE = 0x1cc2bf, 0x1cc190, 0x1cc2c4, 0x1496f0
INTERPOLATE_CALLER, INTERPOLATE, INTERPOLATE_RETURN = 0xb9708, 0xbc380, 0xb970d
SP, BASE, POOL, ROWS, BODY = 0x200f000, 0x1000000, 0x1000100, 0x1000200, 0x1001000
NONE = 0xffffffff


def observe(cpu, code, target, end, caller, regions, name):
    registers = cpu.registers()
    assert registers.rip == target
    before = frame(cpu, registers)
    banks = [[address, cpu.read(address, size).hex()] for address, size in regions.items()]
    stores, calls = [], []
    count = 0
    while registers.rip != end:
        count += 1
        assert count < 256
        writes = destinations(code.at(registers.rip), registers)
        site = registers.rip
        registers = step(cpu, registers, code)
        stores.extend([site, address, cpu.read(address, width).hex()] for address, width in writes)
        if site in (0x1cc2b9, 0x1cc2c4, 0x1cc2c9):
            calls.append([site, registers.rip])
    return dict(name=name, caller=caller, target=target, exit=end, before=before, after=frame(cpu, registers),
        banks=banks, stores=stores, maintenance_calls=calls, pressure_boundary=end == PRESSURE, instructions=count,
        retained=[[address, cpu.read(address, size).hex()] for address, size in regions.items()],
        flag_mask=0xffffffef if target == GUARD else 0xffffffff)


def capture(cpu, code, ordinal, component, guard=False, full=False, busy=False):
    object_ = 0x81230002 + ordinal * 0x10000
    banks = {BASE: bytearray(0x1800), SP - 0x400: bytearray((i * 17 + ordinal * 13 + 87) & 255 for i in range(0x500)),
        0x4ecbd0: struct.pack('<I', POOL), 0x48b873: bytes((int(guard or busy),)), 0x486058: bytes(0x20),
        0x56dfcc: bytes((int(busy),))}
    struct.pack_into('<I', banks[BASE], POOL - BASE + 0x44, ROWS)
    struct.pack_into('<HBBHHI', banks[BASE], ROWS - BASE + 2 * 12, object_ >> 16, 0x88, 2, 0xffff, 0x25c, BODY)
    struct.pack_into('<I', banks[BASE], BODY - BASE + 0x10, NONE)
    struct.pack_into('<I', banks[BASE], BODY - BASE + 0xb4, component)
    for address, data in banks.items():
        cpu.write(address, data)
    gp = {name: 0x13550577 + index * 0x28501 + ordinal * 37 for index, name in enumerate(REGS)}
    gp.update(rsi=object_, rsp=SP)
    cpu.prepare(0xbb899, SP, gp)
    cpu.trace(6, cpu.debug_offset + 7 * 8, 0)
    registers = cpu.registers()
    for expected in (0xbb89a, CALLER, REFRESH):
        registers = step(cpu, registers, code)
        assert registers.rip == expected
    assert struct.unpack('<3I', cpu.read(registers.rsp, 12)) == (REFRESH_RETURN, object_, object_)
    regions = {address: len(data) for address, data in banks.items()}
    if guard:
        while registers.rip != GUARD:
            registers = step(cpu, registers, code)
        assert struct.unpack('<2I', cpu.read(registers.rsp, 8)) == (GUARD_RETURN, object_)
        row = observe(cpu, code, GUARD, GUARD_RETURN, GUARD_CALLER, regions, 'weapon_declines_component_creation')
        assert row['after']['gp'][2] == 4 and row['after']['flags'] & 0x40
        assert len(row['stores']) == 3
        return row
    end = PRESSURE if component == NONE and not full else REFRESH_RETURN
    if full:
        row = observe(cpu, code, REFRESH, end, CALLER, regions,
            'weapon_leaf_complete_busy_maintenance_return' if busy else 'weapon_leaf_complete_low_pressure_return')
        assert row['maintenance_calls'] == [[0x1cc2b9, PRESSURE], [0x1cc2c4, 0x282c10], [0x1cc2c9, PRESSURE]]
        assert any(site == 0x1cc2bf for site, _, _ in row['stores'])
        return row
    row = observe(cpu, code, REFRESH, end, CALLER, regions, 'unallocated_weapon_actual_pressure_handoff'
        if component == NONE else 'allocated_weapon_leaf_early_return')
    assert len(row['stores']) == (3 if component == NONE else 2)
    return row


def capture_interpolation(cpu, code, ordinal, name, block, count, model, awake):
    weapon, parent = 0x81230002, 0xae810003
    tags, definition, parent_body = BASE + 0x2000, BASE + 0x2100, BASE + 0x1800
    tag = 0xe1210004
    banks = {BASE: bytearray(0x2200), 0x4ecbd0: struct.pack('<I', POOL), 0x4f0414: struct.pack('<I', tags),
        SP - 0x100: bytes((i * 17 + ordinal * 13 + 87) & 255 for i in range(0x200))}
    data = banks[BASE]
    struct.pack_into('<I', data, POOL - BASE + 0x44, ROWS)
    struct.pack_into('<HBBHHI', data, ROWS - BASE + 2 * 12, weapon >> 16, 2 if awake else 0, 2, 0xffff, 0x25c, BODY)
    struct.pack_into('<HBBHHI', data, ROWS - BASE + 3 * 12, parent >> 16, 0, 0, 0xffff, 0x25c, parent_body)
    struct.pack_into('<I', data, BODY - BASE, tag)
    struct.pack_into('<I', data, BODY - BASE + 0x14, parent)
    struct.pack_into('<I', data, parent_body - BASE + 0x14, NONE)
    struct.pack_into('<HHH', data, BODY - BASE + 0x10e, 0x180, count * 0x20, block)
    struct.pack_into('<H', data, BODY - BASE + 0x12a, 0x1a0)
    struct.pack_into('<I', data, tags - BASE + 4 * 16 + 8, definition)
    struct.pack_into('<I', data, definition - BASE + 0x38, model)
    for address, value in banks.items():
        cpu.write(address, value)
    gp = {register: 0x13550577 + index * 0x28501 + ordinal * 37 for index, register in enumerate(REGS)}
    gp.update(rax=0, rsi=weapon, rsp=SP)
    cpu.prepare(0xb9707, SP, gp)
    cpu.trace(6, cpu.debug_offset + 7 * 8, 0)
    registers = cpu.registers()
    for expected in (INTERPOLATE_CALLER, INTERPOLATE):
        registers = step(cpu, registers, code)
        assert registers.rip == expected
    assert struct.unpack('<2I', cpu.read(registers.rsp, 8)) == (INTERPOLATE_RETURN, 0)
    regions = {address: len(data) for address, data in banks.items()}
    regions[0x46a0e8] = 4
    assert cpu.read(0x46a0e8, 4) == bytes(4)
    row = observe(cpu, code, INTERPOLATE, INTERPOLATE_RETURN, INTERPOLATE_CALLER,
                  regions, name)
    assert any(site == 0xbc3ec for site, _, _ in row['stores']) == (block != 0xffff and model != NONE)
    assert sum(site == 0xb93c8 for site, _, _ in row['stores']) == (
        2 if block != 0xffff and model != NONE and not awake else 0)
    if awake:
        row['flag_mask'] &= 0xffffffef
    return row


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    assert digest(NEW_DEFAULT) == NEW_PIN
    image = Xbe(NEW_DEFAULT)
    code = _Code(image, '.text')
    assert code.at(CALLER).operands[0].imm == REFRESH and code.at(GUARD_CALLER).operands[0].imm == GUARD
    assert code.at(INTERPOLATE_CALLER).operands[0].imm == INTERPOLATE
    with OriginalAudioCpu(image, scratch / 'original-clone-physics', 0x027f, 0x1f80, source_bank_bytes=0x1020000) as cpu:
        rows = [capture(cpu, code, 0, 0xa2b10006), capture(cpu, code, 1, NONE), capture(cpu, code, 2, NONE, True),
            capture(cpu, code, 3, NONE, full=True), capture(cpu, code, 4, NONE, full=True, busy=True)]
        interpolation_cases = (
            ('no_animation_block', 0xffff, 2, 0xe1210005, False),
            ('no_model_reference', 0x140, 2, NONE, False),
            ('zero_node_count', 0x140, 0, 0xe1210005, False),
            ('zero_time_wakes_weapon_and_parent', 0x140, 2, 0xe1210005, False),
            ('zero_time_awake_weapon', 0x140, 2, 0xe1210005, True),
        )
        rows.extend(capture_interpolation(cpu, code, ordinal, *case) for ordinal, case in enumerate(interpolation_cases, 5))
    fixture = scratch / 'clone-physics-comparison.json'
    fixture.write_text(json.dumps(rows))
    sources = [ROOT / name for name in ('tools/compare_native_cinematic_clone_physics_tu15.cpp',
        'src/campaign/scripting/native_campaign_cinematic_clone_physics_tu15.cpp',
        'src/campaign/scripting/native_campaign_cinematic_clone_interpolation_tu15.cpp',
        'src/campaign/ai/native_campaign_checkpoint_prepare_physics_tu15.cpp')]
    proof = [*sources, Path(__file__).resolve(), ROOT / 'include/halo2/native_campaign_cinematic_clone_physics_tu15.hpp',
        ROOT / 'include/halo2/native_campaign_checkpoint_prepare_physics_tu15.hpp',
        ROOT / 'src/campaign/ai/native_campaign_checkpoint_pressure_tu15.hpp',
        ROOT / 'include/halo2/native_campaign_cinematic_clone_interpolation_tu15.hpp',
        ROOT / 'src/gameplay/objects/native_tu15_observed_wake_chain.hpp',
        ROOT / 'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp', ROOT / 'tools/original_audio_cpu.py']
    hashes = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    native_results = {}
    for compiler in ('g++', 'clang++'):
        binary = scratch / compiler
        run([compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-I', ROOT / 'include',
            '-I', ROOT / 'src', *sources, '-o', binary])
        native_results[compiler] = run([binary, fixture])
        print(native_results[compiler], flush=True)
    assert hashes == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN,
        original_refresh_sha256=hashlib.sha256(image.read(REFRESH, 0x1cc310 - REFRESH)).hexdigest(),
        original_guard_sha256=hashlib.sha256(image.read(GUARD, 0x1cc287 - GUARD)).hexdigest(),
        original_interpolation_sha256=hashlib.sha256(image.read(INTERPOLATE, 0xbc3fb - INTERPOLATE)).hexdigest(),
        cases=[dict(name=row['name'], target=hex(row['target']), exit=hex(row['exit']),
            original_instructions=row['instructions'], ordered_stores=len(row['stores']),
            maintenance_calls=row['maintenance_calls']) for row in rows],
        native_results=native_results, source_hashes=hashes, original_instruction_patches=[],
        maintenance_calls_used_native_owners=True, supplied_provider_results=False, native_world_join=False,
        owned_scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
