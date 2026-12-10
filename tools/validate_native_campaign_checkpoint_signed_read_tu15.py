#!/usr/bin/env python3
"""Compare the durable checkpoint's native profile path through the original queue call."""

import argparse
import copy
import hashlib
import json
import os
import struct
from pathlib import Path

from validate_native_campaign_checkpoint_file_publish_tu15 import (
    INPUTS, NEW_DEFAULT, NEW_PIN, OBSERVER, ROOT, SP, Xbe, _Code, add_sites, comparisons,
    complete_body, digest, physical, run,
)
from validate_native_campaign_checkpoint_read_header_tu15 import comparator as header_comparator
from validate_native_campaign_ai_save_timer_tu15 import build_reference, metadata

ENTRY, PATH, LOOKUP, APPEND, COPY = 0x21DEC0, 0x21CAC0, 0x21D210, 0x125200, 0x32A4E0
QUEUE, WAIT, PUMP = 0x2B7780, 0x2DBF74, 0x128870
PARENT, SUBMIT, RETURN = 0x1272A0, 0x1272BC, 0x1272C1
FULL_PARENT, FULL_SUBMIT, FULL_RETURN = 0x127310, 0x127320, 0x127325
PROFILE, READY, FALLBACK = 0x52D4A4, 0x56AFEC, 0x56B000
SUFFIX, TITLE = 0x4632F4, 0x1800000
HEADER_DEST, ARENA_DEST = INPUTS + 0x280, INPUTS + 0x2C0
TITLE_DIRECTORY, FALLBACK_DIRECTORY = b'e:\\tdata\\title\\saved\\', b'u:\\udata\\fallback\\'
SAVED_FILENAME = b'auxilary.bin'


def table(group):
    return TITLE + 0xBEF8 + group * 0x40004


def reference(image, scratch):
    code = _Code(image, '.text')
    layout = metadata(image)
    layout['required_owners'] = {str(QUEUE): 'signed read queue', str(WAIT): 'profile wait', str(PUMP): 'profile pump'}
    sites = set()
    owner_hashes = {}
    for owner in (ENTRY, PATH, LOOKUP, APPEND, COPY):
        original = complete_body(code, owner).code
        owner_hashes[hex(owner)] = hashlib.sha256(b''.join(code.at(site).bytes for site in sorted(original))).hexdigest()
        sites.update(original)
    for start, end in ((PARENT, RETURN), (FULL_PARENT, FULL_RETURN)):
        pc = start
        while pc < end:
            sites.add(pc)
            pc += code.at(pc).size
    for site, target in ((SUBMIT, ENTRY), (FULL_SUBMIT, ENTRY), (0x126E7E, ENTRY),
        (0x21DED2, PATH), (0x21CB00, LOOKUP), (0x21DEE0, APPEND), (0x21DF11, QUEUE),
        (0x21CB14, COPY), (0x125247, COPY), (0x21CAE8, WAIT), (0x21CAED, PUMP)):
        operation = code.at(site)
        assert operation.mnemonic == 'call' and int(operation.op_str, 16) == target
    literal = image.read(SUFFIX, 16)
    assert literal.split(b'\0', 1)[0] == SAVED_FILENAME
    add_sites(layout, code, sites)
    build_reference(image, layout, scratch)
    link, assembly = scratch / 'link.ld', scratch / 'original.s'
    original_linker = link.read_text()
    pages = ({PROFILE & ~4095, READY & ~4095, FALLBACK, SUFFIX & ~4095} |
        {table(group) & ~4095 for group in (0, 3)})
    sections = []
    with assembly.open('a') as output:
        for index, address in enumerate(sorted(pages)):
            if f'0x{address:x}:' in original_linker:
                continue
            section = f'.signed_profile{index}'
            sections.append(f'{section} 0x{address:x}:{{*({section})}}')
            output.write(f'.section {section},"aw"\n.space 4096\n')
    link.write_text(original_linker.rstrip()[:-1] + ' ' + ' '.join(sections) + '}\n')
    run(['as', '--32', assembly, '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', link, scratch / 'original.o', '-o', scratch / 'reference'])
    return owner_hashes, literal


def directory_record(path):
    assert len(path) < 64 and b'\0' not in path
    return (path + b'\0').ljust(64, b'\xa5')


def cases(literal):
    # Profile banks represent original directory rows. Queue outcomes are never supplied.
    profiles = (
        ('selector_bit21', 0x200051, 0, 0, None, None, 0),
        ('profile_discovery_pending', 0x61, 0, 0, None, None, WAIT),
        ('fallback_disabled', 0x762, 1, 0, None, None, 0),
        ('fallback_empty', 0x562, 1, 1, None, None, 0),
        ('fallback_negative_count', 0x562, 1, 1, None, None, 0),
        ('fallback_all_rows_miss', 0x562, 1, 1, None, None, 0),
        ('fallback_first_match', 0x362, 1, 1, None, FALLBACK_DIRECTORY, QUEUE),
        ('fallback_skips_empty_and_other', 0x462, 1, 1, None, FALLBACK_DIRECTORY + b'x\\', QUEUE),
        ('fallback_full_read', 0x462, 1, 1, None, FALLBACK_DIRECTORY + b'yz\\', QUEUE),
        ('title_first', 0x1, 1, 1, 2, TITLE_DIRECTORY, QUEUE),
        ('title_selected_group', 0x135, 1, 1, 2, TITLE_DIRECTORY + b'x\\', QUEUE),
        ('title_selected_group_empty', 0x135, 1, 1, 0, None, 0),
        ('title_out_of_range', 0x335, 1, 1, 2, None, 0),
        ('title_exact_last_row', 0x235, 1, 1, 3, TITLE_DIRECTORY + b'yz\\', QUEUE),
        ('title_empty_directory', 0x1, 1, 1, 1, b'', QUEUE),
        ('title_max_directory', 0x1, 1, 1, 1, b'p' * 62 + b'\\', QUEUE),
        ('title_full_read', 0x135, 1, 1, 2, TITLE_DIRECTORY + b'wxy\\', QUEUE),
    )
    rows = []
    for index, (name, selector, ready, fallback, title_count, path, target) in enumerate(profiles):
        base, esp = SP - 1500, SP - (index % 5) * 4
        stack = bytearray((position * 67 + index * 31) & 255 for position in range(1720))
        full = name.endswith('full_read')
        struct.pack_into('<2I', stack, esp - base, 0x126C82 if full else 0x126BE1, HEADER_DEST)
        banks = {base: stack, PROFILE: struct.pack('<I', TITLE if title_count is not None else 0),
            READY: bytes((ready, 0xa4, 0xc2, fallback)), SUFFIX: literal}
        if title_count is not None:
            entries = [directory_record(b'e:\\other\\')] * title_count
            if path is not None:
                entries[(selector >> 8) & 0x1fff] = directory_record(path)
            banks[table((selector >> 4) & 15)] = struct.pack('<I', title_count) + b''.join(entries)
        else:
            ids = (0x362, 0xffffffff, 0x462)
            count = 0 if name == 'fallback_empty' else -1 if name == 'fallback_negative_count' else len(ids)
            entries = [directory_record(b'u:\\other\\')] * len(ids)
            if path is not None:
                entries[ids.index(selector)] = directory_record(path)
            banks[FALLBACK] = struct.pack('<i', count) + b''.join(struct.pack('<I', ident) + record
                for ident, record in zip(ids, entries, strict=True))
        gp = [0x3fe000, 0x3fe000 if full else 0x1288, ARENA_DEST if full else 0x2878bcad, 0xf402b76e,
            esp, 0x9024538e, 0x78c6f18e, selector]
        rows.append(dict(id=index, name=name, phase=0, entry=FULL_PARENT if full else PARENT, gameplay_entry=ENTRY,
            return_pc=FULL_RETURN if full else RETURN, original_target=target, expected_path=None if path is None else path.hex(),
            full=full, gp=gp, eflags=0x202 | (0x8d5 if index & 1 else 0),
            before_fp=[0x027f | ((index & 3) << 10), (index & 7) << 11, 0x1f80 | ((index & 3) << 13)],
            live_x87=[struct.pack('<QH', 0x9600000000000000 + (k << 57), 0x3fff + k).hex()
                for k in range(index % 4)],
            banks=[dict(address=address, before=data.hex()) for address, data in sorted(banks.items())]))
    return rows


def check_queue_frame(row):
    if row['original_target'] != QUEUE:
        if not row['original_target']:
            assert row['boundary_gp'][0] & 255 == 0
        return
    path, _, _, _, esp, _, state, selector = row['boundary_gp']
    bank = next(bank for bank in row['banks'] if bank['address'] <= esp < bank['address'] + len(bank['after']) // 2)
    after = bytes.fromhex(bank['after'])
    assert path == esp + 0x20 and selector == row['gp'][7], row['name']
    expected = bytes.fromhex(row['expected_path']) + SAVED_FILENAME + b'\0'
    assert after[path - bank['address']:path - bank['address'] + len(expected)] == expected, row['name']
    arguments = struct.unpack_from('<6I', after, esp - bank['address'])
    if row['full']:
        assert arguments == (0x21DF16, 0, 0, ARENA_DEST, 0x3fe000, 0), row['name']
    else:
        assert arguments == (0x21DF16, HEADER_DEST, 0x1288, 0, 0x3fcd78, 0), row['name']
    assert state == row['gp'][4] - 0x10c, row['name']


def comparator(checker, scratch):
    code = header_comparator(checker, scratch).read_text()
    code = code.replace('native_campaign_checkpoint_read_header_tu15.hpp',
        'native_campaign_checkpoint_signed_read_tu15.hpp')
    start = code.index('            check(!call.tail')
    end = code.index('            throw Child', start)
    code = code[:start] + '''            check(!call.tail && ((call.target == 0x2b7780u && call.instruction == 0x21df11u) ||
                (call.target == 0x2dbf74u && call.instruction == 0x21cae8u) ||
                (call.target == 0x128870u && call.instruction == 0x21caedu)), "original signed read owner");
''' + code[end:]
    start = code.index('            const auto phase =')
    end = code.index('        } catch', start)
    code = code[:start] + '''            native_campaign_checkpoint_signed_read_tu15(memory, abi, controls, services, observe);
''' + code[end:]
    code = code.replace('target ? ~0x10u : ~0u', '~0u').replace('persistent header-reader comparisons',
        'persistent signed-read path comparisons')
    driver = scratch / 'checkpoint-signed-read-comparator.cpp'
    driver.write_text(code)
    return driver


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    assert digest(NEW_DEFAULT) == NEW_PIN
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    source = ROOT / 'src/campaign/ai/native_campaign_checkpoint_signed_read_tu15.cpp'
    checker = ROOT / 'tests/native_campaign_save_projectile_tu15_tests.cpp'
    proof = (source, checker, OBSERVER, Path(__file__).resolve(),
        ROOT / 'include/halo2/native_campaign_checkpoint_signed_read_tu15.hpp',
        ROOT / 'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
        ROOT / 'src/physics/runtime/native_tu15_live_support_leaves.hpp',
        ROOT / 'src/physics/runtime/native_tu15_live_support_systems.hpp',
        ROOT / 'tools/validate_native_campaign_checkpoint_read_header_tu15.py',
        ROOT / 'tools/validate_native_campaign_checkpoint_file_publish_tu15.py')
    hashes = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    owners, literal = reference(Xbe(NEW_DEFAULT), scratch)
    rows = cases(literal)
    entries = [dict(copy.deepcopy(row), return_pc=ENTRY) for row in rows]
    observed = physical(scratch, rows, 'original-signed-read')
    prefixes = {row['id']: row for row in physical(scratch, entries, 'original-signed-read-parents')}
    for row in observed:
        check_queue_frame(row)
    header = comparisons([row for row in observed if not row['full']], prefixes, SUBMIT)
    full = comparisons([row for row in observed if row['full']], prefixes, FULL_SUBMIT)
    fixture = scratch / 'signed-read.json'
    fixture.write_text(json.dumps(header + full))
    driver = comparator(checker, scratch)
    outputs = {}
    for compiler in ('g++', 'clang++'):
        binary = scratch / compiler
        run([compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, source, '-o', binary])
        outputs[compiler] = run([binary, fixture])
        print(outputs[compiler], flush=True)
    assert hashes == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN, original_owner_sha256=owners,
        comparisons=len(rows), header_parent_frames=len(header), full_arena_parent_frames=len(full),
        physical_queue_entries=sum(row['original_target'] == QUEUE for row in observed),
        physical_rejections=sum(row['completed'] for row in observed),
        physical_wait_entries=sum(row['original_target'] == WAIT for row in observed),
        original_instructions=sum(row['original_instructions'] for row in observed),
        ordered_stores=sum(len(row['stores']) for row in header + full),
        instruction_patches=[], supplied_original_outcomes=False, native_results=outputs, source_hashes=hashes,
        owned_scratch=str(scratch), retained_large_artifacts=[], production_binding=False, live_file_io=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
