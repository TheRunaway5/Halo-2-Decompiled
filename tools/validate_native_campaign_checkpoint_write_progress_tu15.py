#!/usr/bin/env python3
"""Compare the native checkpoint write worker and its actual caller on physical i386."""

import argparse
import copy
import hashlib
import json
import os
import struct
from pathlib import Path

from generate_physics_live_support_tu15 import complete_body
from validate_native_campaign_ai_save_timer_tu15 import (
    INPUTS, NEW_DEFAULT, NEW_PIN, OBSERVER, ROOT, SP, STOP, Xbe, _Code,
    build_reference, digest, physical, run,
)
from validate_native_campaign_checkpoint_file_publish_tu15 import add_sites, comparisons

ENTRY, CALLER, RETURN = 0x1AABC0, 0x12362F, 0x12363C
AFTER_SEEK, AFTER_WRITE = 0x1AABE8, 0x1AAC15
SEEK, WRITE, CLOSE = 0x2DC378, 0x2DC21E, 0x2DC5A0
ACTIVE_NODE, CHUNK, CHUNK_BYTES = 0x51DB10, 0x47B14C, 0x40000
NODE, OUTPUT, BUFFER = INPUTS + 0x100, INPUTS + 0x200, INPUTS + 0x300
REQUEST = NODE + 8
FILE, NONE = 0xEA34018A, 0xFFFFFFFF
CALLER_SITES = (CALLER, 0x123632, 0x123633, 0x123639)


def reference(image, scratch):
    code = _Code(image, '.text')
    worker = complete_body(code, ENTRY).code
    assert code.at(0x123639).op_str == 'dword ptr [esi + 0x34]'
    assert all(code.at(site).op_str == hex(target) for site, target in (
        (0x1AABE3, SEEK), (0x1AAC10, WRITE), (0x1AAC49, CLOSE)))
    source_chunk = image.read(CHUNK, 4)
    assert struct.unpack('<I', source_chunk)[0] == CHUNK_BYTES
    layout = dict(sites=[], stop=STOP, required_owners={str(SEEK): 'seek', str(WRITE): 'write', str(CLOSE): 'close'})
    add_sites(layout, code, worker.keys() | set(CALLER_SITES))
    build_reference(image, layout, scratch)

    assembly, linker = scratch / 'original.s', scratch / 'link.ld'
    name = '.checkpoint_chunk'
    with assembly.open('a') as stream:
        stream.write(f'\n.section {name},"aw"\n.byte ' + ','.join(str(byte) for byte in source_chunk) + '\n')
    linker.write_text(linker.read_text().rstrip()[:-1] + f' {name} 0x{CHUNK:x}:{{*({name})}} }}\n')
    run(['as', '--32', assembly, '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', linker, scratch / 'original.o', '-o', scratch / 'reference'])
    def code_hash(sites):
        return hashlib.sha256(b''.join(bytes(code.at(pc).bytes) for pc in sites)).hexdigest()

    return {hex(ENTRY): code_hash(sorted(worker)), hex(CALLER): code_hash(CALLER_SITES)}, set(worker)


def inputs():
    rows = []

    def append(name, phase, *, total=0x9000, progress=0x400, position=0x4009, output=OUTPUT,
            file_flags=0, sought=0x4009, transfer=0, requested=0x1000, target=0, eax=0x9D840002):
        serial = len(rows)
        sp = SP - (serial % 4) * 4
        stack = bytearray((serial * 19 + lane * 37 + 7) & 255 for lane in range(256))
        node = bytearray((serial * 17 + lane * 11 + 2) & 255 for lane in range(0x48))
        struct.pack_into('<6IB', node, 8, FILE, BUFFER, total, position, output, progress, file_flags)
        struct.pack_into('<I', node, 0x34, ENTRY)
        gp = [0x8A743012 + serial * 79 + lane * 159 for lane in range(8)]
        gp[4] = sp
        if phase == 0:
            gp[6] = NODE
        else:
            gp[0], gp[3], gp[6] = sought if phase == 1 else eax, 0, REQUEST
            if phase == 2:
                gp[7] = requested
            # The worker has four retained register slots and a callee-clean
            # return to the same indirect dispatcher that entered 1AABC0.
            struct.pack_into('<6I', stack, 192, 0xA41733F0, NODE, 0x88F14239,
                NONE if phase == 1 else transfer, RETURN, 0)
        banks = {sp - 192: stack, NODE: node, OUTPUT: struct.pack('<I', 0xDA330001 + serial),
            ACTIVE_NODE: struct.pack('<I', 0x91005701 + serial), CHUNK: struct.pack('<I', CHUNK_BYTES)}
        rows.append(dict(id=serial, name=name, phase=phase, original_target=target,
            entry=(CALLER, AFTER_SEEK, AFTER_WRITE)[phase], gameplay_entry=(ENTRY, AFTER_SEEK, AFTER_WRITE)[phase],
            return_pc=RETURN, gp=gp, eflags=0x202 | (0x8D5 if serial % 2 else 0),
            before_fp=[0x27F | (serial % 4) << 10, ((serial % 8) << 11) | (serial * 7 % 64),
                0x1F80 | (serial % 4) << 13 | (serial * 13 % 64)],
            live_x87=[struct.pack('<QH', 0x8000000000000000 | i << 57, 0x3FFF + i).hex()
                for i in range(serial % 4)],
            banks=[dict(address=address, before=data.hex()) for address, data in sorted(banks.items())]))

    append('true_dispatcher_seek', 0, target=SEEK)
    append('true_dispatcher_negative_offset_seek', 0, position=0x80000001, file_flags=0x81, target=SEEK)
    append('seek_failed_returns_complete_without_count_store', 1, sought=NONE, file_flags=0x80)
    append('seek_failed_closes_without_count_store', 1, sought=NONE, file_flags=1, target=CLOSE)
    append('write_tail_smaller_than_chunk', 1, total=CHUNK_BYTES + 6, progress=CHUNK_BYTES + 3, target=WRITE)
    append('write_exact_chunk', 1, total=2 * CHUNK_BYTES, progress=CHUNK_BYTES, target=WRITE)
    append('write_caps_one_extra_byte', 1, total=2 * CHUNK_BYTES + 1, progress=CHUNK_BYTES, target=WRITE)
    append('write_caps_unsigned_remaining', 1, total=0x80000007, progress=5, target=WRITE)
    append('write_zero_remaining', 1, total=17, progress=17, target=WRITE)
    append('write_uses_modular_buffer_offset', 1, total=2, progress=0xFFFFFFFD, target=WRITE)
    append('write_full_chunk_continues_without_count_or_close', 2, total=2 * CHUNK_BYTES,
        progress=6, position=0xFFFFFFF0, requested=CHUNK_BYTES, transfer=CHUNK_BYTES, file_flags=1)
    append('write_full_final_completes_and_sets_count', 2, total=0x505,
        progress=0x500, requested=5, transfer=5, eax=0)
    append('write_full_final_closes_without_count_sink', 2, total=0x505, progress=0x500, requested=5,
        transfer=5, output=0, file_flags=0x83, target=CLOSE)
    append('write_short_sets_cumulative_count', 2, total=0x899,
        progress=0x500, requested=12, transfer=7, eax=1)
    append('write_short_closes_after_count_store', 2, total=0x899,
        progress=0x500, requested=12, transfer=7, file_flags=1, target=CLOSE)
    append('write_zero_transferred_sets_prior_progress', 2, progress=99, requested=11, transfer=0, eax=1)
    append('write_empty_request_finishes', 2, total=0, progress=0, requested=0, transfer=0, output=0)
    append('write_count_sink_aliases_file_position', 2, total=0x505, progress=0x500,
        requested=5, transfer=5, output=REQUEST + 0x0C)
    append('write_count_sink_alias_changes_close_gate', 2, total=0x505, progress=0x500,
        requested=5, transfer=5, output=REQUEST + 0x18, target=CLOSE)
    return rows


def assert_cases(rows):
    for row in rows:
        assert row['live_x87_unchanged'] and not row['pending_x87_temporaries'], row['name']
        sites = [store['instruction'] for store in row['writes']]
        if row['phase'] == 0:
            assert sites[:3] == [0x123632, 0x123633, 0x123639] and sites[-1] == 0x1AABE3
        if row['original_target'] == WRITE:
            assert sites[-1] == 0x1AAC10
            count = next(store for store in row['writes'] if store['instruction'] == 0x1AAC0B)
            state = bytes.fromhex(next(bank['before'] for bank in row['banks'] if bank['address'] == NODE))
            total, progress = struct.unpack_from('<I', state, 0x10)[0], struct.unpack_from('<I', state, 0x1C)[0]
            assert int.from_bytes(bytes.fromhex(count['written']), 'little') == min((total - progress) & NONE, CHUNK_BYTES)
        if row['phase'] == 2:
            assert sites[:2] == [0x1AAC23, 0x1AAC29]
        if row['original_target'] == CLOSE:
            assert sites[-1] == 0x1AAC49


def comparator(checker, scratch):
    code = checker.read_text().replace('native_campaign_save_projectile_tu15.hpp',
        'native_campaign_checkpoint_write_progress_tu15.hpp')
    start = code.index('        const bool direct =')
    end = code.index('        check(abi.gp', start)
    code = code[:start] + '''        struct Child { std::uint32_t target; };
        SourcePhysicsWorldRuntimeServices services;
        services.required_owner = [&](auto &, const auto &call, auto &, const auto &) {
            const bool actual = (call.target == 0x2dc378u && call.instruction == 0x1aabe3u) ||
                (call.target == 0x2dc21eu && call.instruction == 0x1aac10u) ||
                (call.target == 0x2dc5a0u && call.instruction == 0x1aac49u);
            check(!call.tail && actual, "actual worker file call");
            throw Child{call.target};
        };
        std::uint32_t target = 0;
        try {
            const auto phase = static_cast<NativeCheckpointWriteProgressPhaseTu15>(row.at("phase").get<unsigned>());
            native_campaign_checkpoint_write_progress_tu15(memory, abi, controls, services, observe, phase);
        } catch (const Child &child) {
            target = child.target;
        }
        check(target == row.at("target").get<std::uint32_t>(), "actual file owner reached");
''' + code[end:]
    code = code.replace('const auto flags = direct ? ~0u : ~0x10u;',
        'const auto flags = row.at("defined_flags").get<std::uint32_t>();')
    code = code.replace('projectile provider/parent comparisons', 'checkpoint write progress comparisons')
    driver = scratch / 'checkpoint-write-progress-comparator.cpp'
    driver.write_text(code)
    return driver


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    assert digest(NEW_DEFAULT) == NEW_PIN
    checker = ROOT / 'tests/native_campaign_save_projectile_tu15_tests.cpp'
    source = ROOT / 'src/campaign/ai/native_campaign_checkpoint_write_progress_tu15.cpp'
    proof = (source, checker, OBSERVER, Path(__file__).resolve(),
        ROOT / 'include/halo2/native_campaign_checkpoint_write_progress_tu15.hpp',
        ROOT / 'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
        ROOT / 'tools/validate_native_campaign_checkpoint_file_publish_tu15.py',
        ROOT / 'tools/validate_native_campaign_ai_save_timer_tu15.py',
        ROOT / 'tools/validate_native_geometry_tu15.py')
    hashes = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    owner_hashes, worker_sites = reference(Xbe(NEW_DEFAULT), scratch)
    rows = inputs()
    prefixes = [dict(copy.deepcopy(row), return_pc=ENTRY) for row in rows if row['phase'] == 0]
    observed = physical(scratch, rows, 'original-checkpoint-write-progress')
    entries = {entry['id']: entry for entry in physical(scratch, prefixes, 'actual-checkpoint-write-worker-entry')}
    assert_cases(observed)
    native = comparisons(observed, entries, caller=CALLER)
    for row in native:
        # XOR EBX and TEST flags leave AF undefined. The actual writer's
        # pointer addition and the unsigned continuation CMP define AF.
        defined_af = row['target'] == WRITE or (not row['target'] and not row['expected_gp'][0])
        row['defined_flags'] = NONE if defined_af else NONE ^ 0x10
    fixture = scratch / 'checkpoint-write-progress.json'
    fixture.write_text(json.dumps(native))
    driver = comparator(checker, scratch)
    outputs = {}
    for compiler in ('g++', 'clang++'):
        binary = scratch / compiler
        run([compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, source, '-o', binary])
        outputs[compiler] = run([binary, fixture])
        print(outputs[compiler], flush=True)
    changed = [str(path.relative_to(ROOT)) for path in proof if hashes[str(path.relative_to(ROOT))] != digest(path)]
    assert not changed, f'Qualification inputs changed during the run: {changed}'
    visited = set().union(*(set(row['executed_sites']) for row in observed))
    assert worker_sites <= visited
    report = dict(passed=True, original_image_sha256=NEW_PIN, original_owners=owner_hashes,
        original_instructions=sum(row['original_instructions'] for row in observed), worker_sites=len(worker_sites),
        original_chunk_bytes=CHUNK_BYTES, comparisons=len(native), true_caller_frames=len(entries),
        seek_handoffs=sum(row['target'] == SEEK for row in native), write_handoffs=sum(row['target'] == WRITE for row in native),
        close_handoffs=sum(row['target'] == CLOSE for row in native),
        done_returns=sum(not row['target'] and row['expected_gp'][0] == 1 for row in native),
        continued_returns=sum(not row['target'] and row['expected_gp'][0] == 0 for row in native),
        ordered_stores=sum(len(row['stores']) for row in native), native_results=outputs, source_hashes=hashes,
        owned_scratch=str(scratch), retained_large_artifacts=[], production_binding=False, live_file_io=False,
        cases=[dict(name=row['name'], phase=row['phase'], target=hex(row['target']) if row['target'] else None)
            for row in native])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
