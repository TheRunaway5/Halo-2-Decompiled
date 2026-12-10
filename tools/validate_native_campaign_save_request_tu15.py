#!/usr/bin/env python3
"""Compare native save request and cancellation state with the original HS owners."""

import argparse
import json
import os
import struct
from pathlib import Path

from capstone import CS_AC_READ, CS_AC_WRITE
from capstone.x86_const import X86_OP_MEM

from validate_native_campaign_ai_save_timer_tu15 import (
    CLOCK, CLOCK_BINDING, NEW_DEFAULT, NEW_PIN, OBSERVER, ROOT, SP, STOP, Xbe, _Code,
    build_reference, digest, metadata, physical, run,
)

REQUEST = 0x47C904
# The HS result sink is outside these state changes. The original reaches its
# real CALL site after publishing (or preserving) the request.
OWNERS = {
    0: (589, 0x2B39D0, 0x2B39E0),
    1: (588, 0x2B3990, 0x2B39C6),
    2: (590, 0x2B39F0, 0x2B3A26),
    3: (591, 0x2B3A30, 0x2B3A66),
    4: (880, 0x2B60B0, 0x2B60E6),
}


def reference(image, scratch):
    layout = metadata(image)
    layout['required_owners'] = {}
    code = _Code(image, '.text')
    registers = {name: index for index, name in enumerate(('eax', 'ecx', 'edx', 'ebx', 'esp', 'ebp', 'esi', 'edi'))}
    for opcode, entry, end in OWNERS.values():
        definition, = struct.unpack('<I', image.read(0x480C00 + 4 * opcode, 4))
        assert struct.unpack('<II', image.read(definition, 8)) == (4, entry)
        pc = entry
        while pc < end:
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
        assert pc == end and code.at(end).op_str == '0x211da0'
    build_reference(image, layout, scratch)


def cases():
    rows = []
    for priority, (_, entry, stop) in OWNERS.items():
        for existing in (-0x80000000, -1, 0, 1, 2, 3, 4, 0x7fffffff):
            for alias in (False, True) if priority > existing and priority else (False,):
                number = len(rows)
                accepted = priority != 0 and priority > existing
                clock = (REQUEST if alias else CLOCK) if accepted else 0
                tick = 0x89000000 + number * 79
                banks = {
                    REQUEST: struct.pack('<iIII', existing, 0xF15A9983, 0x1FE3B714, 0xB168F5D3),
                    CLOCK_BINDING: struct.pack('<I', clock),
                    SP: struct.pack('<IIII', STOP, 0x97200002, 0x814A0003, 1),
                }
                if accepted and not alias:
                    banks[CLOCK] = struct.pack('<III', 1, 0x3D088889, tick)
                rows.append(dict(id=number, name=f'{priority}_{existing}_{int(alias)}', priority=priority,
                    accepted=accepted, entry=entry, gameplay_entry=entry, return_pc=stop,
                    gp=[0x15200000 + idx * 17 + number for idx in range(4)] + [SP, 0, 0, 0],
                    eflags=0x202, before_fp=[0x027f, 0, 0x1f80], live_x87=[],
                    banks=[dict(address=address, before=value.hex()) for address, value in sorted(banks.items())]))
    return rows


def comparator(scratch, checker):
    code = checker.read_text().replace('native_campaign_save_projectile_tu15.hpp', 'native_campaign_save_request_tu15.hpp')
    start = code.index('        const auto &before = row.at("before");')
    end = code.index('        for (const auto &bank : row.at("banks"))\n            check', start)
    code = code[:start] + '''        std::vector<SourcePhysicsContactRecordStore> stores;
        const auto observe = [&](const auto &store) { stores.push_back(store); };
        const auto priority = row.at("priority").get<unsigned>();
        if (priority == 0) native_campaign_cancel_save_request_tu15(memory, observe);
        else {
            const auto mode = static_cast<NativeCampaignSaveRequestTu15>(priority - 1);
            check(native_campaign_save_request_tu15(memory, mode, observe) == row.at("accepted").get<bool>(), "admission");
        }
''' + code[end:]
    code = code.replace('projectile provider/parent comparisons', 'campaign save request comparisons')
    source = scratch / 'save-request-comparator.cpp'
    source.write_text(code)
    return source


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    source = ROOT / 'src/campaign/ai/native_campaign_save_request_tu15.cpp'
    checker = ROOT / 'tests/native_campaign_save_projectile_tu15_tests.cpp'
    proof = (source, checker, OBSERVER, Path(__file__).resolve(),
        ROOT / 'include/halo2/native_campaign_save_request_tu15.hpp',
        ROOT / 'include/halo2/detail/physics_scalar_memory.hpp',
        ROOT / 'tools/validate_native_campaign_ai_save_timer_tu15.py')
    hashes = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    assert digest(NEW_DEFAULT) == NEW_PIN
    reference(Xbe(NEW_DEFAULT), scratch)
    rows = physical(scratch, cases(), 'original-campaign-save-requests')
    for row in rows:
        assert row['completed'], (row['name'], row['boundary'])
        assert len(row['writes']) == (1 if row['priority'] == 0 else 4 if row['accepted'] else 0), row['name']
    comparisons = scratch / 'save-request-comparisons.json'
    comparisons.write_text(json.dumps([dict(name=row['name'], priority=row['priority'], accepted=row['accepted'],
        banks=row['banks'], stores=row['writes']) for row in rows]))
    driver = comparator(scratch, checker)
    results = {}
    for compiler in ('g++', 'clang++'):
        binary = scratch / compiler
        run([compiler, '-std=c++20', '-O2', '-I', ROOT / 'include', driver, source, '-o', binary])
        results[compiler] = run([binary, comparisons])
        print(results[compiler], flush=True)
    assert hashes == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN, original_completions=len(rows),
        accepted=sum(row['accepted'] for row in rows), cancelled=sum(row['priority'] == 0 for row in rows),
        ordered_stores=sum(len(row['writes']) for row in rows), native_results=results, source_hashes=hashes,
        production_binding=False, owned_scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
