#!/usr/bin/env python3
"""Compare native BSP object membership and retirement on unchanged i386."""

import argparse
import copy
import json
import os
import struct
from pathlib import Path

import validate_native_campaign_bsp_pre_switch_object_queries_tu15 as queries
from validate_native_campaign_map_player_creation_tu15 import (
    GAME, NEW_DEFAULT, NEW_PIN, OBSERVER, ROOT, SP, Xbe, abi, digest, physical, run, words,
)

base = queries.parent
PAIRS = base.RECORDS + 0x2800
TAG_TABLE, DEFINITION, MODEL, CONNECT = (base.BODIES + n for n in (0x500, 0x600, 0x700, 0x800))
PINS = {
    0xd79a0: '453341c1eb3fbfbc1f5bb564694948a08c3bde508fc8e46962926070490951b4',
    0xd78d0: '655f66197809d22e7593c1f46131ade1752ec0e53f271d87a93e05e3a91bb608',
    0xd8000: '6a74dd72cfc46e657e430fe1835d403763df97f9cf5b220e269ca5aab0f657b6',
    0xd8050: '0eae2a9954c412f57678b07afd4ba18d3220b4f95964bc2fbfad5ff5e1ca2eae',
    0xd7890: 'bcbbe18d0b5d5d8f6d58e7326b41651d0461f0c56a9c8c5cc707eda241983822',
    0xd78b0: 'b1e555098ae6be43d3916378e7369779c1b441ea8ce69279b570eba951b04d33',
    0xd77f0: 'e67eddc38d3712c06e0b7d30caf40c41b833c5adbd99e6f4f4558397394a0b13',
    0xd7ed0: '540d0f593647795c895db564dc617c3fafdcf414911ce40c8eb0943e1c5b02b3',
    0xb9330: '5598c9d4d153eb114e470a8bb5fb8dbefb0b15a8f727d66de4933c08bd3ab104',
}
REUSE = ROOT / 'src/campaign/scripting/native_campaign_cinematic_clone_attachment_tu15.cpp'


def reference(image, scratch):
    base.foundation.PINS.update(PINS)
    queries.reference(image, scratch)
    linker, assembly = scratch / 'link.ld', scratch / 'original.s'
    link = linker.read_text().rstrip()[:-1]
    linker.write_text(link + ' .retirement_tags 0x4f0000:{*(.retirement_tags)}}\n')
    with assembly.open('a') as output:
        output.write('.section .retirement_tags,"aw"\n.space 0x1000\n')
    run(['as', '--32', assembly, '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', linker, scratch / 'original.o', '-o', scratch / 'reference'])


def inputs(image):
    source = {row['name']: row for row in queries.inputs(image)}
    sphere = source['spherical_membership_requires_real_provider']
    key = 0x00010000
    spatial = (
        ('resident_bsp_matches', 0, 0, (), 0, base.RET, False),
        ('object_without_bsp', 0xff, 0, (), 0, base.RET, False),
        ('requested_bsp_unset', 1, -1, (), 0, base.RET, False),
        ('empty_inter_bsp_pair_list', 1, 0, (), 0, base.RET, True),
        ('negative_inter_bsp_pair_count', 1, 0, (), -1, base.RET, True),
        ('sorted_pairs_below_requested_key', 1, 0, ((0, -1), (3, -1), (12, -1)), 3, base.RET, True),
        ('sorted_pairs_include_empty_match', 1, 0, ((0, -1), (key, -1), (key, -1), (0x70000, -1)), 4, base.RET, True),
        ('real_pair_selects_trigger', 1, 0, ((0, -1), (key, -1), (key, 2), (0x70000, -1)), 4, 0x11eba0, True),
        ('real_pair_from_reversed_ordinals', 0, 1, ((key, 9),), 1, 0x11eba0, True),
        ('signed_negative_resident_key', 0xfd, 0, ((0xfffd, 2),), 1, 0x11eba0, True),
    )
    for name, old_body, requested, pairs, count, terminal, lookup in spatial:
        row = copy.deepcopy(sphere)
        banks = {part['address']: bytearray.fromhex(part['before']) for part in row['banks']}
        banks[base.BODIES][0xae] = old_body
        struct.pack_into('<I', banks[SP - 0x420], 0x420, requested & 0xffffffff)
        previous = -1
        if requested == -1:
            previous = 0
            struct.pack_into('<H', banks[base.STATE], 0, 0)
            struct.pack_into('<H', banks[GAME], 2, 0)
            struct.pack_into('<H', banks[0x474c24], 0, 0)
        scenario = banks[base.SCENARIO]
        scenario.extend(bytes(0x388 - len(scenario)))
        struct.pack_into('<iI', scenario, 0x380, count, PAIRS)
        if pairs:
            banks[PAIRS] = b''.join(struct.pack('<IhH', k, trigger, 0) for k, trigger in pairs)
        yield dict(row, name=name, return_pc=terminal, expected_previous=previous, expected_request=requested,
            membership=True, lookup=lookup, full_park=False,
            banks=[dict(address=address, before=data.hex()) for address, data in sorted(banks.items())])

    retirement = (
        ('existing_attachment_defers_retirement', 1, 2, 0, 0, 0, -1, None, base.RET, True),
        ('unit_definition_defers_retirement', 1, -1, 0, 0, 0, -1, None, base.RET, True),
        ('ordinary_park_clears_active_header_and_count', 2, 2, 0x4000, 1, 0, -1, None, base.RET, True),
        ('registered_campaign_object_protected', 5, -1, 0, 0, 4, 0x92ac0000, None, base.RET, False),
        ('registered_campaign_object_without_owner', 5, -1, 0, 0, 4, -1, None, 0xba3e0, False),
        ('ordinary_object_reaches_deactivate', 5, -1, 0, 0, 0, -1, None, 0xba3e0, False),
        ('type_six_defers_for_positive_tag_provider', 6, -1, 0, 0, 0, -1, 1, base.RET, True),
        ('type_six_deactivates_for_zero_tag_count', 6, -1, 0, 0, 0, -1, 0, 0xba3e0, False),
        ('type_six_no_tag_pointer', 6, -1, 0, 0, 4, 0x92ac0000, 'absent', base.RET, False),
        ('type_six_no_model_tag', 6, -1, 0, 0, 4, 0x92ac0000, 'no_model', base.RET, False),
        ('existing_spatial_object_requires_disconnect', 2, 2, 0x100, 0, 0, -1, None, 0xba7e0, False),
        ('active_unit_requires_native_physics_release', 1, 2, 0, 1, 0, -1, None, 0x1cc440, False),
    )
    for name, kind, attachment, flags, header_flags, mode, owner, model, terminal, full_park in retirement:
        row = copy.deepcopy(source['placement_mask_miss_retires'])
        banks = {part['address']: bytearray.fromhex(part['before']) for part in row['banks']}
        body, raw = banks[base.BODIES], banks[base.RECORDS]
        raw[2:4] = bytes((header_flags, kind))
        body[0xaa:0xac] = bytes((kind, 4))
        body[0xb0] = 0xff
        body[0x12c] = 0
        struct.pack_into('<h', body, 0xac, attachment)
        struct.pack_into('<I', body, 4, flags)
        struct.pack_into('<I', body, 0xd4, owner & 0xffffffff)
        banks[GAME][0xc] = mode
        if flags & 0x4000:
            banks[0x4eabc4] = words(CONNECT)
            banks[CONNECT] = words(1, 14)
        if kind == 6:
            struct.pack_into('<I', body, 0, 0xaf1c0000)
            banks[0x4f0414] = words(TAG_TABLE)
            banks[TAG_TABLE] = words(0, 0, 0 if model == 'absent' else DEFINITION, 0, 0, 0, MODEL, 0)
            if model != 'absent':
                definition = bytearray(0x3c)
                struct.pack_into('<I', definition, 0x38, 0xffffffff if model == 'no_model' else 0x88ab0001)
                banks[DEFINITION] = definition
                if model != 'no_model':
                    banks[MODEL] = bytes(0x60) + struct.pack('<i', model)
        yield dict(row, name=name, return_pc=terminal, expected_previous=-1, expected_request=0,
            membership=False, lookup=False, full_park=full_park,
            banks=[dict(address=address, before=data.hex()) for address, data in sorted(banks.items())])


def comparisons(image, scratch):
    rows = [dict(row, id=n) for n, row in enumerate(inputs(image))]
    starts = {row['id']: row for row in physical(scratch, [dict(row, return_pc=base.ENTRY)
        for row in copy.deepcopy(rows)], 'caller-datum-evidence')}
    results = []
    for row in physical(scratch, rows, 'original-full-membership-and-retirement'):
        first = starts[row['id']]
        terminal = row['return_pc']
        visits = set(row['executed_sites'])
        assert first['completed'] and row['completed']
        assert (0xd79a0 in visits) == row['membership'] and (0xd77f0 in visits) != row['membership']
        assert (0xd78d0 in visits) == row['lookup']
        assert (0xd785c in visits) == row['full_park']
        starts_by_address = {bank['address']: bank['after'] for bank in first['banks']}
        banks = {bank['address']: bytes.fromhex(bank['after']) for bank in row['banks']}
        assert struct.unpack('<hH', banks[base.STATE]) == (
            row['expected_request'] if terminal == base.RET else row['expected_previous'], 0x7ace)
        if row['full_park']:
            assert struct.unpack_from('<I', banks[base.BODIES], 4)[0] & 0x08000080 == 0x08000080
        if CONNECT in banks:
            assert struct.unpack_from('<H', banks[CONNECT], 4)[0] == 13
        results.append(dict(name=row['name'], start=abi(first), end=abi(row), membership=row['membership'],
            boundary=0 if terminal == base.RET else terminal, stores=row['writes'][len(first['writes']):],
            banks=[dict(bank, before=starts_by_address[bank['address']]) for bank in row['banks']]))
    return results


DRIVER = queries.DRIVER.replace(
    '#include "campaign/native_campaign_bsp_pre_switch_object_queries_tu15.hpp"',
    '#include "campaign/native_campaign_bsp_pre_switch_object_queries_tu15.hpp"\n'
    '#include "campaign/native_campaign_bsp_object_membership_tu15.hpp"\n'
    '#include "campaign/native_campaign_bsp_object_retirement_tu15.hpp"',
).replace(
    '{0xd77f0u,0xd7506u}};',
    '{0xd77f0u,0xd7506u},{0x11eba0u,0xd796bu},{0x1cc440u,0xb936cu},{0xba7e0u,0xd7843u},{0xba3e0u,0xd787eu}};',
).replace(
    '            throw Child{call.target};',
    '''            if (call.target == 0xd79a0u) {
                native_campaign_bsp_object_membership_tu15::run(owner, abi, *abi.floating_point, services, observer);
                return;
            }
            if (native_campaign_bsp_object_retirement_tu15::try_run(owner, call, abi, *abi.floating_point, services, observer))
                return;
            throw Child{call.target};''',
).replace('active BSP pre-switch object comparisons', 'BSP membership and retirement comparisons')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    proof = (Path(__file__).resolve(), OBSERVER, Path(queries.__file__).resolve(), Path(base.__file__).resolve(),
        Path(base.foundation.__file__).resolve(), Path(base.foundation.participants.__file__).resolve(), *(ROOT / path for path in (
            'src/campaign/native_campaign_bsp_object_membership_tu15.hpp',
            'src/campaign/native_campaign_bsp_object_retirement_tu15.hpp',
            'src/campaign/native_campaign_bsp_pre_switch_objects_tu15.hpp',
            'src/campaign/native_campaign_bsp_pre_switch_object_queries_tu15.hpp',
            'src/campaign/scripting/native_campaign_cinematic_clone_internal_tu15.hpp',
            'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
            'src/physics/runtime/native_tu15_object_scan.hpp',
            'src/gameplay/objects/native_tu15_object_body_raw_frame.hpp',
            'include/halo2/native_tu15_object_scan_kernel.hpp',
            'include/halo2/native_tu15_object_body_kernel.hpp',
            'tools/validate_native_campaign_ai_save_timer_tu15.py',
            'tools/validate_native_campaign_save_pending_tu15.py')))
    pins = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    assert digest(NEW_DEFAULT) == NEW_PIN
    image = Xbe(NEW_DEFAULT)
    reference(image, scratch)
    rows = comparisons(image, scratch)
    data, driver = scratch / 'bsp-continuations.json', scratch / 'bsp-continuations.cpp'
    data.write_text(json.dumps(rows))
    driver.write_text(DRIVER)
    results = {}
    for label, compiler, options in (('gcc', 'g++', ['-O2']), ('clang', 'clang++', ['-O2']),
            ('sanitizers', 'g++', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie'])):
        executable = scratch / f'bsp-continuations-{label}'
        run([compiler, '-std=c++20', *options, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, '-o', executable])
        results[label] = run([executable, data])
        print(results[label], flush=True)
    assert pins == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN, original_caller='0x11e94b',
        original_owners={hex(k): v for k, v in (base.PINS | queries.PINS | PINS).items()},
        complete_membership_returns=[row['name'] for row in rows if row['membership'] and not row['boundary']],
        complete_retirement_returns=[row['name'] for row in rows if not row['membership'] and not row['boundary']],
        required_child_frames=[dict(case=row['name'], target=hex(row['boundary'])) for row in rows if row['boundary']],
        ordered_stores=sum(len(row['stores']) for row in rows), source_hashes=pins, native_results=results,
        owned_scratch=str(scratch), retained_large_artifacts=[], world_source_edited=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
