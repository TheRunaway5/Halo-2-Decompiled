#!/usr/bin/env python3
"""Compare the native 22CA50 request decision and both original acceptance frames."""

import argparse
import copy
import json
import os
import re
import struct
from pathlib import Path

from capstone import CS_AC_READ, CS_AC_WRITE
from capstone.x86_const import X86_OP_MEM

from generate_physics_live_support_tu15 import complete_body
from validate_native_campaign_ai_save_actor_tu15 import INPUTS, NEW_DEFAULT, NEW_PIN, ROOT, STOP, Xbe, _Code
from validate_native_campaign_save_biped_motion_tu15 import GAME_FLAG
from validate_native_campaign_save_pending_tu15 import authored_notice, cases as pending_cases, reference as pending_reference
from validate_native_campaign_save_safety_tu15 import comparator as predicate_comparator, record_cases, reference
from validate_native_campaign_save_projectile_tu15 import digest, physical, run
from validate_native_campaign_save_timestamp_tu15 import cases as accepted_cases, reference as accepted_reference

CONTROLLER, ORDINARY, CINEMATIC = 0x22CA50, 0x22CB32, 0x22CA90
REQUEST, CINEMATIC_STATE = 0x47C904, 0x51DF50
CINEMATIC_BYTES = INPUTS + 0x600
TIMER, CLOCK = INPUTS + 0x100, INPUTS


def original_sites(image, scratch):
    reference(image, scratch)
    metadata = scratch / 'metadata.json'
    layout = json.loads(metadata.read_text())
    layout['required_owners'] = {str(ORDINARY): 'ordinary save acceptance', str(CINEMATIC): 'cinematic save acceptance'}
    code = _Code(image, '.text')
    registers = {name: index for index, name in enumerate(('eax', 'ecx', 'edx', 'ebx', 'esp', 'ebp', 'esi', 'edi'))}
    sites = sorted(complete_body(code, CONTROLLER).code)
    for pc in sites:
        ins = code.at(pc)
        operands = []
        for operand in ins.operands:
            if operand.type != X86_OP_MEM:
                continue
            reads = bool(operand.access & CS_AC_READ) or ins.mnemonic in ('cmp', 'test', 'comiss', 'fld')
            writes = bool(operand.access & CS_AC_WRITE) and ins.mnemonic not in ('cmp', 'test', 'comiss', 'fld')
            if ins.mnemonic == 'fistp':
                reads, writes = False, True
            operands.append(dict(base=registers.get(ins.reg_name(operand.mem.base), -1),
                index=registers.get(ins.reg_name(operand.mem.index), -1), scale=operand.mem.scale,
                displacement=operand.mem.disp & 0xffffffff, bytes=operand.size, read=reads, write=writes))
        if ins.mnemonic in ('push', 'call', 'pop', 'ret'):
            pushes = ins.mnemonic in ('push', 'call')
            operands.append(dict(base=4, index=-1, scale=1, displacement=0xfffffffc if pushes else 0,
                bytes=4, read=not pushes, write=pushes))
        layout['sites'].append(dict(instruction=pc, bytes=ins.bytes.hex(), operands=operands))
    metadata.write_text(json.dumps(layout))
    return sites


def inputs():
    seed = next(row for row in record_cases() if row['name'] == 'parent_no_players')
    rows = []

    def add(label, mode, *, accept=0, cinematic=None, unsafe=0, delay=0, streak=0,
            stamp=0xffffffff, tick=100, requested=90, seconds=0x3d088889, rate=30):
        case = copy.deepcopy(seed)
        count = len(rows)
        data = {bank['address']: bytearray.fromhex(bank['before']) for bank in case['banks']}
        data[REQUEST] = struct.pack('<IiIH', mode & 0xffffffff, delay, requested, streak)
        data[CINEMATIC_STATE] = struct.pack('<I', CINEMATIC_BYTES if cinematic is not None else 0)
        if cinematic is not None:
            data[CINEMATIC_BYTES] = bytes([0, 0, 0, 0, 0, cinematic])
        data[GAME_FLAG] = bytes([unsafe])
        data[TIMER] = struct.pack('<I', stamp)
        data[CLOCK] = struct.pack('<HhII', 1, rate, seconds, tick)
        round_mode = count % 4
        case.update(id=count, name=label, entry=CONTROLLER, gameplay_entry=CONTROLLER, return_pc=STOP, decision=accept,
            before_fp=[0x027f | round_mode << 10, count % 8 << 11, 0x1f80 | round_mode << 13 | count % 64],
            banks=[dict(address=address, before=memory.hex()) for address, memory in sorted(data.items())])
        rows.append(case)

    add('idle', 0)
    add('signed_idle', -1, cinematic=0)
    add('cinematic_holds_regular', 1, cinematic=1)
    add('cinematic_holds_immediate', 3, cinematic=0x80)
    add('cinematic_accepts_mode_four', 4, cinematic=1, accept=2)
    add('cinematic_game_state_veto', 4, cinematic=0x80, unsafe=1)
    add('cinematic_refuses_wider_mode', 5, cinematic=1)
    add('ordinary_immediate', 3, cinematic=0, accept=1)
    add('ordinary_mode_four', 4, cinematic=0, accept=1)
    add('ordinary_game_state_veto', 3, unsafe=1)
    add('ordinary_timeout_after_game_state_veto', 3, unsafe=1, tick=65535, requested=0)
    add('waiting_regular', 1, delay=2)
    add('decrement_before_exact_timeout', 1, delay=1, requested=90, seconds=0x3f800000)
    add('no_timeout_ignores_elapsed', 2, delay=1, tick=0xfffffff0, requested=0x80000008)
    add('wrapped_positive_elapsed', 1, delay=1, tick=0x80000010, requested=0x7ffffff0, seconds=0x3f800000)
    add('unordered_timeout', 1, delay=1, seconds=0x7fc00000)
    add('regular_safe_one', 1)
    add('regular_safe_for_clock_wrap', 1, tick=0x80000010, requested=0x7ffffff0, seconds=0x3f800000)
    add('no_timeout_safe_two', 2, streak=1, delay=-1)
    add('regular_accepts_on_third', 1, streak=2, accept=1)
    add('no_timeout_accepts_on_third', 2, streak=2, accept=1)
    add('safe_streak_wraps_signed', 1, streak=0x7fff)
    add('veto_resets_streak', 1, streak=2, stamp=100)
    add('veto_no_timeout', 2, streak=3, stamp=100)
    add('negative_rate', 1, rate=-30)
    add('zero_rate', 1, rate=0)
    return rows


def compare_rows(rows, image, *, full=False):
    result = []
    for row in rows:
        calls = [store['instruction'] for store in row['writes'] if store['instruction'] in (
            0x22CADF, 0x22CB38, 0x22CB3D, 0x12E32B)]
        if full:
            assert row['completed'], (row['name'], row['boundary'])
            decision = 1 if row['stamp'] else 2 if row['publish'] else 0
            assert (0x12E2AB in row['executed_sites']) == row['publish'], row['name']
            assert (0x22CB52 in row['executed_sites']) == row['stamp'], row['name']
            if decision == 2:
                assert 0x22CA90 in row['executed_sites'], row['name']
                calls.insert(0, 0x22CA90)
        else:
            decision = 0 if row['completed'] else {ORDINARY: 1, CINEMATIC: 2}[row['boundary']['instruction']]
            assert decision == row['decision'], (row['name'], decision)
        checks = dict(name=row['name'], decision=decision, full=full, stores=row['writes'], calls=calls,
            before=dict(gp=row['gp'], fp=row['before_fp'], eflags=row['eflags'], live_x87=row['live_x87'],
                xmm=[[0x6b000000 + row['id'] * 37 + lane * 4 + word for word in range(4)] for lane in range(8)]),
            expected_gp=row['boundary_gp'], expected_fp=row['after_fp'], expected_eflags=row['returned_eflags'],
            expected_xmm=row['returned_xmm'], banks=list(row['banks']))
        for address in (0x450000, 0x46a000):
            contents = image.read(address, 4096).hex()
            checks['banks'].append(dict(address=address, before=contents, after=contents))
        result.append(checks)
    return result


def comparator(checker, scratch):
    cpp = predicate_comparator(checker, scratch).read_text()
    cpp = '''#include "halo2/native_campaign_save_controller_tu15.hpp"
#include "halo2/native_campaign_save_notice_locale_tu15.hpp"
#include "halo2/native_campaign_save_pending_tu15.hpp"
#include "halo2/native_campaign_save_player_heal_tu15.hpp"
''' + cpp
    cpp = cpp.replace('            if (call.instruction == 0x1d2744u', '''            if (call.instruction == 0x22cadfu && call.target == 0x22cb90u) {
                native_campaign_ai_save_safety_tu15(retained, child, controls, services, record);
            } else if (call.instruction == 0x22cb38u && call.target == 0x22ccd0u) {
                native_campaign_save_player_heal_tu15(retained, child, controls, services, record);
            } else if (call.instruction == 0x22cb3du && call.target == 0x12e2a0u) {
                native_campaign_save_pending_tu15(retained, child, controls, services, record);
            } else if (call.instruction == 0x12e32bu && call.target == 0x1a9d90u) {
                native_campaign_save_notice_locale_tu15(retained, child, controls, services, record);
            } else if (call.instruction == 0x1d2744u''')
    start = cpp.index('            check(!call.tail,')
    end = cpp.index('            if (call.instruction == 0x22cadfu', start)
    cpp = cpp[:start] + '''            if (call.tail) {
                check(call.instruction == 0x22ca90u && call.target == 0x12e2a0u, "cinematic tail publisher");
                native_campaign_save_pending_tu15(retained, child, controls, services, record);
                return;
            }
''' + cpp[end:]
    start = cpp.index('        const bool safe =')
    end = cpp.index('        check(calls ==', start)
    cpp = cpp[:start] + '''        const auto decision = row.at("full").get<bool>()
            ? native_campaign_save_controller_tu15(memory, abi, controls, services, observe)
            : native_campaign_save_controller_decide_tu15(memory, abi, controls, services, observe);
        check(unsigned(decision) == row.at("decision").get<unsigned>(), "original decision");
''' + cpp[end:]
    cpp = cpp.replace('complete campaign save-safety comparisons', 'campaign save controller comparisons')
    output = scratch / 'save-controller-comparator.cpp'
    output.write_text(cpp)
    return output


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    assert digest(NEW_DEFAULT) == NEW_PIN
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    image = Xbe(NEW_DEFAULT)
    available = original_sites(image, scratch)
    rows = physical(scratch, inputs(), 'original-save-controller')
    native = compare_rows(rows, image)
    accepted = scratch / 'complete-controller'
    accepted.mkdir()
    accepted_reference(image, accepted)
    completed = physical(accepted, accepted_cases(), 'original-checkpoint-publication')
    native += compare_rows(completed, image, full=True)
    locale = scratch / 'localized-controller'
    locale.mkdir()
    pending_reference(image, locale)
    locale_rows = [row for row in pending_cases(authored_notice()) if row['locale']]
    for row in locale_rows:
        row.update(stamp=row['return_pc'] != STOP, publish=True, return_pc=STOP)
    localized = physical(locale, locale_rows, 'original-localized-checkpoint')
    native += compare_rows(localized, image, full=True)
    fixture = scratch / 'controller-comparisons.json'
    fixture.write_text(json.dumps(native))
    cmake = ROOT / 'cmake/CampaignNativeAiSaveSafety.cmake'
    target_sources = cmake.read_text().split('add_library(halo2_native_campaign_save_safety_tu15', 1)[0]
    sources = [ROOT / path for path in re.findall(r'src/campaign/ai/\S+\.cpp', target_sources)]
    sources += [ROOT / path for path in ('src/core/native_tu15_data_array_iteration.cpp',
        'src/gameplay/weapons/native_weapon_effect_dispatch_tu15.cpp', 'src/campaign/ai/native_campaign_save_controller_tu15.cpp',
        'src/campaign/ai/native_campaign_save_timestamp_tu15.cpp', 'src/campaign/ai/native_campaign_save_pending_tu15.cpp',
        'src/campaign/ai/native_campaign_save_player_heal_tu15.cpp', 'src/campaign/ai/native_campaign_save_notice_locale_tu15.cpp')]
    checker = ROOT / 'tests/native_campaign_save_projectile_tu15_tests.cpp'
    driver = comparator(checker, scratch)
    proof = sources + [cmake, checker, Path(__file__).resolve(),
        ROOT / 'include/halo2/native_campaign_save_controller_tu15.hpp',
        ROOT / 'include/halo2/native_campaign_save_notice_locale_tu15.hpp',
        ROOT / 'include/halo2/native_campaign_save_pending_tu15.hpp',
        ROOT / 'include/halo2/native_campaign_save_player_heal_tu15.hpp',
        ROOT / 'include/halo2/native_campaign_save_timestamp_tu15.hpp',
        ROOT / 'src/campaign/ai/native_campaign_save_duration_tu15_internal.hpp',
        ROOT / 'tools/observe_native_campaign_ai_awareness_callers_tu15.cpp',
        ROOT / 'tools/validate_native_campaign_save_safety_tu15.py',
        ROOT / 'tools/validate_native_campaign_save_pending_tu15.py',
        ROOT / 'tools/validate_native_campaign_save_timestamp_tu15.py']
    hashes = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    results = {}
    for compiler in ('g++', 'clang++'):
        binary = scratch / compiler
        run([compiler, '-std=c++20', '-O2', '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections',
            '-fno-fast-math', '-ffp-contract=off', '-frounding-math', '-I', ROOT / 'include', '-I', ROOT / 'src',
            driver, *sources, '-o', binary])
        results[compiler] = run([binary, fixture])
        print(results[compiler], flush=True)
    assert hashes == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    executed = set().union(*(row['executed_sites'] for row in rows))
    report = dict(passed=True, original_image_sha256=NEW_PIN, comparisons=len(rows),
        complete_controller_comparisons=len(completed) + len(localized), localized_acceptances=len(localized),
        ordinary=sum(row['decision'] == 1 for row in rows), cinematic=sum(row['decision'] == 2 for row in rows),
        controller_sites_reached=len(executed.intersection(available)), controller_sites_total=len(available),
        ordered_stores=sum(len(row['writes']) for row in rows + completed + localized), native_results=results, source_hashes=hashes,
        owned_scratch=str(scratch), retained_large_artifacts=[], production_binding=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
