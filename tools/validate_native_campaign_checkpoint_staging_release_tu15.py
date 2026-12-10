#!/usr/bin/env python3
"""Compare both original checkpoint staging release callbacks on physical i386."""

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
    NEW_DEFAULT, NEW_PIN, OBSERVER, ROOT, SP, STOP, Xbe, _Code,
    build_reference, digest, metadata, physical, run,
)

RELEASE, COMPLETE, CALLER, RETURN = 0x21BB90, 0x21BB50, 0x21BC11, 0x21BC16
WAIT, FREE = 0x2DBF74, 0x130030
STATE, BUFFER = 0x50EBB4, 0x1800400


def reference(image, scratch):
    layout = metadata(image)
    layout['required_owners'] = {str(WAIT): 'platform wait', str(FREE): 'cache staging free'}
    code = _Code(image, '.text')
    registers = {name: index for index, name in enumerate(('eax', 'ecx', 'edx', 'ebx', 'esp', 'ebp', 'esi', 'edi'))}
    assert code.at(CALLER).op_str == '0x21bb90'
    assert code.at(0x21BC1E).op_str == '0x21bb50'
    assert code.at(0x21BC16).op_str == '0x21bb90'
    sites = complete_body(code, RELEASE).code | complete_body(code, COMPLETE).code
    for pc in [CALLER, *sorted(sites)]:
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
        layout['sites'].append(dict(instruction=pc, bytes=ins.bytes.hex(), operands=operands))
    build_reference(image, layout, scratch)
    linker, assembly = scratch / 'link.ld', scratch / 'original.s'
    section = '.checkpoint_staging'
    address = STATE & ~4095
    previous = linker.read_text()
    assert f'0x{address:x}:' not in previous
    linker.write_text(previous.rstrip()[:-1] + f' {section} 0x{address:x}:{{*({section})}} }}\n')
    with assembly.open('a') as output:
        output.write(f'.section {section},"aw"\n.space 4096\n')
    run(['as', '--32', assembly, '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', linker, scratch / 'original.o', '-o', scratch / 'reference'])


def inputs():
    profiles = (
        ('already_retired', RELEASE, 0, 0, 0, True, 0),
        ('staging_wait', RELEASE, BUFFER, 0, 0, True, WAIT),
        ('retire_first_slot_match', RELEASE, BUFFER, 1, 0, True, FREE),
        ('retire_second_slot_short', RELEASE, BUFFER, 0x80, 1, False, FREE),
        ('retire_signed_slot', RELEASE, BUFFER, 1, -1, True, FREE),
        ('completion_ignores_in_flight', COMPLETE, BUFFER, 0, 0, False, 0),
        ('completion_first_slot_short', COMPLETE, BUFFER, 1, 0, False, FREE),
        ('completion_second_slot_match', COMPLETE, BUFFER, 0xff, 1, True, FREE),
    )
    cases = []
    for index, (name, owner, buffer, ready, slot, matched, boundary) in enumerate(profiles):
        caller = owner == RELEASE and buffer != 0
        stack = bytearray((i * 37 + index * 11) & 255 for i in range(152))
        struct.pack_into('<3I', stack, 128, *([buffer, 0, STOP] if caller else [STOP, buffer, 0]))
        state = struct.pack('<5IhBB', 0x1ffd108, 0x48639, buffer, ready | 0xf8e37a00,
            0x48639 if matched else 0x48638, slot, 0xa3, 0xe1)
        banks = {SP - 128: stack, STATE: state}
        cases.append(dict(id=index, name=name, entry=CALLER if caller else owner, caller=caller, gameplay_entry=owner,
            return_pc=RETURN if caller else STOP, owner=owner, boundary_target=boundary,
            gp=[0xc1e28f00 + index * 9 + i * 23 for i in range(4)] + [SP, 0x77b33a6a, 0x813a9130, 0x8119c100],
            eflags=0x202, before_fp=[0x027f, 0, 0x1f80], live_x87=[],
            banks=[dict(address=address, before=value.hex()) for address, value in banks.items()]))
    return cases


def comparisons(results, prefixes):
    native = []
    for row in results:
        prefix = prefixes.get(row['id'])
        expected = row['boundary_target']
        assert row['completed'] == (expected == 0), row['name']
        assert row['completed'] or row['boundary']['instruction'] == expected, row['name']
        if prefix:
            assert prefix['completed'] and CALLER in prefix['executed_sites']
            before = dict(gp=prefix['boundary_gp'], fp=prefix['after_fp'], eflags=prefix['returned_eflags'],
                xmm=prefix['returned_xmm'], live_x87=row['live_x87'])
        else:
            before = dict(gp=row['gp'], fp=row['before_fp'], eflags=row['eflags'], live_x87=row['live_x87'],
                xmm=[[0x6b000000 + row['id'] * 37 + lane * 4 + word for word in range(4)] for lane in range(8)])
        previous = {bank['address']: bank['after'] for bank in prefix['banks']} if prefix else {}
        native.append(dict(name=row['name'], completion=row['owner'] == COMPLETE, target=expected, before=before,
            expected_gp=row['boundary_gp'], expected_fp=row['after_fp'], expected_eflags=row['returned_eflags'],
            expected_xmm=row['returned_xmm'], stores=row['writes'][len(prefix['writes']) if prefix else 0:],
            banks=[dict(address=bank['address'], before=previous.get(bank['address'], bank['before']),
                after=bank['after']) for bank in row['banks']]))
    return native


def comparator(checker, scratch):
    code = checker.read_text().replace('native_campaign_save_projectile_tu15.hpp',
        'native_campaign_checkpoint_staging_release_tu15.hpp')
    start = code.index('        const bool direct =')
    end = code.index('        check(abi.gp', start)
    code = code[:start] + '''        struct Child { std::uint32_t target; };
        SourcePhysicsWorldRuntimeServices services;
        const bool completion = row.at("completion");
        services.instruction = [](std::uint32_t site) {
            if (site == 0x130030u)
                throw Child{site};
        };
        services.required_owner = [&](auto &, const auto &call, auto &, const auto &) {
            const bool wait = call.target == 0x2dbf74u && !completion && call.instruction == 0x21bba9u;
            check(!call.tail && wait, "actual checkpoint staging wait service");
            throw Child{call.target};
        };
        std::uint32_t target = 0;
        try {
            if (completion) native_campaign_checkpoint_staging_complete_tu15(memory, abi, controls, services, observe);
            else native_campaign_checkpoint_staging_release_tu15(memory, abi, controls, services, observe);
        } catch (const Child &child) {
            target = child.target;
        }
        check(target == row.at("target").get<std::uint32_t>(), "service reached");
''' + code[end:]
    code = code.replace('const auto flags = direct ? ~0u : ~0x10u;',
        'const auto flags = target == 0x130030u ? ~0u : ~0x10u;')
    code = code.replace('projectile provider/parent comparisons', 'checkpoint staging release comparisons')
    driver = scratch / 'checkpoint-staging-release-comparator.cpp'
    driver.write_text(code)
    return driver


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    assert digest(NEW_DEFAULT) == NEW_PIN
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    reference(Xbe(NEW_DEFAULT), scratch)
    rows = inputs()
    entries = [dict(copy.deepcopy(row), return_pc=RELEASE) for row in rows if row['caller']]
    observed = physical(scratch, rows, 'original-staging-release')
    prefixes = {row['id']: row for row in physical(scratch, entries, 'parent-staging-release-call')}
    native = comparisons(observed, prefixes)
    fixture = scratch / 'staging-release-comparisons.json'
    fixture.write_text(json.dumps(native))
    checker = ROOT / 'tests/native_campaign_save_projectile_tu15_tests.cpp'
    source = ROOT / 'src/campaign/ai/native_campaign_checkpoint_staging_release_tu15.cpp'
    proof = (source, checker, OBSERVER, Path(__file__).resolve(),
        ROOT / 'include/halo2/native_campaign_checkpoint_staging_release_tu15.hpp',
        ROOT / 'src/campaign/ai/native_campaign_checkpoint_resource_retire_tu15.hpp',
        ROOT / 'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
        ROOT / 'tools/validate_native_campaign_ai_save_timer_tu15.py')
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
    report = dict(passed=True, original_image_sha256=NEW_PIN, comparisons=len(native),
        true_release_caller_frames=len(prefixes), whole_returns=sum(row['completed'] for row in observed),
        free_handoffs=sum(row['target'] == FREE for row in native), wait_handoffs=sum(row['target'] == WAIT for row in native),
        ordered_stores=sum(len(row['stores']) for row in native), native_results=outputs, source_hashes=hashes,
        owned_scratch=str(scratch), retained_large_artifacts=[], production_binding=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
