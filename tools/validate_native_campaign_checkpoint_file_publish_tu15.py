#!/usr/bin/env python3
"""Verify native 21BC00 admission, staging copy, and direct completion phases."""

import argparse
import copy
import json
import os
import struct
from pathlib import Path

from capstone import CS_AC_READ, CS_AC_WRITE
from capstone.x86_const import X86_OP_MEM

from generate_physics_live_support_tu15 import complete_body
from validate_native_campaign_ai_save_timer_tu15 import (
    INPUTS, NEW_DEFAULT, NEW_PIN, OBSERVER, ROOT, SP, STOP, Xbe, _Code, digest, physical, run,
)
from validate_native_campaign_checkpoint_staging_release_tu15 import STATE, reference as staging_reference

ENTRY, CALLER, RETURN = 0x21BC00, 0x12698C, 0x126991
AFTER_ALLOC, AFTER_SUBMIT = 0x21BC39, 0x21BCA0
RELEASE, ALLOC, SUBMIT, WAIT = 0x21BB90, 0x12FF10, 0x1AAC60, 0x2DBF74
SOURCE, DESTINATION = INPUTS + 0x300, INPUTS + 0x600
SAVED_EBX, SAVED_ESI, SAVED_EBP = 0x9a000f34, 0x33a24176, 0x922b37fd


def add_sites(layout, code, sites):
    registers = {name: index for index, name in enumerate(('eax', 'ecx', 'edx', 'ebx', 'esp', 'ebp', 'esi', 'edi'))}
    known_sites = {site['instruction'] for site in layout['sites']}
    for pc in sorted(sites - known_sites):
        ins = code.at(pc)
        operands = []
        for operand in ins.operands:
            if operand.type != X86_OP_MEM or ins.mnemonic == 'lea':
                continue
            reads = bool(operand.access & CS_AC_READ) or ins.mnemonic in ('cmp', 'test')
            writes = bool(operand.access & CS_AC_WRITE) and ins.mnemonic not in ('cmp', 'test')
            operands.append(dict(base=registers.get(ins.reg_name(operand.mem.base), -1),
                index=registers.get(ins.reg_name(operand.mem.index), -1), scale=operand.mem.scale,
                displacement=operand.mem.disp & 0xffffffff, bytes=operand.size, read=reads, write=writes))
        if ins.mnemonic in ('push', 'call', 'pop', 'ret'):
            pushes = ins.mnemonic in ('push', 'call')
            operands.append(dict(base=4, index=-1, scale=1, displacement=0xfffffffc if pushes else 0,
                bytes=4, read=not pushes, write=pushes))
        site = dict(instruction=pc, bytes=ins.bytes.hex(), operands=operands)
        if ins.mnemonic.startswith('rep '):
            site['repeat_count_register'] = registers['ecx']
        layout['sites'].append(site)


def reference(image, scratch):
    staging_reference(image, scratch)
    metadata = scratch / 'metadata.json'
    layout = json.loads(metadata.read_text())
    layout['required_owners'] = {str(RELEASE): 'retire prior staging', str(ALLOC): 'allocate staging',
        str(SUBMIT): 'submit file write', str(WAIT): 'wait for direct write'}
    code = _Code(image, '.text')
    assert code.at(CALLER).op_str == '0x21bc00'
    add_sites(layout, code, {CALLER} | complete_body(code, ENTRY).code.keys())
    metadata.write_text(json.dumps(layout))


def cases():
    # The latter rows declare retained ABI states at the real return sites.
    # Allocation and worker completion are compared by their owning tests.
    profiles = (
        ('initial_first', 0, 0, 13, 0, 0, 0, ALLOC),
        ('initial_second', 0, 1, 0, 0, 0, 0, ALLOC),
        ('initial_with_old_transfer', 0, 1, 8, DESTINATION, 1, 8, RELEASE),
        ('stage_direct_first', 1, 0, 13, 0, 0, 0, SUBMIT),
        ('stage_copy_four', 1, 1, 4, DESTINATION, 0, 0, SUBMIT),
        ('stage_copy_one', 1, 1, 1, DESTINATION, 0, 0, SUBMIT),
        ('stage_copy_zero', 1, 0, 0, DESTINATION, 0, 0, SUBMIT),
        ('stage_copy_both', 1, 0, 11, DESTINATION, 0, 0, SUBMIT),
        ('stage_copy_overlap', 1, 1, 11, SOURCE + 1, 0, 0, SUBMIT),
        ('staged_completion_owned_by_worker', 2, 1, 13, DESTINATION, 0, 0, 0),
        ('direct_complete_first', 2, 0, 13, 0, 1, 13, 0),
        ('direct_short_second', 2, 1, 13, 0, 0x80, 12, 0),
        ('direct_zero_complete', 2, 1, 0, 0, 0xff, 0, 0),
        ('direct_wait', 2, 1, 13, 0, 0, 0, WAIT),
    )
    rows = []
    for number, (name, phase, slot, length, staged, ready, transferred, target) in enumerate(profiles):
        stack = bytearray((lane * 29 + number * 31) & 255 for lane in range(384))
        args = ([STOP] if phase == 0 else [SAVED_ESI, SAVED_EBP, STOP] if phase == 1
            else [SAVED_EBX, SAVED_ESI, SAVED_EBP, STOP])
        struct.pack_into('<' + 'I' * len(args), stack, 352, *args)
        state = struct.pack('<5IhBBIII', SOURCE, length, staged if phase != 1 else 0,
            0x32acd200 | ready, transferred, slot ^ 1, 0xa3, 0xce, 0x234a589d, 0x49a83341, 0xc1867ab0)
        banks = {SP - 352: stack, STATE: state, SOURCE: bytes(range(32)), DESTINATION: bytes([0x5e] * 32)}
        gp = [0x486b0000 + slot if phase == 0 else staged, 0x41980368, 0x0ab327dd, 0x461d8e6b,
            SP, SAVED_EBP if phase == 0 else slot, 0x45230000 | slot, 0x43663bcf]
        entry = (CALLER, AFTER_ALLOC, AFTER_SUBMIT)[phase]
        rows.append(dict(id=number, name=name, phase=phase, original_target=target, entry=entry,
            gameplay_entry=ENTRY if phase == 0 else entry, return_pc=RETURN if phase == 0 else STOP,
            gp=gp, eflags=0x202, before_fp=[0x027f, 0, 0x1f80], live_x87=[],
            banks=[dict(address=address, before=raw.hex()) for address, raw in sorted(banks.items())]))
    return rows


def comparisons(observed, entries, caller=CALLER):
    rows = []
    for row in observed:
        entry = entries.get(row['id'])
        target = row['original_target']
        assert row['completed'] == (target == 0), row['name']
        assert row['completed'] or row['boundary']['instruction'] == target, row['name']
        if entry:
            assert entry['completed'] and caller in entry['executed_sites']
            before = dict(gp=entry['boundary_gp'], fp=entry['after_fp'], eflags=entry['returned_eflags'],
                xmm=entry['returned_xmm'], live_x87=row['live_x87'])
        else:
            before = dict(gp=row['gp'], fp=row['before_fp'], eflags=row['eflags'], live_x87=row['live_x87'],
                xmm=[[0x6b000000 + row['id'] * 37 + lane * 4 + word for word in range(4)] for lane in range(8)])
        starts = {bank['address']: bank['after'] for bank in entry['banks']} if entry else {}
        rows.append(dict(name=row['name'], phase=row['phase'], target=target, before=before,
            expected_gp=row['boundary_gp'], expected_fp=row['after_fp'], expected_eflags=row['returned_eflags'],
            expected_xmm=row['returned_xmm'], stores=row['writes'][len(entry['writes']) if entry else 0:],
            banks=[dict(address=bank['address'], before=starts.get(bank['address'], bank['before']),
                        after=bank['after']) for bank in row['banks']]))
    return rows


def comparator(checker, scratch):
    code = checker.read_text().replace('native_campaign_save_projectile_tu15.hpp',
        'native_campaign_checkpoint_file_publish_tu15.hpp')
    start = code.index('        const bool direct =')
    end = code.index('        check(abi.gp', start)
    code = code[:start] + '''        struct Child { std::uint32_t target; };
        SourcePhysicsWorldRuntimeServices services;
        services.required_owner = [&](auto &, const auto &call, auto &, const auto &) {
            const bool actual = (call.target == 0x21bb90u && call.instruction == 0x21bc11u) ||
                (call.target == 0x12ff10u && call.instruction == 0x21bc34u) ||
                (call.target == 0x1aac60u && call.instruction == 0x21bc9bu) ||
                (call.target == 0x2dbf74u && call.instruction == 0x21bcc0u);
            check(!call.tail && actual, "actual checkpoint publication service");
            throw Child{call.target};
        };
        std::uint32_t target = 0;
        try {
            const auto phase = static_cast<NativeCheckpointFilePublishPhaseTu15>(row.at("phase").get<unsigned>());
            native_campaign_checkpoint_file_publish_tu15(memory, abi, controls, services, observe, phase);
        } catch (const Child &child) {
            target = child.target;
        }
        check(target == row.at("target").get<std::uint32_t>(), "service reached");
''' + code[end:]
    code = code.replace('const auto flags = direct ? ~0u : ~0x10u;', 'const auto flags = target ? ~0x10u : ~0u;')
    code = code.replace('projectile provider/parent comparisons', 'checkpoint file publication comparisons')
    driver = scratch / 'checkpoint-file-publication-comparator.cpp'
    driver.write_text(code)
    return driver


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    assert digest(NEW_DEFAULT) == NEW_PIN
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    reference(Xbe(NEW_DEFAULT), scratch)
    rows = cases()
    entries = [dict(copy.deepcopy(row), return_pc=ENTRY) for row in rows if row['phase'] == 0]
    observed = physical(scratch, rows, 'original-checkpoint-file-publication')
    prefixes = {entry['id']: entry for entry in physical(scratch, entries, 'actual-checkpoint-file-entry')}
    native = comparisons(observed, prefixes)
    fixture = scratch / 'checkpoint-file-publication.json'
    fixture.write_text(json.dumps(native))
    checker = ROOT / 'tests/native_campaign_save_projectile_tu15_tests.cpp'
    source = ROOT / 'src/campaign/ai/native_campaign_checkpoint_file_publish_tu15.cpp'
    proof = (source, checker, OBSERVER, Path(__file__).resolve(),
        ROOT / 'include/halo2/native_campaign_checkpoint_file_publish_tu15.hpp',
        ROOT / 'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
        ROOT / 'tools/validate_native_campaign_checkpoint_staging_release_tu15.py')
    hashes = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    driver = comparator(checker, scratch)
    outputs = {}
    for compiler in ('g++', 'clang++'):
        binary = scratch / compiler
        run([compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, source, '-o', binary])
        outputs[compiler] = run([binary, fixture])
        print(outputs[compiler], flush=True)
    assert hashes == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN, comparisons=len(native), true_caller_frames=len(prefixes),
        write_service_handoffs=sum(row['target'] == SUBMIT for row in native), finish_returns=sum(row['completed'] for row in observed),
        ordered_stores=sum(len(row['stores']) for row in native), native_results=outputs, source_hashes=hashes,
        owned_scratch=str(scratch), retained_large_artifacts=[], production_binding=False, live_file_io=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
