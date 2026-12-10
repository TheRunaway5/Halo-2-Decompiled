#!/usr/bin/env python3
"""Compare native 12E630 with original main-loop dispatch and writer handoff."""

import argparse
import copy
import json
import os
import struct
from pathlib import Path

from capstone import CS_AC_READ, CS_AC_WRITE
from capstone.x86_const import X86_OP_MEM

from generate_physics_live_support_tu15 import complete_body
from validate_native_campaign_ai_save_timer_tu15 import NEW_DEFAULT, NEW_PIN, OBSERVER, ROOT, Xbe, _Code, digest, physical, run
from validate_native_campaign_save_pending_tu15 import reference as pending_reference
from validate_native_campaign_save_timestamp_tu15 import GAME_OPTIONS, LOCALS, PENDING, SOUND, cases as timestamp_cases

CHECK, CALLER, RETURN, WRITER = 0x12E630, 0x12DFD8, 0x12DFDD, 0x126930


def reference(image, scratch):
    pending_reference(image, scratch)
    metadata = scratch / 'metadata.json'
    layout = json.loads(metadata.read_text())
    layout['required_owners'] = {str(WRITER): 'actual checkpoint writer'}
    code = _Code(image, '.text')
    registers = {name: index for index, name in enumerate(('eax', 'ecx', 'edx', 'ebx', 'esp', 'ebp', 'esi', 'edi'))}
    assert code.at(CALLER).op_str == '0x12e630'
    sites = sorted(complete_body(code, CHECK).code)
    for address in [CALLER, *sites]:
        ins = code.at(address)
        operands = []
        for operand in ins.operands:
            if operand.type == X86_OP_MEM and ins.mnemonic != 'lea':
                reads = bool(operand.access & CS_AC_READ) or ins.mnemonic in ('cmp', 'test')
                writes = bool(operand.access & CS_AC_WRITE) and ins.mnemonic not in ('cmp', 'test')
                operands.append(dict(base=registers.get(ins.reg_name(operand.mem.base), -1),
                    index=registers.get(ins.reg_name(operand.mem.index), -1), scale=operand.mem.scale,
                    displacement=operand.mem.disp & 0xffffffff, bytes=operand.size, read=reads, write=writes))
        if ins.mnemonic in ('push', 'call', 'pop', 'ret'):
            pushes = ins.mnemonic in ('push', 'call')
            operands.append(dict(base=4, index=-1, scale=1, displacement=0xfffffffc if pushes else 0,
                bytes=4, read=not pushes, write=pushes))
        layout['sites'].append(dict(instruction=address, bytes=ins.bytes.hex(), operands=operands))
    metadata.write_text(json.dumps(layout))
    return set(sites)


def inputs():
    seed = timestamp_cases()[0]
    profiles = (
        ('non_campaign_retires', 2, 0, 1, False, ()),
        ('nonzero_pending_retires', 2, 0, 0x80, False, ()),
        ('campaign_no_locals', 1, 0, 1, False, ()),
        ('campaign_first_local', 1, 0, 1, False, (0,)),
        ('campaign_hud_owner_absent', 1, 0, 1, True, (1, 3)),
        ('campaign_last_local', 1, 0, 1, False, (3,)),
        ('campaign_all_locals', 1, 0, 1, False, (0, 1, 2, 3)),
        ('checkpoint_writer_selected', 1, 1, 1, False, (0,)),
        ('checkpoint_writer_nonzero_ready', 2, 0x80, 1, False, ()),
    )
    cases = []
    for index, (name, game_kind, ready, pending, no_hud, local_slots) in enumerate(profiles):
        row = copy.deepcopy(seed)
        blobs = {bank['address']: bytearray.fromhex(bank['before']) for bank in row['banks']}
        struct.pack_into('<I', blobs[GAME_OPTIONS], 8, game_kind)
        blobs[GAME_OPTIONS][0x1120] = ready
        blobs[PENDING][0] = pending
        if no_hud:
            blobs[SOUND] = bytearray(4)
        for slot in range(4):
            struct.pack_into('<I', blobs[LOCALS], 12 + slot * 4, 0x83640000 + slot if slot in local_slots else 0xffffffff)
        row['gp'][3] = 0
        row.update(id=index, name=name, entry=CALLER, return_pc=RETURN, gameplay_entry=CHECK,
            writer=bool(ready), banks=[dict(address=address, before=contents.hex()) for address, contents in sorted(blobs.items())])
        cases.append(row)
    return cases


def prepare_rows(completed, entered):
    rows = []
    for row, prior in zip(completed, entered):
        assert prior['completed'] and CALLER in prior['executed_sites']
        assert row['completed'] != row['writer']
        if row['writer']:
            assert row['boundary']['instruction'] == WRITER and 0x12E6C5 not in row['executed_sites']
        else:
            assert 0x12E6C5 in row['executed_sites']
        banks = {bank['address']: bank['after'] for bank in prior['banks']}
        rows.append(dict(name=row['name'], writer=row['writer'],
            before=dict(gp=prior['boundary_gp'], xmm=prior['returned_xmm'], fp=prior['after_fp'],
                eflags=prior['returned_eflags'], live_x87=row['live_x87']),
            expected_gp=row['boundary_gp'], expected_fp=row['after_fp'], expected_xmm=row['returned_xmm'],
            expected_eflags=row['returned_eflags'], stores=row['writes'][len(prior['writes']):],
            banks=[dict(address=bank['address'], before=banks[bank['address']], after=bank['after']) for bank in row['banks']]))
    return rows


def comparator(checker, scratch):
    code = checker.read_text().replace('native_campaign_save_projectile_tu15.hpp', 'native_campaign_save_pending_tu15.hpp')
    start = code.index('        const bool direct =')
    end = code.index('        check(abi.gp', start)
    code = code[:start] + '''        struct ActualWriter {};
        SourcePhysicsWorldRuntimeServices services;
        services.required_owner = [&](auto &, const auto &call, auto &, const auto &) {
            check(call.instruction == 0x12e64au && call.target == 0x126930u && !call.tail,
                "actual checkpoint writer boundary");
            throw ActualWriter{};
        };
        bool writer = false;
        try {
            native_campaign_save_consume_pending_tu15(memory, abi, controls, services, observe);
        } catch (const ActualWriter &) {
            writer = true;
        }
        check(writer == row.at("writer").get<bool>(), "writer reached");
''' + code[end:]
    code = code.replace('const auto flags = direct ? ~0u : ~0x10u;', 'const auto flags = writer ? ~0x10u : ~0u;')
    code = code.replace('projectile provider/parent comparisons', 'deferred campaign save comparisons')
    driver = scratch / 'consume-save-comparator.cpp'
    driver.write_text(code)
    return driver


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    assert digest(NEW_DEFAULT) == NEW_PIN
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    image = Xbe(NEW_DEFAULT)
    sites = reference(image, scratch)
    cases = inputs()
    enters = [dict(copy.deepcopy(case), return_pc=CHECK) for case in cases]
    original = physical(scratch, cases, 'actual-main-loop-deferred-save')
    prefixes = physical(scratch, enters, 'actual-deferred-save-entry')
    comparisons = prepare_rows(original, prefixes)
    fixture = scratch / 'deferred-save-comparisons.json'
    fixture.write_text(json.dumps(comparisons))
    checker = ROOT / 'tests/native_campaign_save_projectile_tu15_tests.cpp'
    source = ROOT / 'src/campaign/ai/native_campaign_save_pending_tu15.cpp'
    proof = (source, checker, OBSERVER, Path(__file__).resolve(),
        ROOT / 'include/halo2/native_campaign_save_pending_tu15.hpp',
        ROOT / 'tools/validate_native_campaign_save_pending_tu15.py',
        ROOT / 'tools/validate_native_campaign_save_timestamp_tu15.py')
    hashes = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    driver = comparator(checker, scratch)
    results = {}
    for compiler in ('g++', 'clang++'):
        binary = scratch / compiler
        run([compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, source, '-o', binary])
        results[compiler] = run([binary, fixture])
        print(results[compiler], flush=True)
    assert hashes == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    executed = set().union(*(row['executed_sites'] for row in original))
    report = dict(passed=True, original_image_sha256=NEW_PIN, native_cases=len(comparisons),
        original_returns=sum(row['completed'] for row in original), writer_handoffs=sum(row['writer'] for row in original),
        consumer_sites=[len(executed & sites), len(sites)], ordered_stores=sum(len(row['stores']) for row in comparisons),
        native_results=results, source_hashes=hashes, owned_scratch=str(scratch), retained_large_artifacts=[],
        production_binding=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
