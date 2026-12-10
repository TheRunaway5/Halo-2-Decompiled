#!/usr/bin/env python3
"""Compare the raw 22CC28 save-state flag checks from real original caller frames."""

import argparse
import copy
import json
import os
from pathlib import Path

from validate_native_campaign_save_biped_motion_tu15 import (
    GAME_FLAG, NEW_DEFAULT, NEW_PIN, ROOT, SESSION_DATA, Xbe, cases, digest, physical, reference, run,
)

ENTRY, NEXT = 0x22CC28, 0x22CC45


def inputs():
    seed = next(row for row in cases() if row['prefix_veto'] == 'session')
    rows = []
    for local, game in ((0,0),(1,0),(0,1),(0x80,0xff),(0,0x80),(0xff,0)):
        row = copy.deepcopy(seed)
        for bank in row['banks']:
            if bank['address'] == SESSION_DATA:
                data = bytearray.fromhex(bank['before'])
                data[5] = local
                bank['before'] = data.hex()
            if bank['address'] == GAME_FLAG:
                bank['before'] = bytes([game]).hex()
        row.update(id=len(rows), name=f'flags_{local:02x}_{game:02x}', veto=bool(local or game), local=local)
        rows.append(row)
    return rows


def checker_source(checker, scratch):
    code = checker.read_text()
    code = code.replace('native_campaign_save_projectile_tu15.hpp','native_campaign_save_state_flags_tu15.hpp')
    code = code.replace('std::map<std::uint32_t, std::vector<std::byte>> banks;',
        'std::map<std::uint32_t, std::vector<std::byte>> banks;\n'
        '    mutable std::vector<std::array<std::uint32_t,2>> reads;')
    code = code.replace('const auto base = owner(address, values.size());\n        std::copy_n',
        'reads.push_back({address, std::uint32_t(values.size())});\n'
        '        const auto base = owner(address, values.size());\n        std::copy_n')
    first = code.index('        const bool direct = row.at("direct");')
    last = code.index('        check(abi.gp',first)
    code = code[:first] + '''        using Stage = NativeCampaignSaveStateFlagsStageTu15;
        const auto result = native_campaign_save_state_flags_stage_tu15(memory, abi, controls, {}, observe);
        check((result == Stage::state_veto) == row.at("veto").get<bool>(), "parent continuation");
        check(memory.reads == row.at("reads").get<decltype(memory.reads)>(), "ordered reads");
''' + code[last:]
    code = code.replace('const auto flags = direct ? ~0u : ~0x10u;', 'const auto flags = ~0x10u;')
    code = code.replace('native projectile provider/parent comparisons', 'native state-flag caller comparisons')
    driver = scratch/'state-flags-comparator.cpp'
    driver.write_text(code)
    return driver


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    source = ROOT/'src/campaign/ai/native_campaign_save_state_flags_tu15.cpp'
    checker = ROOT/'tests/native_campaign_save_projectile_tu15_tests.cpp'
    proof = [source, checker, Path(__file__).resolve(), ROOT/'include/halo2/native_campaign_save_state_flags_tu15.hpp',
        ROOT/'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
        ROOT/'tools/validate_native_campaign_save_biped_motion_tu15.py',
        ROOT/'tools/validate_native_campaign_save_player_unit_tu15.py',
        ROOT/'tools/observe_native_campaign_ai_awareness_callers_tu15.cpp']
    pins = {str(p.relative_to(ROOT)): digest(p) for p in proof}
    assert digest(NEW_DEFAULT) == NEW_PIN
    image = Xbe(NEW_DEFAULT)
    reference(image, scratch)
    metadata = scratch/'metadata.json'
    layout = json.loads(metadata.read_text())
    layout['required_owners'] = {str(NEXT): 'biped-motion provider'}
    metadata.write_text(json.dumps(layout))
    rows = inputs()
    prefixes = copy.deepcopy(rows)
    for row in prefixes:
        row['return_pc'] = ENTRY
    complete = physical(scratch, rows, 'flags-complete')
    joins = physical(scratch, prefixes, 'flags-actual-unit-miss')
    native = []
    for row, prefix in zip(complete, joins):
        assert prefix['completed'] and row['completed'] == row['veto'], row['name']
        assert all(pc in prefix['executed_sites'] for pc in (0xCE650,0x150A60,0x1509D0))
        assert row['completed'] or row['boundary']['instruction'] == NEXT
        reads = row['reads'][len(prefix['reads']):]
        assert (0x22cc35 in [event['instruction'] for event in reads]) == (not row['local'])
        stores = row['writes'][len(prefix['writes']):]
        assert not stores
        retained = {b['address']: b['after'] for b in prefix['banks']}
        native.append(dict(name=row['name'], veto=row['veto'], stores=stores,
            reads=[[r['address'], r['bytes']] for r in reads],
            before=dict(gp=prefix['boundary_gp'], fp=prefix['after_fp'], eflags=prefix['returned_eflags'],
                        xmm=prefix['returned_xmm'], live_x87=row['live_x87']),
            expected_gp=row['boundary_gp'], expected_fp=row['after_fp'],
            expected_eflags=row['returned_eflags'], expected_xmm=row['returned_xmm'],
            banks=[dict(address=b['address'], before=retained[b['address']], after=b['after']) for b in row['banks']]))
    fixture = scratch/'comparison.json'
    fixture.write_text(json.dumps(native))
    driver = checker_source(checker,scratch)
    outputs = {}
    for compiler in ('g++','clang++'):
        binary = scratch/compiler
        run([compiler,'-std=c++20','-O2','-fno-fast-math','-ffp-contract=off','-I',ROOT/'include',
             '-I',ROOT/'src',driver,source,'-o',binary])
        outputs[compiler] = run([binary,fixture])
        print(outputs[compiler],flush=True)
    assert pins == {str(p.relative_to(ROOT)): digest(p) for p in proof}
    args.report.parent.mkdir(parents=True,exist_ok=True)
    args.report.write_text(json.dumps(dict(passed=True,original_image_sha256=NEW_PIN,
        reference='offline physical unchanged i386',original_caller_frames=len(native),
        vetoes=sum(row['veto'] for row in native),ordered_reads=sum(len(row['reads']) for row in native),
        native_results=outputs,source_hashes=pins,owned_scratch=str(scratch),retained_large_artifacts=[],
        full_safety_predicate=False,production_binding=False),indent=2)+'\n')


if __name__ == '__main__':
    main()
