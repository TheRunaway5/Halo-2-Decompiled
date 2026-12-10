#!/usr/bin/env python3
"""Compare the persistent checkpoint metadata check with its two original callers."""

import argparse
import copy
import hashlib
import json
import os
import struct
from pathlib import Path

from validate_native_campaign_ai_save_timer_tu15 import build_reference, metadata
from validate_native_campaign_checkpoint_file_publish_tu15 import (
    INPUTS, NEW_DEFAULT, NEW_PIN, OBSERVER, ROOT, SP, Xbe, _Code, add_sites, comparisons,
    complete_body, digest, physical, run,
)

ENTRY, BUILD_CHECK, PATH = 0x127030, 0x12130, 0x32BAF0
OPTIONS = 0x13AC60
OPTIONS_MATCH = 0x13AF80
OPTIONS_MATCH_CALLERS = (0x126c37, 0x12710a)
METADATA_MATCH, METADATA_MATCH_CALLER = 0x1270a0, 0x126c5d
CALLERS = ((0x126BE9, 0x126BED, 0x126BF2), (0x1270A6, 0x1270AA, 0x1270AF))
BODY_PIN = '494e2617ff6e30ecf3a125d51c66701166b3ab315c712bd6100a562976b70d6b'
BUILD_TABLE, BUILD_STRING = 0x44892C, 0x45C3B8
ARENA_ADDRESS, ARENA_IDENTITY = 0x4f2950, 0x4f295c
EMPTY_IDENTITY, OPTIONS_ADDRESS = 0x44a088, SP - 0x3500


def reference(image, scratch):
    assert hashlib.sha256(image.read(ENTRY, 0x6c)).hexdigest() == BODY_PIN
    code = _Code(image, '.text')
    layout = metadata(image)
    layout['required_owners'] = {str(OPTIONS): 'validate saved game options'}
    sites = set(complete_body(code, ENTRY).code) | set(complete_body(code, BUILD_CHECK).code)
    sites.update(complete_body(code, PATH).code)
    sites.update(complete_body(code, 0x32bae0).code)
    sites.update(complete_body(code, OPTIONS).code)
    sites.update(complete_body(code, OPTIONS_MATCH).code)
    sites.update(complete_body(code, METADATA_MATCH).code)
    sites.update(OPTIONS_MATCH_CALLERS)
    sites.add(METADATA_MATCH_CALLER)
    for first, call, returned in CALLERS:
        pc = first
        while pc < returned:
            sites.add(pc)
            pc += code.at(pc).size
        assert int(code.at(call).op_str, 16) == ENTRY
    for call, target in ((0x12703e, BUILD_CHECK), (0x127078, PATH), (0x12708b, OPTIONS),
        (METADATA_MATCH_CALLER, METADATA_MATCH), *((site, OPTIONS_MATCH) for site in OPTIONS_MATCH_CALLERS)):
        assert int(code.at(call).op_str, 16) == target
    add_sites(layout, code, sites)
    build_reference(image, layout, scratch)
    assembly, linker = scratch / 'original.s', scratch / 'link.ld'
    sections = []
    with assembly.open('a') as output:
        for name, address in (('build_table', BUILD_TABLE), ('build_string', BUILD_STRING), ('arena', ARENA_ADDRESS),
            ('empty_identity', EMPTY_IDENTITY)):
            sections.append(f'.{name} 0x{address & ~4095:x}:{{*(.{name})}}')
            output.write(f'.section .{name},"aw"\n.space 4096\n')
    linker.write_text(linker.read_text().rstrip()[:-1] + ' ' + ' '.join(sections) + ' }\n')
    run(['as', '--32', assembly, '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', linker, scratch / 'original.o', '-o', scratch / 'reference'])


def fixtures(image):
    build_pointer, build_bytes = image.read(BUILD_TABLE, 4), image.read(BUILD_STRING, 32)
    assert struct.unpack('<I', build_pointer)[0] == BUILD_STRING
    build = build_bytes.split(b'\0', 1)[0] + b'\0'
    assert build == b'02.09.27.09809\0'
    profiles = ('wrong_build', 'short_build', 'wrong_identity', 'wrong_address', 'empty_path',
        'plain_path', 'short_plain_path', 'aligned_zero', 'aligned_one', 'aligned_two', 'aligned_three',
        'long_path', 'unaligned_match', 'unaligned_end')
    scoped_paths = {'empty_path': b'', 'plain_path': b'levels/test', 'short_plain_path': b'a',
        'aligned_zero': b'\\levels', 'aligned_one': b'a\\levels', 'aligned_two': b'aa\\levels',
        'aligned_three': b'aaa\\levels', 'long_path': b'scenarios\\solo\\07b_forerunnership\\07b_forerunnership',
        'unaligned_match': b'\\scenarios', 'unaligned_end': b'a'}
    admitted = {'aligned_zero', 'aligned_one', 'aligned_two', 'aligned_three', 'long_path', 'unaligned_match'}
    rows = []
    for lane, (first, _, returned) in enumerate(CALLERS):
        for name in profiles:
            index = len(rows)
            esp = SP - 16 * (index % 4)
            base = esp - 0x180
            stack = bytearray((n * 23 + index * 17) & 255 for n in range(0x640))
            header_address = INPUTS + 0x80 if lane else esp + 4
            if name.startswith('unaligned_'):
                header_address += 1
                if not lane:
                    esp += 1
            arena, identity = 0x1300180 + 0x2000 * index, 0x0abc0120 + 0x13 * index
            header = bytearray(0x400)
            struct.pack_into('<II', header, 0, identity ^ (name == 'wrong_identity'), arena ^ (name == 'wrong_address'))
            path = scoped_paths.get(name, b'alpha') + b'\0'
            header[8:8 + len(path)] = path
            header[0x108:0x108 + len(build)] = build
            if name == 'wrong_build':
                header[0x108] = ord('1')
            if name == 'short_build':
                header[0x10b] = 0
            banks = [(BUILD_TABLE, build_pointer), (BUILD_STRING, build_bytes),
                (ARENA_ADDRESS, struct.pack('<I', arena)), (ARENA_IDENTITY, struct.pack('<I', identity))]
            if lane:
                banks.append((header_address, header))
            else:
                stack[header_address - base:header_address - base + len(header)] = header
            banks.append((base, stack))
            gp = [0x63000fd0, 0x458dd92a, 0x8204e86d, 0x7430def2, esp, 0x890fea31, 0xf0241028, header_address]
            rows.append(dict(id=index, name=f'{first:x}_{name}', phase=lane, entry=first,
                original_target=OPTIONS if name in admitted else 0,
                gameplay_entry=ENTRY, return_pc=returned, gp=gp, eflags=0x202 | (0x8d5 if index & 1 else 0),
                before_fp=[0x027f | ((index & 3) << 10), (index & 7) << 11, 0x1f80 | ((index & 3) << 13)],
                live_x87=[struct.pack('<QH', 0x9000000000000000 + (n << 57), 0x3fff + n).hex()
                    for n in range(index % 4)],
                banks=[dict(address=p, before=bytes(raw).hex()) for p, raw in sorted(banks)]))
    return rows


def comparator(checker, scratch):
    code = checker.read_text().replace('native_campaign_save_projectile_tu15.hpp',
        'native_campaign_checkpoint_validate_metadata_tu15.hpp')
    start = code.index('        const bool direct =')
    end = code.index('        check(abi.gp', start)
    code = code[:start] + '''        struct Boundary { std::uint32_t target; };
        SourcePhysicsWorldRuntimeServices services;
        services.required_owner = [&](auto &, const auto &call, auto &, const auto &) {
            check(!call.tail && call.instruction == 0x12708bu && call.target == 0x13ac60u, "actual saved options owner");
            throw Boundary{call.target};
        };
        std::uint32_t target = 0;
        try {
            native_campaign_checkpoint_validate_metadata_tu15(memory, abi, controls, services, observe);
        } catch (const Boundary &boundary) {
            target = boundary.target;
        }
        check(target == row.at("target"), "expected saved options owner");
''' + code[end:]
    code = code.replace('const auto flags = direct ? ~0u : ~0x10u;', 'const auto flags = ~0x10u;')
    code = code.replace('projectile provider/parent comparisons', 'persistent checkpoint metadata comparisons')
    driver = scratch / 'checkpoint-metadata-comparator.cpp'
    driver.write_text(code)
    return driver


def qualify_saved_options(scratch, checker, source, image):
    layout_path = scratch / 'metadata.json'
    layout = json.loads(layout_path.read_text())
    layout['required_owners'] = {}
    layout_path.write_text(json.dumps(layout))
    empty_identity = image.read(EMPTY_IDENTITY, 12)
    assert empty_identity == bytes(12)
    rows = []

    def append(name, accept, *, mode=1, count=1, coop=0, difficulty=2, rate=30, startup=1,
        ordinal=0, has_options=1, path=b'levels\\solo\\cairo', members=0, owned=False, change=None):
        index = len(rows)
        data = bytearray(0x1118)
        struct.pack_into('<IBxH', data, 0, mode & 0xffffffff, startup & 255, rate & 0xffff)
        struct.pack_into('<H', data, 0x120, ordinal & 0xffff)
        struct.pack_into('<HB', data, 0x12a, difficulty & 0xffff, coop)
        struct.pack_into('<II', data, 0x268, members, 0x27118400)
        data[0x26c:0x278] = b'alpha1alpha2'
        data[0x2cc] = has_options
        data[0x1c:0x1c + len(path)] = path
        for participant in range(count):
            row = 0x2d4 + participant * 0xe4
            struct.pack_into('<BBH', data, row, 1, int(not owned), participant % 4)
            if owned:
                data[row + 8:row + 14] = b'alpha1'
            struct.pack_into('<III', data, row + 0xe, participant + 1, 0x57, 0x8a)
        if change:
            address, value = change
            data[address:address + len(value)] = value
        banks = [(EMPTY_IDENTITY, empty_identity), (OPTIONS_ADDRESS, data),
            (SP - 0x100, bytes(256) + struct.pack('<I', OPTIONS_ADDRESS) + bytes(12))]
        rows.append(dict(id=index, name=name, expected=accept, options=OPTIONS_ADDRESS,
            entry=0x12708b, return_pc=0x127090, gameplay_entry=OPTIONS,
            gp=[0x70a47b14, 0x8204e86d, 0x457f3142, 0xf0241028, SP, 0x7430def2, OPTIONS_ADDRESS, 0x890fea31],
            eflags=0x202, before_fp=[0x27f, 0, 0x1f80], live_x87=[],
            banks=[dict(address=address, before=bytes(raw).hex()) for address, raw in sorted(banks)]))

    append('ordinary_campaign', True)
    append('campaign_coop_twice', True, count=2, coop=1)
    append('campaign_extra_solo', False, count=2)
    append('campaign_coop_lost_peer', False, coop=1)
    append('campaign_coop_overcapacity', False, coop=1, count=3)
    append('campaign_missing_difficulty', False, difficulty=-1)
    append('campaign_highest_difficulty', True, difficulty=3)
    append('campaign_no_options', False, has_options=0)
    append('noncampaign_full_capacity', True, mode=2, count=16)
    append('noncampaign_no_players', False, mode=2, count=0)
    append('third_mode_player', True, mode=3)
    append('third_mode_empty', False, mode=3, count=0)
    append('fourth_mode_empty', True, mode=4, count=0, has_options=0)
    append('fifth_mode_exact_profile', True, mode=5, count=0, has_options=0)
    append('outer_zero_mode', False, mode=0)
    append('invalid_mode', False, mode=6)
    append('negative_mode', False, mode=-1)
    append('minimum_rate', True, rate=1)
    append('maximum_rate', True, rate=300)
    append('over_rate', False, rate=301)
    append('negative_rate', False, rate=-1)
    append('startup_four', True, startup=4)
    append('startup_six', False, startup=6)
    append('max_ordinal', True, ordinal=15)
    append('invalid_ordinal', False, ordinal=16)
    append('empty_path', False, path=b'')
    append('active_member', True, members=1, owned=True)
    append('inactive_member', False, members=2, owned=True)
    append('duplicate_members', False, members=3, owned=True, change=(0x272, b'alpha1'))
    append('member_bits_outside_table', False, members=0x10001, owned=True)
    append('nonzero_local_identity', False, change=(0x2dc, b'alpha1'))
    append('missing_participant_identity', False, change=(0x2e2, bytes(12)))
    append('duplicate_participant', False, count=2, coop=1, change=(0x3c6, struct.pack('<III', 1, 0x57, 0x8a)))
    append('out_of_range_participant_local', False, change=(0x2d6, b'\x04\0'))

    observed = physical(scratch, rows, 'original-saved-options')
    for row in observed:
        assert row['completed'] and bool(row['boundary_gp'][0] & 255) == row['expected'], row['name']
        assert OPTIONS in row['executed_sites']
    pair_rows = options_match_fixtures()
    observed_pairs = physical(scratch, pair_rows, 'original-matching-checkpoint-options')
    for row in observed_pairs:
        assert row['completed'] and bool(row['boundary_gp'][0] & 255) == row['expected'], row['name']
        assert OPTIONS_MATCH in row['executed_sites']
    metadata_rows = metadata_match_fixtures(image, rows)
    observed_metadata = physical(scratch, metadata_rows, 'original-matching-checkpoint-metadata')
    for row in observed_metadata:
        assert row['completed'] and bool(row['boundary_gp'][0] & 255) == row['expected'], row['name']
        assert METADATA_MATCH in row['executed_sites']
    fixture = scratch / 'options-fixture.json'
    fixture.write_text(json.dumps(rows + pair_rows + metadata_rows))
    code = checker.read_text().replace('native_campaign_save_projectile_tu15.hpp',
        'native_campaign_checkpoint_validate_metadata_tu15.hpp')
    driver = scratch / 'checkpoint-options-comparator.cpp'
    driver.write_text(code[:code.index('int main(')] + '''
int main(int argc, char **argv) try {
    if (argc != 2) return 2;
    std::ifstream input(argv[1]);
    const auto rows = Json::parse(input);
    for (const auto &row : rows) {
        Memory memory;
        for (const auto &bank : row.at("banks"))
            memory.banks.emplace(bank.at("address"), decode(bank.at("before")));
        const auto options = row.at("options").get<std::uint32_t>();
        bool valid;
        if (row.contains("metadata")) {
            valid = native_campaign_checkpoint_metadata_matches_tu15(memory, options, row.at("saved").get<std::uint32_t>());
        } else if (row.contains("saved")) {
            valid = native_campaign_checkpoint_options_match_tu15(memory, options, row.at("saved").get<std::uint32_t>());
        } else {
            valid = native_campaign_checkpoint_saved_options_valid_tu15(memory, options);
        }
        if (valid != row.at("expected"))
            throw std::runtime_error(row.at("name").get<std::string>());
    }
    std::cout << rows.size() << " native options and metadata decisions match the original\\n";
    return 0;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\\n';
    return 1;
}
''')
    native = {}
    for name, compiler, flags in (('gcc', 'g++', ['-O2']), ('clang', 'clang++', ['-O2']),
        ('sanitizers', 'clang++', ['-O1', '-fsanitize=address,undefined'])):
        binary = scratch / (name + '-options')
        run([compiler, '-std=c++20', *flags, '-I', ROOT / 'include', '-I', ROOT / 'src', driver, source, '-o', binary])
        native[name] = run([binary, fixture])
        print(native[name], flush=True)
    return dict(comparisons=len(rows), original_accepted=sum(row['expected'] for row in rows),
        original_instructions=sum(row['original_instructions'] for row in observed),
        match_comparisons=len(pair_rows), original_matches=sum(row['expected'] for row in pair_rows),
        match_instructions=sum(row['original_instructions'] for row in observed_pairs),
        metadata_comparisons=len(metadata_rows), original_metadata_matches=sum(row['expected'] for row in metadata_rows),
        metadata_match_instructions=sum(row['original_instructions'] for row in observed_metadata), native_results=native)


def options_match_fixtures():
    saved = SP - 0x1b00
    rows = []

    def append(name, expected, *, mode=1, changes=(), member=False):
        current = bytearray(0x1118)
        struct.pack_into('<IBxH', current, 0, mode, 1, 30)
        struct.pack_into('<HB', current, 0x12a, 2, 0)
        map_name = b'levels\\solo\\cairo\0'
        current[0x1c:0x1c + len(map_name)] = map_name
        if member:
            current[0x2cc] = 1
            current[0x2cd:0x2d3] = b'alpha1'
            current[0x2d4] = 1
            current[0x2d6] = 3
            current[0x2dc:0x2e2] = b'alpha1'
        stored = current.copy()
        for address, raw in changes:
            stored[address:address + len(raw)] = raw
        index = len(rows) + 100
        entry = OPTIONS_MATCH_CALLERS[index % len(OPTIONS_MATCH_CALLERS)]
        sp = SP - 0x100
        banks = [(OPTIONS_ADDRESS, current), (saved, stored),
            (sp - 128, bytes(128) + struct.pack('<II', OPTIONS_ADDRESS, saved) + bytes(16))]
        rows.append(dict(id=index, name=name, expected=expected, options=OPTIONS_ADDRESS, saved=saved,
            entry=entry, return_pc=entry + 5, gameplay_entry=OPTIONS_MATCH,
            gp=[0x74100332, 0x458dd92a, 0x8204e86d, 0x7430def2, sp, 0x890fea31, saved, OPTIONS_ADDRESS],
            eflags=0x202, before_fp=[0x27f, 0, 0x1f80], live_x87=[],
            banks=[dict(address=address, before=bytes(raw).hex()) for address, raw in sorted(banks)]))

    append('matching_campaign', True)
    append('matching_coop_same_member_mask', True, member=True)
    append('map_case_mismatch', False, changes=((0x1c, b'L'),))
    append('map_suffix_mismatch', False, changes=((0x2c, b'r'),))
    append('game_mode_mismatch', False, changes=((0, b'\x02'),))
    append('tick_rate_mismatch', False, changes=((6, b'\x3c'),))
    append('difficulty_mismatch', False, changes=((0x12a, b'\x03'),))
    append('cooperative_flag_mismatch', False, changes=((0x12c, b'\x01'),))
    append('campaign_ignores_multiplayer_variant', True, changes=((0x140, b'\x01'),))
    append('member_bit_mismatch', False, member=True, changes=((0x2d6, b'\x04'),))
    append('member_owner_mismatch', False, member=True, changes=((0x2dc, b'\x01'),))
    append('member_presence_mismatch', False, member=True, changes=((0x2d4, b'\0'),))
    append('member_registration_mismatch', False, member=True, changes=((0x2d5, b'\x01'),))
    append('member_index_uses_low_five_bits', True, member=True, changes=((0x2d6, b'\x23'),))
    append('equal_variant', True, mode=2)
    append('variant_first_byte_mismatch', False, mode=2, changes=((0x134, b'\x80'),))
    append('variant_last_byte_mismatch', False, mode=2, changes=((0x263, b'\x80'),))
    append('native_mode_three_common_fields', True, mode=3, changes=((0x12a, b'\x03'),))
    append('native_mode_four_common_fields', True, mode=4)
    append('native_mode_five_common_fields', True, mode=5)
    append('native_mode_zero_common_fields', True, mode=0)
    return rows


def metadata_match_fixtures(image, option_rows):
    currently = OPTIONS_ADDRESS
    saved = SP - 0x1b00
    arena, identity = 0x1300180, 0x0abc0120
    build_bytes = image.read(BUILD_STRING, 32)
    destination_literal = b'levels\\solo\\cairo\0'
    rows = []

    def append(name, expected, *, change=None, stored_change=None, base=0):
        metadata = bytearray(0x1288)
        struct.pack_into('<II', metadata, 0, identity, arena)
        metadata[8:8 + len(destination_literal)] = destination_literal
        metadata[0x108:0x128] = build_bytes
        struct.pack_into('<I', metadata, 0x128, 0x1234ab00)
        opts = next(bank for bank in option_rows[base]['banks'] if bank['address'] == OPTIONS_ADDRESS)
        metadata[0x130:0x1248] = bytes.fromhex(opts['before'])
        struct.pack_into('<H', metadata, 0x1248, 1)
        file_metadata = metadata.copy()
        for target, edit in ((metadata, change), (file_metadata, stored_change)):
            if edit:
                address, raw = edit
                target[address:address + len(raw)] = raw
        sp = SP - 0x100
        banks = [(currently, metadata), (saved, file_metadata), (BUILD_TABLE, image.read(BUILD_TABLE, 4)),
            (BUILD_STRING, build_bytes), (ARENA_ADDRESS, struct.pack('<I', arena)),
            (ARENA_IDENTITY, struct.pack('<I', identity)), (EMPTY_IDENTITY, image.read(EMPTY_IDENTITY, 12)),
            (sp - 128, bytes(128) + struct.pack('<I', currently) + bytes(16))]
        rows.append(dict(id=len(rows) + 150, name=name, expected=expected, options=currently, saved=saved, metadata=True,
            entry=METADATA_MATCH_CALLER, return_pc=METADATA_MATCH_CALLER + 5, gameplay_entry=METADATA_MATCH,
            gp=[0x74100332, 0x458dd92a, 0x8204e86d, 0x7430def2, sp, 0x890fea31, 0x0123abcd, saved],
            eflags=0x202, before_fp=[0x27f, 0, 0x1f80], live_x87=[],
            banks=[dict(address=address, before=bytes(raw).hex()) for address, raw in sorted(banks)]))

    append('same_solo_checkpoint_metadata', True)
    append('same_coop_checkpoint_metadata', True, base=1)
    append('same_active_slot_checkpoint_metadata', True, base=26)
    append('bad_saved_build', False, stored_change=(0x108, b'1'))
    append('bad_saved_arena_identity', False, stored_change=(0, b'\0'))
    append('bad_saved_arena_address', False, stored_change=(4, b'\0'))
    append('compare_empty_saved_path', False, stored_change=(8, b'\0'))
    append('compare_saved_path_without_backslash', False, stored_change=(8, b'levels/solo/cairo\0'))
    append('compare_metadata_path_case', False, change=(8, b'L'))
    append('compare_checkpoint_metadata_id', False, change=(0x128, b'\x01'))
    append('compare_checkpoint_bsp', False, change=(0x1248, b'\x02'))
    append('compare_checkpoint_options_path_case', False, change=(0x14c, b'L'))
    append('compare_checkpoint_options_difficulty', False, change=(0x25a, b'\x03'))
    append('invalid_saved_checkpoint_options', False, stored_change=(0x25a, b'\x04'))
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    assert digest(NEW_DEFAULT) == NEW_PIN
    source = ROOT / 'src/campaign/ai/native_campaign_checkpoint_validate_metadata_tu15.cpp'
    checker = ROOT / 'tests/native_campaign_save_projectile_tu15_tests.cpp'
    inputs = (source, checker, OBSERVER, Path(__file__).resolve(),
        ROOT / 'include/halo2/native_campaign_checkpoint_validate_metadata_tu15.hpp',
        ROOT / 'src/campaign/native_campaign_cache_build_check_tu15.hpp',
        ROOT / 'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
        ROOT / 'tools/validate_native_campaign_checkpoint_file_publish_tu15.py',
        ROOT / 'tools/validate_native_campaign_ai_save_timer_tu15.py')
    hashes = {str(path.relative_to(ROOT)): digest(path) for path in inputs}
    image = Xbe(NEW_DEFAULT)
    reference(image, scratch)
    rows = fixtures(image)
    starts = {row['id']: row for row in physical(scratch,
        [dict(copy.deepcopy(row), return_pc=ENTRY) for row in rows], 'actual-metadata-entry')}
    observed = physical(scratch, rows, 'original-metadata-validation')
    native = []
    for lane, (_, caller, _) in enumerate(CALLERS):
        native += comparisons([row for row in observed if row['phase'] == lane], starts, caller)
    for row in observed:
        assert BUILD_CHECK in row['executed_sites'] and (not row['completed'] or row['boundary_gp'][0] & 255 == 0)
    fixture = scratch / 'metadata-fixture.json'
    fixture.write_text(json.dumps(native))
    driver = comparator(checker, scratch)
    outputs = {}
    for name, compiler, flags in (('gcc', 'g++', ['-O2']), ('clang', 'clang++', ['-O2']),
        ('sanitizers', 'clang++', ['-O1', '-fsanitize=address,undefined'])):
        binary = scratch / name
        run([compiler, '-std=c++20', *flags, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, source, '-o', binary])
        outputs[name] = run([binary, fixture])
        print(outputs[name], flush=True)
    options = qualify_saved_options(scratch, checker, source, image)
    assert hashes == {str(path.relative_to(ROOT)): digest(path) for path in inputs}
    report = dict(passed=True, original_image_sha256=NEW_PIN, original_body_sha256=BODY_PIN,
        original_callers=[list(map(hex, line)) for line in CALLERS], comparisons=len(native),
        original_instructions=sum(row['original_instructions'] for row in observed),
        complete_original_rejections=sum(row['completed'] for row in observed),
        native_separator_comparisons=sum(PATH in row['executed_sites'] for row in observed),
        genuine_saved_options_frames=sum(not row['completed'] for row in observed),
        ordered_stores=sum(len(row['stores']) for row in native), native_results=outputs, saved_options=options, source_hashes=hashes,
        owned_scratch=str(scratch), retained_large_artifacts=[], production_binding=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
