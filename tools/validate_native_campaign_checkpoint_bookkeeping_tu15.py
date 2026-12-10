#!/usr/bin/env python3
"""Compare checkpoint slot rotation and prior-state publication at 12694A."""

import argparse
import json
import os
import struct
from pathlib import Path

from capstone import CS_AC_READ, CS_AC_WRITE
from capstone.x86_const import X86_OP_MEM

from validate_native_campaign_ai_save_timer_tu15 import (
    CLOCK, CLOCK_BINDING, NEW_DEFAULT, NEW_PIN, OBSERVER, ROOT, SP, Xbe, _Code,
    build_reference, digest, metadata, physical, run,
)

ENTRY, HANDOFF = 0x12694A, 0x12698C
SAVE_FLAGS, STAMP = 0x4F0430, 0x4F2948


def reference(image, scratch):
    layout = metadata(image)
    layout['required_owners'] = {}
    code = _Code(image, '.text')
    registers = {name: index for index, name in enumerate(('eax', 'ecx', 'edx', 'ebx', 'esp', 'ebp', 'esi', 'edi'))}
    pc = ENTRY
    while pc < HANDOFF:
        ins = code.at(pc)
        operands = []
        for operand in ins.operands:
            if operand.type == X86_OP_MEM:
                operands.append(dict(base=registers.get(ins.reg_name(operand.mem.base), -1),
                    index=registers.get(ins.reg_name(operand.mem.index), -1), scale=operand.mem.scale,
                    displacement=operand.mem.disp & 0xffffffff, bytes=operand.size,
                    read=bool(operand.access & CS_AC_READ), write=bool(operand.access & CS_AC_WRITE)))
        layout['sites'].append(dict(instruction=pc, bytes=ins.bytes.hex(), operands=operands))
        pc += ins.size
    assert pc == HANDOFF and code.at(pc).op_str == '0x21bc00'
    build_reference(image, layout, scratch)
    linker, assembly = scratch / 'link.ld', scratch / 'original.s'
    for name, address in (('.checkpoint_flags', SAVE_FLAGS & ~4095), ('.checkpoint_stamp', STAMP & ~4095)):
        text = linker.read_text()
        assert f'0x{address:x}:' not in text
        linker.write_text(text.rstrip()[:-1] + f' {name} 0x{address:x}:{{*({name})}} }}\n')
        with assembly.open('a') as output:
            output.write(f'.section {name},"aw"\n.space 4096\n')
    run(['as', '--32', assembly, '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', linker, scratch / 'original.o', '-o', scratch / 'reference'])


def cases():
    rows = []
    for slot in (-32768, -3, -2, -1, 0, 1, 2, 32767):
        for alias in (False, True):
            serial = len(rows)
            clock = STAMP - 4 if alias else CLOCK
            banks = {
                SAVE_FLAGS: struct.pack('<HBBhH', 0x5174, (serial * 73) & 0xff, 0x77, slot, 0xc912),
                STAMP: struct.pack('<II', 0x12db53bc, 0x9837cc44),
                CLOCK_BINDING: struct.pack('<I', clock),
            }
            if not alias:
                banks[CLOCK] = struct.pack('<III', 1, 0x3D088889, 0xf91d8b00 + serial)
            rows.append(dict(id=serial, name=f'slot_{slot}_{int(alias)}', entry=ENTRY, gameplay_entry=ENTRY,
                return_pc=HANDOFF, gp=[0x17db2000 + serial + 33 * lane for lane in range(4)] + [SP, 0, 0, 0],
                eflags=0x202, before_fp=[0x027f, 0, 0x1f80], live_x87=[],
                banks=[dict(address=address, before=contents.hex()) for address, contents in sorted(banks.items())]))
    return rows


def comparator(checker, scratch):
    code = checker.read_text().replace('native_campaign_save_projectile_tu15.hpp',
        'native_campaign_checkpoint_bookkeeping_tu15.hpp')
    first = code.index('        const auto &before = row.at("before");')
    last = code.index('        for (const auto &bank : row.at("banks"))\n            check', first)
    code = code[:first] + '''        std::vector<SourcePhysicsContactRecordStore> stores;
        const auto observed = native_campaign_checkpoint_bookkeeping_tu15(memory,
            [&](const auto &store) { stores.push_back(store); });
        check(observed == row.at("operand").get<std::uint32_t>(), "checkpoint slot operand");
''' + code[last:]
    code = code.replace('projectile provider/parent comparisons', 'checkpoint bookkeeping comparisons')
    result = scratch / 'checkpoint-bookkeeping-comparator.cpp'
    result.write_text(code)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    assert digest(NEW_DEFAULT) == NEW_PIN
    reference(Xbe(NEW_DEFAULT), scratch)
    observed = physical(scratch, cases(), 'original-checkpoint-bookkeeping')
    for row in observed:
        assert row['completed'] and [event['instruction'] for event in row['writes']] == [
            0x126955, 0x12696e, 0x126974, 0x126981], row['name']
    fixture = scratch / 'checkpoint-bookkeeping.json'
    fixture.write_text(json.dumps([dict(name=row['name'], operand=row['boundary_gp'][0],
        stores=row['writes'], banks=row['banks']) for row in observed]))
    checker = ROOT / 'tests/native_campaign_save_projectile_tu15_tests.cpp'
    source = ROOT / 'src/campaign/ai/native_campaign_checkpoint_bookkeeping_tu15.cpp'
    proof = (source, checker, OBSERVER, Path(__file__).resolve(),
        ROOT / 'include/halo2/native_campaign_checkpoint_bookkeeping_tu15.hpp',
        ROOT / 'src/campaign/ai/native_campaign_checkpoint_slot_tu15.hpp',
        ROOT / 'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
        ROOT / 'tools/validate_native_campaign_ai_save_timer_tu15.py')
    hashes = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    driver = comparator(checker, scratch)
    results = {}
    for compiler in ('g++', 'clang++'):
        binary = scratch / compiler
        run([compiler, '-std=c++20', '-O2', '-I', ROOT / 'include', '-I', ROOT / 'src',
            driver, source, '-o', binary])
        results[compiler] = run([binary, fixture])
        print(results[compiler], flush=True)
    assert hashes == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN, original_handoffs=len(observed),
        ordered_stores=sum(len(row['writes']) for row in observed), native_results=results, source_hashes=hashes,
        owned_scratch=str(scratch), retained_large_artifacts=[], whole_writer=False, production_binding=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
