#!/usr/bin/env python3
"""Compare checkpoint write request submission to the original 1AAC60."""

import argparse
import copy
import json
import os
import struct
from pathlib import Path

from validate_native_campaign_checkpoint_file_publish_tu15 import (
    INPUTS, NEW_DEFAULT, NEW_PIN, OBSERVER, ROOT, SP, STOP, Xbe, _Code, add_sites, comparisons,
    complete_body, digest, physical, reference as file_reference, run,
)

ENTRY, CALLER, AFTER_ACQUIRE = 0x1AAC60, 0x21BC9B, 0x1AACD6
ACQUIRE, PUBLISH = 0x123270, 0x123380
SUBMITTED = 0x4EF1C0
READY, TRANSFERRED, JOB = INPUTS + 0x104, INPUTS + 0x108, INPUTS + 0x200


def reference(image, scratch):
    file_reference(image, scratch)
    metadata = scratch / 'metadata.json'
    layout = json.loads(metadata.read_text())
    layout['required_owners'] = {str(ACQUIRE): 'acquire request record', str(PUBLISH): 'publish request record'}
    code = _Code(image, '.text')
    assert code.at(CALLER).op_str == '0x1aac60'
    add_sites(layout, code, {CALLER} | complete_body(code, ENTRY).code.keys())
    metadata.write_text(json.dumps(layout))

    linker, assembly = scratch / 'link.ld', scratch / 'original.s'
    previous = linker.read_text()
    address = SUBMITTED & ~4095
    assert f'0x{address:x}:' not in previous
    linker.write_text(previous.rstrip()[:-1] + f' .submitted 0x{address:x}:{{*(.submitted)}} }}\n')
    with assembly.open('a') as output:
        output.write('.section .submitted,"aw"\n.space 4096\n')
    run(['as', '--32', assembly, '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', linker, scratch / 'original.o', '-o', scratch / 'reference'])


def cases():
    profiles = (
        ('direct_write', 0, 3, 125, TRANSFERRED, 1, False),
        ('staged_write', 0, 2, 32, TRANSFERRED, 65, False),
        ('zero_bytes_optional_count', 0, 3, 0, 0, 0xffffffff, False),
        ('output_aliases_handle_argument', 0, 3, 4, SP, 64, False),
        ('publish_staged_descriptor', 1, 2, 4096, TRANSFERRED, 1, False),
        ('publish_direct_descriptor', 1, 3, 7, TRANSFERRED, 65, False),
        ('publish_zero_descriptor', 1, 3, 0, 0, 25, False),
        ('publish_descending_copy', 1, 2, 48, TRANSFERRED, 91, True),
    )
    rows = []
    for index, (name, phase, mode, length, count, submitted, descending) in enumerate(profiles):
        stack = bytearray((offset * 17 + index * 23) & 255 for offset in range(400))
        handle, data, position, flags, priority = 0x64783658, INPUTS + 0x900, index * 13, index & 1, 8
        if phase == 0:
            struct.pack_into('<7I', stack, 320, handle, data, length, position, flags, priority, mode)
        else:
            struct.pack_into('<10I', stack, 328, handle, data, length, position, count, 0, flags, 0, 0, 0)
            struct.pack_into('<8I', stack, 368, STOP, handle, data, length, position, flags, priority, mode)
        banks = {SP - 320: stack, READY: struct.pack('<2I', 0x16d9c295, 0xbadbeef),
            JOB - 48: bytes([0xa5]) * 112, SUBMITTED: struct.pack('<I', submitted)}
        rows.append(dict(id=index, name=name, phase=phase, entry=AFTER_ACQUIRE if phase else CALLER,
            gameplay_entry=AFTER_ACQUIRE if phase else ENTRY, return_pc=STOP,
            original_target=PUBLISH if phase else ACQUIRE,
            gp=[JOB if phase else count, 0x9324823a, 0x84922d73, READY, SP, 0x35725891, 0xf0126574, 0x30c7fe39],
            eflags=0x602 if descending else 0x202, before_fp=[0x027f, 0, 0x1f80], live_x87=[],
            banks=[dict(address=address, before=data.hex()) for address, data in sorted(banks.items())]))
    return rows


def comparator(checker, scratch):
    code = checker.read_text().replace('native_campaign_save_projectile_tu15.hpp',
        'native_campaign_checkpoint_write_request_tu15.hpp')
    start = code.index('        const bool direct =')
    end = code.index('        check(abi.gp', start)
    code = code[:start] + '''        struct Child { std::uint32_t target; };
        SourcePhysicsWorldRuntimeServices services;
        services.required_owner = [&](auto &, const auto &call, auto &, const auto &) {
            check(!call.tail && ((call.target == 0x123270u && call.instruction == 0x1aacd1u) ||
                (call.target == 0x123380u && call.instruction == 0x1aacfbu)), "actual queue service");
            throw Child{call.target};
        };
        std::uint32_t target = 0;
        try {
            const auto phase = static_cast<NativeCheckpointWriteRequestPhaseTu15>(row.at("phase").get<unsigned>());
            native_campaign_checkpoint_write_request_tu15(memory, abi, controls, services, observe, phase);
        } catch (const Child &child) {
            target = child.target;
        }
        check(target == row.at("target").get<std::uint32_t>(), "queue service reached");
''' + code[end:]
    code = code.replace('direct ? ~0u : ~0x10u', '~0u')
    code = code.replace('''        for (const auto &bank : row.at("banks"))
            check(memory.banks.at(bank.at("address")) == decode(bank.at("after")), "retained bank and stack bytes");''',
        '''        for (const auto &bank : row.at("banks")) {
            const auto base = bank.at("address").get<std::uint32_t>();
            const auto &actual = memory.banks.at(base);
            const auto expected = decode(bank.at("after"));
            const auto difference = std::mismatch(actual.begin(), actual.end(), expected.begin());
            if (difference.first != actual.end())
                check(false, "retained byte at " + std::to_string(base + std::distance(actual.begin(), difference.first)) +
                    " (native " + std::to_string(std::to_integer<unsigned>(*difference.first)) +
                    ", original " + std::to_string(std::to_integer<unsigned>(*difference.second)) + ")");
        }''')
    code = code.replace('projectile provider/parent comparisons', 'checkpoint write request comparisons')
    driver = scratch / 'checkpoint-write-request-comparator.cpp'
    driver.write_text(code)
    return driver


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    assert digest(NEW_DEFAULT) == NEW_PIN
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    source = ROOT / 'src/campaign/ai/native_campaign_checkpoint_write_request_tu15.cpp'
    checker = ROOT / 'tests/native_campaign_save_projectile_tu15_tests.cpp'
    proof = (source, checker, OBSERVER, Path(__file__).resolve(),
        ROOT / 'include/halo2/native_campaign_checkpoint_write_request_tu15.hpp',
        ROOT / 'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
        ROOT / 'tools/validate_native_campaign_checkpoint_file_publish_tu15.py',
        ROOT / 'tools/validate_native_campaign_checkpoint_staging_release_tu15.py')
    hashes = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    reference(Xbe(NEW_DEFAULT), scratch)
    rows = cases()
    entries = [dict(copy.deepcopy(row), return_pc=ENTRY) for row in rows if not row['phase']]
    observed = physical(scratch, rows, 'original-checkpoint-write')
    prefixes = {row['id']: row for row in physical(scratch, entries, 'original-checkpoint-write-caller')}
    native = comparisons(observed, prefixes, CALLER)
    fixture = scratch / 'checkpoint-write-request.json'
    fixture.write_text(json.dumps(native))
    driver = comparator(checker, scratch)
    outputs = {}
    for compiler in ('g++', 'clang++'):
        binary = scratch / compiler
        run([compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, source, '-o', binary])
        outputs[compiler] = run([binary, fixture])
        print(outputs[compiler], flush=True)
    assert hashes == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN, comparisons=len(native),
        true_caller_frames=len(prefixes), publish_frames=sum(row['target'] == PUBLISH for row in native),
        ordered_stores=sum(len(row['stores']) for row in native), native_results=outputs, source_hashes=hashes,
        owned_scratch=str(scratch), retained_large_artifacts=[], production_binding=False, live_file_io=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
