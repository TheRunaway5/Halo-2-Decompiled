#!/usr/bin/env python3
"""Compare the native cinematic clone entry with original TU1.5 and MCC selection."""

import argparse
import json
import os
import struct
from pathlib import Path

from original_audio_cpu import OriginalAudioCpu
from oracle_smg_firing_1_1 import _Code
from validate_native_campaign_cache_header_validation_tu15 import step
from validate_native_campaign_menu_local_users_tu15 import REGS, frame
import validate_native_cinematic_clone_weapon_tu15 as original


def tu15_selection(cpu, code, sites, selected_case, bindings, context):
    sp = original.THREAD_STACK
    for address, data in bindings.items():
        cpu.write(address, data)
    cpu.prepare(original.XBOX_ENTRY, sp, dict(zip(REGS, context)))
    cpu.trace(6, cpu.debug_offset + 7 * 8, 0)
    registers = cpu.registers()
    start = frame(cpu, registers)
    for count in range(1000):
        if registers.rip == original.STOP:
            assert registers.rsp == sp + 16
            return start, frame(cpu, registers), None, None, count
        if registers.rip == original.XBOX_BIRTH:
            assert registers.rsp == sp - 0xf0
            ret, request = struct.unpack('<2I', cpu.read(registers.rsp, 8))
            assert ret == 0x13f03c and request == registers.rsi == sp - 0xc4
            data = cpu.read(request, 0xc4)
            definition, = struct.unpack_from('<I', data)
            assert struct.unpack('<4I', cpu.read(registers.rsp + 8, 16)) == tuple(context[i] for i in (5, 3, 6, 7))
            return start, frame(cpu, registers), definition, data.hex(), count
        assert registers.rip in sites, hex(registers.rip)
        registers = step(cpu, registers, code)
    raise RuntimeError(f'Original clone entry did not reach its factory or return in {selected_case["name"]}')


def authored_profile(case, prepared, constants, tag_data, bindings):
    tags, definitions = 0x1040000, 0x1060000
    definitions_bytes = bytearray()
    directory = bytearray((max(tag[0] & 0xffff for tag in tag_data) + 1) * 16)
    banks = original.banks(case, prepared, False, bindings)
    for index, (datum, payload) in enumerate(tag_data):
        at = len(definitions_bytes)
        definitions_bytes.extend(payload)
        struct.pack_into('<4I', directory, (datum & 0xffff) * 16, 0x77656170, datum, definitions + at, len(payload))
        if not prepared:
            # The same authored weapons resolve the retail class identities
            # from 13EFB8 through 13EFF9 in the companion TU1.5 execution.
            struct.pack_into('<I', definitions_bytes, at + 0x288, (0x05000720, 0x06000721)[index])
        struct.pack_into('<I', banks[original.BASE], original.PROFILE - original.BASE + (0x2c, 0x38)[index], datum)
    struct.pack_into('<I', banks[original.BASE], original.SCENARIO - original.BASE + 0xf8, 1)
    banks.update(constants)
    banks.update({tags: directory, definitions: definitions_bytes, 0x4f0414: struct.pack('<I', tags)})
    return banks


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    root = original.ROOT
    assert original.digest(original.NEW_DEFAULT) == original.NEW_PIN
    image = original.Xbe(original.NEW_DEFAULT)
    code = _Code(image, '.text')
    mcc_module = original.STEAM / 'halo2.dll'
    assert original.digest(mcc_module) == original.MCC_PIN
    pe = original.Pe64(mcc_module)
    sites, mcc_sites, mcc_bindings, owners = original.source_owners(image, pe)
    section = next((address, size) for address, size, _ in pe.sections if address <= original.MCC_ENTRY < address + size)
    binary = original.executable(scratch, 'mcc-selection', section[0], pe.read(*section), 64, mcc_bindings)
    authored = [original.authored_map(original.STEAM, original.SOURCE_MAP_PIN),
        original.authored_map(original.PREPARED, original.PREPARED_MAP_PIN)]
    assert authored[0]['calls'] == authored[1]['calls']
    sources = [root / name for name in (
        'tools/compare_native_cinematic_clone_entry_tu15.cpp',
        'src/campaign/scripting/native_campaign_cinematic_clone_attachment_tu15.cpp',
        'src/campaign/scripting/native_campaign_cinematic_clone_basis_tu15.cpp',
        'src/campaign/scripting/native_campaign_cinematic_clone_bind_tu15.cpp',
        'src/campaign/scripting/native_campaign_cinematic_clone_link_tu15.cpp',
        'src/campaign/scripting/native_campaign_cinematic_clone_position_tu15.cpp',
        'src/campaign/scripting/native_campaign_cinematic_clone_wake_tu15.cpp',
        'src/campaign/scripting/native_campaign_cinematic_clone_weapon_tu15.cpp',
        'src/campaign/native_campaign_transition_participants_tu15.cpp',
    )]
    proof = [*sources, Path(__file__).resolve(), root / 'tools/validate_native_cinematic_clone_weapon_tu15.py',
        root / 'include/halo2/native_campaign_cinematic_clone_bind_tu15.hpp',
        root / 'include/halo2/native_campaign_cinematic_clone_weapon_tu15.hpp',
        root / 'src/gameplay/objects/native_tu15_placement_request.hpp',
        root / 'src/gameplay/objects/native_tu15_object_body_source_frame.hpp', root / 'tools/original_audio_cpu.py']
    hashes = {str(path.relative_to(root)): original.digest(path) for path in proof}
    sp = original.THREAD_STACK
    stack = sp - 0x400
    inputs, rows = [], []
    pc_constants = original.placement_constants(image)

    def append_case(case, source, expected, before, after, placement, backing, count):
        inputs.append(dict(name=case['name'], source=source, expected_definition=expected, parent=case['parent'],
            initial_gp=before['gp'], initial_flags=before['flags'], initial_fp=before['fp'],
            initial_xmm=before['xmm'], original_gp=after['gp'], placement=placement,
            banks=[[at, data.hex()] for at, data in sorted(backing.items())]))
        rows.append(dict(name=case['name'], source=source, definition=expected, instructions=count))

    with OriginalAudioCpu(image, scratch / 'original-weapon-entry', 0x027f, 0x1f80,
            source_bank_bytes=0x1020000) as cpu:
        for index, case in enumerate(original.cases()):
            ctx = [0x63310317 + index * 73 + register * 101 for register in range(8)]
            ctx[4] = sp
            stack_image = bytearray((slot * 19 + index * 11 + 67) & 255 for slot in range(0x500))
            struct.pack_into('<4I', stack_image, 0x400, original.STOP, case['parent'], original.PARENT_MARKER, original.CHILD_MARKER)
            xbox_memory = original.banks(case, False, False, mcc_bindings)
            xbox_memory.update(pc_constants)
            xbox_memory[stack] = stack_image
            before, after, chosen, placement, xbox_count = tu15_selection(cpu, code, sites, case, xbox_memory, ctx)
            mcc_memory = original.banks(case, True, True, mcc_bindings)
            mcc_chosen, mcc_count, _ = original.physical(binary, True, mcc_memory, case['parent'], mcc_sites)
            for source, mcc_classes, selected, count in (
                    ('title_update_15', False, chosen, xbox_count),
                    ('mcc_pc', True, mcc_chosen, mcc_count),
                    ('prepared_mcc_tu15', True, chosen, xbox_count)):
                expected = case['expected'][int(source == 'mcc_pc')]
                assert selected == (original.definition(expected) if expected is not None else None)
                backing = original.banks(case, mcc_classes, False, mcc_bindings)
                backing.update(pc_constants)
                backing[stack] = stack_image
                append_case(case, source, selected, before, after, placement, backing, count)

        case = dict(next(row for row in original.cases() if row['name'] == 'no_players_no_fallback'))
        case['name'] = 'forerunnership_authored_starting_profile'
        cache = original.MccCache(Path(authored[1]['path']))
        try:
            tag_data = []
            for source in authored[1]['first_starting_profile']:
                datum = int(source['definition'], 16)
                tag = cache.tags[datum]
                tag_data.append((datum, cache.data[tag['offset']:tag['offset'] + tag['size']]))
        finally:
            cache.close()
        struct.pack_into('<4I', stack_image, 0x400, original.STOP, case['parent'], original.PARENT_MARKER, original.CHILD_MARKER)
        xbox_memory = authored_profile(case, False, pc_constants, tag_data, mcc_bindings)
        xbox_memory[stack] = stack_image
        before, after, chosen, placement, count = tu15_selection(cpu, code, sites, case, xbox_memory, ctx)
        assert chosen == tag_data[0][0] == 0xf7341501
        prepared_memory = authored_profile(case, True, pc_constants, tag_data, mcc_bindings)
        prepared_memory[stack] = stack_image
        append_case(case, 'prepared_mcc_tu15', chosen, before, after, placement, prepared_memory, count)
    fixture = scratch / 'clone-entry-comparisons.json'
    fixture.write_text(json.dumps(inputs))
    results = {}
    for compiler in ('g++', 'clang++'):
        native = scratch / compiler
        original.run([compiler, '-std=c++20', '-O2', '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections',
            '-fno-fast-math', '-ffp-contract=off', '-frounding-math', '-I', root / 'include', '-I', root / 'src',
            *sources, '-o', native])
        results[compiler] = original.run([native, fixture])
        print(results[compiler], flush=True)
    assert hashes == {str(path.relative_to(root)): original.digest(path) for path in proof}
    report = dict(passed=True, original_xbe_sha256=original.NEW_PIN, original_mcc_pe_sha256=original.MCC_PIN,
        original_owner_hashes=owners, authored_maps=authored, physical_cases=rows, native_results=results,
        source_hashes=hashes, original_placement_bytes_compared=True, mcc_occupied_player_selection_compared=True,
        prepared_tu15_local_slot_selection_compared=True,
        full_original_factory_called=False, production_binding=False, owned_scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
