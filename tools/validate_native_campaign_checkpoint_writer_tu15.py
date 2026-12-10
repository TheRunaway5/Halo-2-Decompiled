#!/usr/bin/env python3
"""Compare the 126930 checkpoint writer at its preparation and file boundaries."""

import argparse
import copy
import json
import os
from pathlib import Path

from validate_native_campaign_checkpoint_bookkeeping_tu15 import cases as slot_cases, reference as slot_reference
from validate_native_campaign_checkpoint_file_publish_tu15 import (
    NEW_DEFAULT, NEW_PIN, OBSERVER, ROOT, SP, Xbe, _Code, add_sites, comparisons, complete_body,
    digest, physical, run,
)

ENTRY, CALLER, PREPARED = 0x126930, 0x12E64A, 0x12694A
RESTORE_CALLER = 0x126C87
PREPARE, PUBLISH, TABLE = 0x1CC0E0, 0x21BC00, 0x47A8E0


def reference(image, scratch):
    slot_reference(image, scratch)
    metadata = scratch / 'metadata.json'
    layout = json.loads(metadata.read_text())
    layout['required_owners'] = {str(PREPARE): 'first prepare callback', str(PUBLISH): 'publish file slot'}
    code = _Code(image, '.text')
    assert all(code.at(site).op_str == '0x126930' for site in (CALLER, RESTORE_CALLER))
    assert code.at(0x126942).op_str == 'dword ptr [esi]'
    add_sites(layout, code, {CALLER, RESTORE_CALLER} | complete_body(code, ENTRY).code.keys())
    metadata.write_text(json.dumps(layout))

    linker, assembly = scratch / 'link.ld', scratch / 'original.s'
    previous = linker.read_text()
    assert f'0x{TABLE:x}:' not in previous
    table = image.read(TABLE, 20)
    assert table.hex() == 'e0c01c0080940600501e1700a0ed1e0030c11c00'
    linker.write_text(previous.rstrip()[:-1] + f' .writer_prepare 0x{TABLE:x}:{{*(.writer_prepare)}} }}\n')
    with assembly.open('a') as output:
        output.write('.section .writer_prepare,"a"\n.byte ' + ','.join(str(value) for value in table) + '\n')
    run(['as', '--32', assembly, '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', linker, scratch / 'original.o', '-o', scratch / 'reference'])
    return table.hex()


def cases():
    rows = slot_cases()
    for row in rows:
        row.update(phase=1, original_target=PUBLISH, return_pc=0x126991)
        row['gp'][6] = TABLE + 16
        row['banks'].append(dict(address=SP-80, before='b21d70c9' * 22 + '4fe61200b21d70c9'))
    for caller, name in ((CALLER, 'deferred'), (RESTORE_CALLER, 'restore')):
        for variant in range(4):
            rows.append(dict(id=len(rows), name=f'original_{name}_caller_{variant}', entry=caller,
                gameplay_entry=ENTRY, phase=0, original_target=PREPARE, return_pc=caller+5,
                gp=[0x193515b9 + n*0x32d + variant for n in range(4)] +
                    [SP, 0x73564246, 0x4f2f6ad4 + variant, 0x19016cbf - variant],
                eflags=0x202 | variant*0x10, before_fp=[0x027f, 0, 0x1f80], live_x87=[],
                banks=[dict(address=SP-80, before='93f64820' * 24)]))
    return rows


def comparator(checker, scratch):
    code = checker.read_text().replace('native_campaign_save_projectile_tu15.hpp',
        'native_campaign_checkpoint_writer_tu15.hpp')
    start = code.index('        const bool direct =')
    end = code.index('        check(abi.gp', start)
    code = code[:start] + '''        struct Child { std::uint32_t target; };
        SourcePhysicsWorldRuntimeServices services;
        services.required_owner = [&](auto &, const auto &call, auto &, const auto &) {
            check(!call.tail && ((call.target == 0x1cc0e0u && call.instruction == 0x126942u) ||
                (call.target == 0x21bc00u && call.instruction == 0x12698cu)), "actual checkpoint writer service");
            throw Child{call.target};
        };
        std::uint32_t target = 0;
        try {
            const auto phase = static_cast<NativeCheckpointWriterPhaseTu15>(row.at("phase").get<unsigned>());
            native_campaign_checkpoint_writer_tu15(memory, abi, controls, services, observe, phase);
        } catch (const Child &child) {
            target = child.target;
        }
        check(target == row.at("target").get<std::uint32_t>(), "checkpoint writer service reached");
''' + code[end:]
    code = code.replace('direct ? ~0u : ~0x10u', 'target == 0x21bc00u ? ~0x10u : ~0u')
    code = code.replace('projectile provider/parent comparisons', 'checkpoint writer comparisons')
    driver = scratch / 'checkpoint-writer-comparator.cpp'
    driver.write_text(code)
    return driver


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    assert digest(NEW_DEFAULT) == NEW_PIN
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    directory = ROOT / 'src/campaign/ai'
    source, arena_copy = (directory / f'native_campaign_checkpoint_{item}_tu15.cpp' for item in ('writer', 'copy'))
    checker = ROOT / 'tests/native_campaign_save_projectile_tu15_tests.cpp'
    proof = (source, arena_copy, checker, OBSERVER, Path(__file__).resolve(),
        ROOT / 'include/halo2/native_campaign_checkpoint_writer_tu15.hpp',
        ROOT / 'include/halo2/native_campaign_checkpoint_copy_tu15.hpp',
        directory / 'native_campaign_checkpoint_slot_tu15.hpp',
        directory / 'native_campaign_ai_behavior_score_frame_tu15.hpp',
        ROOT / 'tools/validate_native_campaign_checkpoint_bookkeeping_tu15.py',
        ROOT / 'tools/validate_native_campaign_checkpoint_file_publish_tu15.py')
    hashes = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    table = reference(Xbe(NEW_DEFAULT), scratch)
    rows = cases()
    entries = [dict(copy.deepcopy(row), return_pc=ENTRY) for row in rows if not row['phase']]
    observed = physical(scratch, rows, 'original-checkpoint-writer')
    prefixes = {row['id']: row for row in physical(scratch, entries, 'original-checkpoint-writer-caller')}
    native = comparisons([row for row in observed if row['entry'] != RESTORE_CALLER], prefixes, CALLER)
    native += comparisons([row for row in observed if row['entry'] == RESTORE_CALLER], prefixes, RESTORE_CALLER)
    for row in native:
        if row['target'] == PREPARE:
            row['banks'].append(dict(address=TABLE, before=table, after=table))
    fixture = scratch / 'checkpoint-writer.json'
    fixture.write_text(json.dumps(native))
    driver = comparator(checker, scratch)
    outputs = {}
    for compiler in ('g++', 'clang++'):
        binary = scratch / compiler
        run([compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
             '-I', ROOT / 'include', '-I', ROOT / 'src', driver, source, arena_copy, '-o', binary])
        outputs[compiler] = run([binary, fixture])
        print(outputs[compiler], flush=True)
    assert hashes == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN, comparisons=len(native),
        true_caller_frames=len(prefixes), publish_frames=sum(row['target'] == PUBLISH for row in native),
        ordered_stores=sum(len(row['stores']) for row in native), native_results=outputs, source_hashes=hashes,
        owned_scratch=str(scratch), full_writer=False, production_binding=False, retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
