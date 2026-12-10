#!/usr/bin/env python3
"""Compare native 1272A0 to the original TU1.5 persistent save header reader."""

import argparse
import copy
import hashlib
import json
import os
import struct
from pathlib import Path

from validate_native_campaign_ai_save_timer_tu15 import build_reference, metadata
from validate_native_campaign_checkpoint_file_publish_tu15 import (
    NEW_DEFAULT, NEW_PIN, OBSERVER, ROOT, SP, Xbe, _Code, add_sites, comparisons, complete_body,
    digest, physical, run,
)

PARENT, CALLER, RETURN = 0x126BCA, 0x126BDC, 0x126BE1
ENTRY, AFTER_SUBMIT = 0x1272A0, 0x1272C1
SUBMIT, WAIT, PUMP, PATH = 0x21DEC0, 0x2DBF74, 0x128870, 0x21CAC0
BODY_PIN = 'd5129f2b700349a311d9b6e32d754d49620e34e7b1d753cf638e44450deae817'


def reference(image, scratch):
    code = _Code(image, '.text')
    assert hashlib.sha256(image.read(ENTRY, 0x5f)).hexdigest() == BODY_PIN
    layout = metadata(image)
    layout['required_owners'] = {str(SUBMIT): 'submit persistent read', str(WAIT): 'wait', str(PUMP): 'pump resources'}
    parent_sites = set()
    pc = PARENT
    while pc < RETURN:
        parent_sites.add(pc)
        pc += code.at(pc).size
    for site, owner in ((CALLER, ENTRY), (0x1272BC, SUBMIT), (0x1272D5, WAIT), (0x1272DA, PUMP)):
        ins = code.at(site)
        assert ins.mnemonic == 'call' and int(ins.op_str, 16) == owner
    add_sites(layout, code, parent_sites | complete_body(code, ENTRY).code.keys() |
        complete_body(code, SUBMIT).code.keys() | complete_body(code, PATH).code.keys())
    build_reference(image, layout, scratch)
    return layout


def make_case(index, name, phase, target, *, submitted=0, ready=0, result=0, invalid_selector=False):
    base = SP - 1024
    stack = bytearray((position * 19 + index * 23) & 255 for position in range(1344))
    esp = SP - 16 * (index % 4)
    selector = 0x5420 if not invalid_selector else 0x205420
    original_ebx, upper_eax = 0x7430def2, 0x615a3200
    if phase:
        stack[esp - base + 4] = ready
        stack[esp - base + 6] = result
        struct.pack_into('<I', stack, esp - base, original_ebx)
        struct.pack_into('<2I', stack, esp - base + 0x110, RETURN, SP + 0x20)
    gp = [upper_eax | submitted, 0x458dd92a, 0x8204e86d, original_ebx if not phase else original_ebx & ~255,
        esp, 0x890fea31, selector, 0xf0241028]
    return dict(id=index, name=name, phase=phase, entry=AFTER_SUBMIT if phase else PARENT,
        gameplay_entry=ENTRY if not phase else AFTER_SUBMIT, original_target=target, return_pc=RETURN,
        gp=gp, eflags=0x202 | (0x8d5 if index & 1 else 0),
        before_fp=[0x027f | ((index & 3) << 10), (index & 7) << 11, 0x1f80 | ((index & 3) << 13)],
        live_x87=[struct.pack('<QH', 0x9000000000000000 + (k << 57), 0x3fff + k).hex()
            for k in range(index % 4)], banks=[dict(address=base, before=stack.hex())])


def verify_submit_arguments(rows):
    for row in rows:
        if row['original_target'] != SUBMIT:
            continue
        assert row['boundary_gp'][7] == row['gp'][6]
        esp = row['boundary_gp'][4]
        bank = row['banks'][0]
        actual = struct.unpack_from('<6I', bytes.fromhex(bank['after']), esp - bank['address'])
        assert actual == (AFTER_SUBMIT, row['gp'][4], 0x1288, 0, 0x3fcd78, esp + 24 + 4), row['name']


def comparator(checker, scratch):
    code = checker.read_text().replace('native_campaign_save_projectile_tu15.hpp',
        'native_campaign_checkpoint_read_header_tu15.hpp')
    start = code.index('        const bool direct =')
    end = code.index('        check(abi.gp', start)
    code = code[:start] + '''        struct Child { std::uint32_t target; };
        SourcePhysicsWorldRuntimeServices services;
        services.required_owner = [&](auto &, const auto &call, auto &, const auto &) {
            check(!call.tail && ((call.target == 0x21dec0u && call.instruction == 0x1272bcu) ||
                (call.target == 0x2dbf74u && call.instruction == 0x1272d5u) ||
                (call.target == 0x128870u && call.instruction == 0x1272dau)), "original read owner");
            throw Child{call.target};
        };
        std::uint32_t target = 0;
        try {
            const auto phase = static_cast<NativeCheckpointReadHeaderPhaseTu15>(row.at("phase").get<unsigned>());
            native_campaign_checkpoint_read_header_tu15(memory, abi, controls, services, observe, phase);
        } catch (const Child &child) {
            target = child.target;
        }
        check(target == row.at("target").get<std::uint32_t>(), "read owner reached");
''' + code[end:]
    code = code.replace('''        // The provider's final ADD defines AF. The parent ends with TEST/XOR,
        // whose AF is undefined on both the early return and continuation.
        const auto flags = direct ? ~0u : ~0x10u;''', '''        // The final stack ADD defines AF. The service boundaries follow
        // XOR/TEST, whose AF is undefined.
        const auto flags = target ? ~0x10u : ~0u;''')
    code = code.replace('projectile provider/parent comparisons', 'persistent header-reader comparisons')
    driver = scratch / 'checkpoint-read-header-comparator.cpp'
    driver.write_text(code)
    return driver


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    assert digest(NEW_DEFAULT) == NEW_PIN
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    source = ROOT / 'src/campaign/ai/native_campaign_checkpoint_read_header_tu15.cpp'
    checker = ROOT / 'tests/native_campaign_save_projectile_tu15_tests.cpp'
    proof = (source, checker, OBSERVER, Path(__file__).resolve(),
        ROOT / 'include/halo2/native_campaign_checkpoint_read_header_tu15.hpp',
        ROOT / 'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
        ROOT / 'tools/validate_native_campaign_checkpoint_file_publish_tu15.py',
        ROOT / 'tools/validate_native_campaign_ai_save_timer_tu15.py')
    hashes = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    layout = reference(Xbe(NEW_DEFAULT), scratch)
    rows = [make_case(0, 'parent_read_entry', 0, SUBMIT),
        make_case(1, 'alternate_parent_read_entry', 0, SUBMIT),
        make_case(2, 'submit_rejected', 1, 0),
        make_case(3, 'complete_but_read_rejected', 1, 0, submitted=1, ready=1),
        make_case(4, 'complete_and_admitted', 1, 0, submitted=1, ready=1, result=1),
        make_case(5, 'full_completion_byte', 1, 0, submitted=2, ready=0x80, result=0x67),
        make_case(6, 'published_read_waits', 1, WAIT, submitted=1)]
    rows[1]['gp'][6] ^= 0x2070
    entries = [dict(copy.deepcopy(row), return_pc=ENTRY) for row in rows if not row['phase']]
    observed = physical(scratch, rows, 'original-header-reader')
    prefixes = {row['id']: row for row in physical(scratch, entries, 'original-caller-entry')}
    verify_submit_arguments(observed)
    native = comparisons(observed, prefixes, CALLER)

    # An impossible profile selector is rejected by unchanged 21CAC0 and 21DEC0.
    # Compare the native suffix from the genuine child return, separately from
    # the declared async completion profiles above.
    del layout['required_owners'][str(SUBMIT)]
    (scratch / 'metadata.json').write_text(json.dumps(layout))
    reject = make_case(7, 'original_selector_rejection', 0, 0, invalid_selector=True)
    rejected = physical(scratch, [reject], 'original-selector-rejection')[0]
    rejected_prefix = physical(scratch, [dict(copy.deepcopy(reject), return_pc=AFTER_SUBMIT)],
        'original-selector-rejection-prefix')[0]
    assert SUBMIT in rejected_prefix['executed_sites'] and PATH in rejected_prefix['executed_sites']
    assert rejected_prefix['boundary_gp'][0] & 255 == 0 and rejected['boundary_gp'][0] & 255 == 0
    rejected['phase'] = 1
    native.extend(comparisons([rejected], {reject['id']: rejected_prefix}, CALLER))

    fixture = scratch / 'header-reader.json'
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
    original_rows = [*observed, rejected]
    report = dict(passed=True, original_image_sha256=NEW_PIN, original_body_sha256=BODY_PIN,
        comparisons=len(native), genuine_caller_frames=len(prefixes), physical_file_selector_rejections=1,
        original_instructions=sum(row['original_instructions'] for row in original_rows),
        instruction_sites=sorted(set().union(*(row['executed_sites'] for row in original_rows))),
        declared_post_submit_frames=sum(bool(row['phase']) for row in observed),
        submit_boundary=list(map(hex,(0x1272BC, SUBMIT, AFTER_SUBMIT))),
        wait_pump_sites=list(map(hex,(0x1272D5, WAIT, 0x1272DA, PUMP))),
        original_caller=list(map(hex,(CALLER, ENTRY, RETURN))),
        instruction_patches=[], supplied_original_outcomes=False,
        ordered_stores=sum(len(row['stores']) for row in native), native_results=outputs, source_hashes=hashes,
        owned_scratch=str(scratch), retained_large_artifacts=[], production_binding=False, live_file_read=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
