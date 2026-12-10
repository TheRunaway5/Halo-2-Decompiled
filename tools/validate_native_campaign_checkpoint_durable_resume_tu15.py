#!/usr/bin/env python3
"""Compare native durable resume through the original header read and profile refusal."""

import argparse
import copy
import json
import os
import struct
from pathlib import Path

from validate_native_campaign_checkpoint_file_publish_tu15 import (
    NEW_DEFAULT, NEW_PIN, OBSERVER, ROOT, SP, Xbe, _Code, add_sites, comparisons,
    complete_body, digest, physical, run,
)
from validate_native_campaign_checkpoint_read_header_tu15 import reference as header_reference

CALLER, ENTRY, RETURN = 0x191EDD, 0x126BC0, 0x191EE2
HEADER, SIGNED_READ, PATH = 0x1272A0, 0x21DEC0, 0x21CAC0


def reference(image, scratch):
    layout = header_reference(image, scratch)
    code = _Code(image, '.text')
    calls = ((CALLER, ENTRY), (0x126bc5, 0x32a660), (0x126bdc, HEADER), (0x126bed, 0x127030),
        (0x126bfb, 0x5a080), (0x126c37, 0x13af80), (0x126c49, 0x11e8e0), (0x126c5d, 0x1270a0),
        (0x126c6b, 0x19ded0), (0x126c7d, 0x127310), (0x126c82, 0x19def0), (0x126c87, 0x126930))
    for site, target in calls:
        assert code.at(site).mnemonic == 'call' and int(code.at(site).op_str, 16) == target
    add_sites(layout, code, {CALLER} | complete_body(code, ENTRY).code.keys() |
        complete_body(code, 0x32a660).code.keys())
    layout['required_owners'] = {str(HEADER): 'original metadata reader'}
    (scratch / 'metadata.json').write_text(json.dumps(layout))
    return layout


def fixture(index, target):
    esp = SP - (index % 4) * 16
    base = SP - 0x2000
    stack = bytes((n * 19 + index * 23) & 255 for n in range(0x2200))
    selector = 0x205420 + index * 0x40
    return dict(id=index, name=f'durable_resume_{index}', phase=0, original_target=target, entry=CALLER,
        gameplay_entry=ENTRY, return_pc=RETURN,
        gp=[0x74100332, 0x458dd92a, 0x8204e86d, 0x7430def2, esp, 0x890fea31, selector, 0xf0241028],
        eflags=0x202 | (0x8d5 if index & 1 else 0), before_fp=[0x027f | ((index & 3) << 10), 0, 0x1f80],
        live_x87=[struct.pack('<QH', 0x9000000000000000 + (n << 57), 0x3fff + n).hex()
            for n in range(index % 4)], banks=[dict(address=base, before=stack.hex())])


def comparator(checker, scratch):
    code = checker.read_text().replace('native_campaign_save_projectile_tu15.hpp',
        'native_campaign_checkpoint_durable_resume_tu15.hpp')
    code = '#include "halo2/native_campaign_checkpoint_signed_read_tu15.hpp"\n' + code
    code = '#include "halo2/native_campaign_checkpoint_read_header_tu15.hpp"\n' + code
    start = code.index('        const bool direct =')
    end = code.index('        check(abi.gp', start)
    code = code[:start] + '''        struct Boundary { std::uint32_t target; };
        SourcePhysicsWorldRuntimeServices services;
        services.required_owner = [&](auto &bank, const auto &call, auto &state, const auto &observer) {
            check(!call.tail, "non-tail durable checkpoint owner");
            if (call.instruction == 0x126bdcu && call.target == 0x1272a0u) {
                if (row.at("target") == call.target) throw Boundary{call.target};
                native_campaign_checkpoint_read_header_tu15(bank, state, controls, services, observer);
                return;
            }
            check(call.instruction == 0x1272bcu && call.target == 0x21dec0u, "actual signed request");
            native_campaign_checkpoint_signed_read_tu15(bank, state, controls, services, observer);
        };
        std::uint32_t target = 0;
        try {
            native_campaign_checkpoint_durable_resume_tu15(memory, abi, controls, services, observe);
        } catch (const Boundary &boundary) {
            target = boundary.target;
        }
        check(target == row.at("target"), "durable resume owner");
''' + code[end:]
    code = code.replace('const auto flags = direct ? ~0u : ~0x10u;', 'const auto flags = target ? ~0x10u : ~0u;')
    code = code.replace('projectile provider/parent comparisons', 'durable resume comparisons')
    driver = scratch / 'durable-resume-comparator.cpp'
    driver.write_text(code)
    return driver


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    assert digest(NEW_DEFAULT) == NEW_PIN
    root = ROOT / 'src/campaign/ai'
    native_sources = [root / ('native_campaign_checkpoint_' + suffix + '_tu15.cpp')
        for suffix in ('durable_resume', 'read_header', 'signed_read')]
    checker = ROOT / 'tests/native_campaign_save_projectile_tu15_tests.cpp'
    inputs = (*native_sources, checker, OBSERVER, Path(__file__).resolve(),
        root / 'native_campaign_ai_behavior_score_frame_tu15.hpp',
        ROOT / 'include/halo2/native_campaign_checkpoint_durable_resume_tu15.hpp',
        ROOT / 'src/physics/runtime/native_tu15_stack_probe_abi.hpp',
        ROOT / 'tools/validate_native_campaign_checkpoint_read_header_tu15.py',
        ROOT / 'tools/validate_native_campaign_checkpoint_file_publish_tu15.py')
    hashes = {str(path.relative_to(ROOT)): digest(path) for path in inputs}
    layout = reference(Xbe(NEW_DEFAULT), scratch)
    rows = [fixture(i, HEADER if i < 4 else 0) for i in range(8)]
    starts = {row['id']: row for row in physical(scratch,
        [dict(copy.deepcopy(row), return_pc=ENTRY) for row in rows], 'original-durable-resume-entry')}
    observed = physical(scratch, rows[:4], 'original-durable-resume-header-frame')
    layout['required_owners'] = {}
    (scratch / 'metadata.json').write_text(json.dumps(layout))
    rejected = physical(scratch, rows[4:], 'original-durable-resume-profile-rejection')
    for row in rejected:
        assert {HEADER, SIGNED_READ, PATH} <= set(row['executed_sites']) and not row['boundary_gp'][0] & 255
    observed += rejected
    native = comparisons(observed, starts, CALLER)
    data = scratch / 'durable-resume.json'
    data.write_text(json.dumps(native))
    driver = comparator(checker, scratch)
    outputs = {}
    for name, compiler, flags in (('gcc', 'g++', ['-O2']), ('clang', 'clang++', ['-O2']),
        ('sanitizers', 'clang++', ['-O1', '-fsanitize=address,undefined'])):
        binary = scratch / name
        run([compiler, '-std=c++20', *flags, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, *native_sources, '-o', binary])
        outputs[name] = run([binary, data])
        print(outputs[name], flush=True)
    assert hashes == {str(path.relative_to(ROOT)): digest(path) for path in inputs}
    report = dict(passed=True, original_image_sha256=NEW_PIN, original_caller=list(map(hex, (CALLER, ENTRY, RETURN))),
        comparisons=len(native), genuine_refused_profiles=len(rejected), genuine_header_calls=4,
        original_instructions=sum(row['original_instructions'] for row in observed),
        ordered_stores=sum(len(row['stores']) for row in native), native_results=outputs, source_hashes=hashes,
        owned_scratch=str(scratch), retained_large_artifacts=[], production_binding=False, live_file_read=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
