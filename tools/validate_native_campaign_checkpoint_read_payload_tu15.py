#!/usr/bin/env python3
"""Compare the native full checkpoint read at its original durable-loader caller."""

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

PARENT, CALLER, RETURN = 0x126C70, 0x126C7D, 0x126C82
ENTRY, AFTER_SUBMIT = 0x127310, 0x127325
SUBMIT, WAIT, PUMP, PATH = 0x21DEC0, 0x2DBF74, 0x128870, 0x21CAC0
BODY_PIN = 'fa610ff33dfedbbd7396528faa8ebea2982b758046e699e3aa6bc0588a9fe787'


def reference(scratch):
    image = Xbe(NEW_DEFAULT)
    assert hashlib.sha256(image.read(ENTRY, 0x3f)).hexdigest() == BODY_PIN
    code = _Code(image, '.text')
    layout = metadata(image)
    layout['required_owners'] = {str(SUBMIT): 'persistent read', str(WAIT): 'runtime wait',
        str(PUMP): 'resource pump'}
    for site, owner in ((CALLER, ENTRY), (0x127320, SUBMIT), (0x127337, WAIT), (0x12733C, PUMP)):
        assert code.at(site).mnemonic == 'call' and int(code.at(site).op_str, 16) == owner
    sites = set()
    pc = PARENT
    while pc < RETURN:
        sites.add(pc)
        pc += code.at(pc).size
    for entry in (ENTRY, SUBMIT, PATH):
        sites.update(complete_body(code, entry).code)
    add_sites(layout, code, sites)
    build_reference(image, layout, scratch)
    assembly, linker = scratch / 'original.s', scratch / 'link.ld'
    with assembly.open('a') as output:
        output.write('.section .payload_globals,"aw"\n.space 4096\n')
    linker.write_text(linker.read_text().rstrip()[:-1] + ' .payload_globals 0x4f2000:{*(.payload_globals)} }\n')
    run(['as', '--32', assembly, '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', linker, scratch / 'original.o', '-o', scratch / 'reference'])
    return layout


def fixture(index, name, target, *, invalid=False, ready=0):
    base = SP - 1536
    esp = SP - (index % 4) * 16
    region = bytearray((n * 19 + index * 23) & 255 for n in range(1824))
    region[esp - 4 - 0x10c - base] = ready
    selector = 0x205420 if invalid else 0x5420 + (index << 16)
    destination = 0x1270000 + index * 0x100
    gp = [0x65ead000, 0x458dd92a, 0x8204e86d, 0x7430def2, esp, 0x890fea31, selector, 0xf0241028]
    return dict(id=index, name=name, phase=0, original_target=target, entry=PARENT,
        gameplay_entry=ENTRY, return_pc=RETURN, gp=gp, eflags=0x202 | (0x8d5 if index & 1 else 0),
        before_fp=[0x027f | ((index & 3) << 10), (index & 7) << 11, 0x1f80 | ((index & 3) << 13)],
        live_x87=[struct.pack('<QH', 0x9000000000000000 + (n << 57), 0x3fff + n).hex()
            for n in range(index % 4)],
        banks=[dict(address=0x4f2950, before=struct.pack('<I', destination).hex()),
            dict(address=base, before=region.hex())])


def comparator(scratch, checker):
    code = checker.read_text().replace('native_campaign_save_projectile_tu15.hpp',
        'native_campaign_checkpoint_read_payload_tu15.hpp')
    code = '#include "halo2/native_campaign_checkpoint_signed_read_tu15.hpp"\n' + code
    start = code.index('        const bool direct =')
    end = code.index('        check(abi.gp', start)
    code = code[:start] + '''        struct Boundary { std::uint32_t target; };
        SourcePhysicsWorldRuntimeServices services;
        services.required_owner = [&](auto &bank, const auto &call, auto &state, const auto &observer) {
            check(!call.tail && ((call.instruction == 0x127320u && call.target == 0x21dec0u) ||
                (call.instruction == 0x127337u && call.target == 0x2dbf74u) ||
                (call.instruction == 0x12733cu && call.target == 0x128870u)), "actual payload owner");
            const auto completed = row.at("declared_transfer").get<bool>();
            if (call.target != 0x21dec0u || call.target == row.at("target"))
                throw Boundary{call.target};
            if (completed) {
                state.gp[0] = (state.gp[0] & ~255u) | 1u;
                state.gp[4] += 24u;
            } else {
                native_campaign_checkpoint_signed_read_tu15(bank, state, controls, services, observer);
            }
        };
        std::uint32_t target = 0;
        try {
            native_campaign_checkpoint_read_payload_tu15(memory, abi, controls, services, observe);
        } catch (const Boundary &boundary) {
            target = boundary.target;
        }
        check(target == row.at("target"), "expected payload owner");
''' + code[end:]
    code = code.replace('const auto flags = direct ? ~0u : ~0x10u;', 'const auto flags = target ? ~0x10u : ~0u;')
    code = code.replace('projectile provider/parent comparisons', 'persistent payload-reader comparisons')
    driver = scratch / 'checkpoint-read-payload-comparator.cpp'
    driver.write_text(code)
    return driver


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    assert digest(NEW_DEFAULT) == NEW_PIN
    root_prefix = ROOT / 'src/campaign/ai'
    reader = root_prefix / 'native_campaign_checkpoint_read_payload_tu15.cpp'
    transfer = root_prefix / 'native_campaign_checkpoint_signed_read_tu15.cpp'
    checker = ROOT / 'tests/native_campaign_save_projectile_tu15_tests.cpp'
    source_inputs = (reader, transfer, checker, OBSERVER, Path(__file__).resolve(),
        root_prefix / 'native_campaign_ai_behavior_score_frame_tu15.hpp',
        ROOT / 'include/halo2/native_campaign_checkpoint_read_payload_tu15.hpp',
        ROOT / 'include/halo2/native_campaign_checkpoint_signed_read_tu15.hpp',
        ROOT / 'tools/validate_native_campaign_checkpoint_file_publish_tu15.py',
        ROOT / 'tools/validate_native_campaign_ai_save_timer_tu15.py')
    hashes = {str(path.relative_to(ROOT)): digest(path) for path in source_inputs}
    layout = reference(scratch)
    submits = [fixture(index, name, SUBMIT, ready=ready) for index, name, ready in (
        (0, 'genuine_submit', 0), (1, 'genuine_alternate_submit', 0),
        (2, 'declared_success_ready', 1), (3, 'declared_success_full_ready_byte', 0xa7),
        (4, 'declared_success_requires_wait', 0))]
    rejected = [fixture(index, 'genuine_selector_rejection_' + str(index), 0, invalid=True)
        for index in range(5, 8)]
    starts = {row['id']: row for row in physical(scratch,
        [dict(copy.deepcopy(row), return_pc=ENTRY) for row in submits + rejected], 'actual-payload-entry')}
    prefixes = physical(scratch, submits, 'original-payload-submit')
    for row in prefixes:
        esp = row['boundary_gp'][4]
        bank = row['banks'][1]
        caller_data = struct.unpack_from('<I', bytes.fromhex(row['banks'][0]['before']))[0]
        assert struct.unpack_from('<6I', bytes.fromhex(bank['after']), esp - bank['address']) == (
            AFTER_SUBMIT, 0, 0, caller_data, 0x3fe000, esp + 24)
        assert row['boundary_gp'][7] == row['gp'][6]

    continuations = []
    for row in prefixes[2:]:
        gp = row['boundary_gp'].copy()
        gp[0] = (gp[0] & ~255) | 1
        gp[4] += 24
        continuations.append(dict(copy.deepcopy(row), entry=AFTER_SUBMIT, gp=gp,
            eflags=row['returned_eflags'], before_fp=row['after_fp'], original_target=WAIT if row['id'] == 4 else 0,
            banks=[dict(address=bank['address'], before=bank['after']) for bank in row['banks']]))
    suffixes = physical(scratch, continuations, 'original-with-declared-transfer-return')
    stitched = []
    for prefix, suffix in zip(prefixes[2:], suffixes, strict=True):
        stitched.append(dict(suffix, writes=prefix['writes'] + suffix['writes'],
            original_instructions=prefix['original_instructions'] + suffix['original_instructions']))

    del layout['required_owners'][str(SUBMIT)]
    (scratch / 'metadata.json').write_text(json.dumps(layout))
    reject_results = physical(scratch, rejected, 'original-genuine-rejected-payloads')
    for row in reject_results:
        assert SUBMIT in row['executed_sites'] and PATH in row['executed_sites']
        assert not row['boundary_gp'][0] & 255
    observed = prefixes[:2] + stitched + reject_results
    native = comparisons(observed, starts, CALLER)
    for row in native:
        row['declared_transfer'] = row['name'].startswith('declared_')
    fixture_path = scratch / 'payload-reader.json'
    fixture_path.write_text(json.dumps(native))
    driver = comparator(scratch, checker)
    outputs = {}
    for name, compiler, flags in (('gcc', 'g++', ['-O2']), ('clang', 'clang++', ['-O2']),
        ('sanitizers', 'clang++', ['-O1', '-fsanitize=address,undefined'])):
        binary = scratch / name
        run([compiler, '-std=c++20', *flags, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, reader, transfer, '-o', binary])
        outputs[name] = run([binary, fixture_path])
        print(outputs[name], flush=True)
    assert hashes == {str(path.relative_to(ROOT)): digest(path) for path in source_inputs}
    report = dict(passed=True, original_image_sha256=NEW_PIN, original_body_sha256=BODY_PIN,
        original_caller=list(map(hex, (CALLER, ENTRY, RETURN))),
        original_instructions=sum(row['original_instructions'] for row in observed), comparisons=len(native),
        genuine_submit_handoffs=2, genuine_selector_rejections=len(reject_results),
        declared_post_submit_continuations=len(stitched), ordered_stores=sum(len(row['stores']) for row in native),
        native_results=outputs, source_hashes=hashes, owned_scratch=str(scratch), retained_large_artifacts=[],
        production_binding=False, live_file_read=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
