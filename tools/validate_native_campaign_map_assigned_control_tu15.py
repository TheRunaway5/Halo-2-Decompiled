#!/usr/bin/env python3
"""Compare the native controller profile publication through the real roster return."""

import argparse
import copy
import json
import os
import struct
from pathlib import Path

import validate_native_campaign_map_local_control_tu15 as local
import validate_native_campaign_map_participants_tu15 as participants
from validate_native_campaign_map_player_creation_tu15 import (
    BITMAP, NEW_DEFAULT, NEW_PIN, OBSERVER, PLAYERS, POOL, RECORDS, ROOT, STRIDE,
    Xbe, abi, digest, physical, run, words,
)

CONTROL, CONTROL_STRIDE, VIEWS = 0x55d770, 0xc74, RECORDS + 0x2400
VIEW_BINDING, VIEW_STRIDE = 0x52be64, 0x1b0
HEADER = ROOT / 'src/campaign/native_campaign_map_local_control_tu15.hpp'
PROFILE = ROOT / 'src/campaign/native_campaign_map_local_control_profile_tu15.hpp'


def reference(image, scratch):
    local.creation.PINS[local.TAIL] = local.PIN
    local.creation.reference(image, scratch)
    sections = (('.profile_binding', 0x52b000, 0x1000), ('.profile_controller', 0x55d000, 0x4000))
    linker, assembly = scratch / 'link.ld', scratch / 'original.s'
    link = linker.read_text().rstrip()[:-1]
    with assembly.open('a') as output:
        for section, address, length in sections:
            assert f'0x{address:x}:' not in link
            link += f' {section} 0x{address:x}:{{*({section})}}'
            output.write(f'.section {section},"aw"\n.space 0x{length:x}\n')
    linker.write_text(link + '}\n')
    run(['as', '--32', assembly, '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', linker, scratch / 'original.o', '-o', scratch / 'reference'])


def assigned_inputs(scratch):
    empty = []
    for seed in participants.cases():
        if seed['return_pc'] != local.TAIL:
            continue
        players = next(bank for bank in seed['banks'] if bank['address'] == PLAYERS)
        data = bytearray.fromhex(players['before'])
        struct.pack_into('<IIII', data, 0xc, *(0xffffffff,) * 4)
        players['before'] = data.hex()
        empty.append(dict(seed, return_pc=local.TAIL_SITE))
    starters = physical(scratch, empty, 'genuine-map-roster-tail-callers')
    patterns = (
        ((0, 0, True, 0xffffffff, 0xffffffff, 0x10),),
        ((1, 1, True, 0x80000007, 0x80000005, 0x22303),),
        ((2, 2, False, 0xffffffff, 0xffffffff, 0x11),),
        ((3, 3, True, 0x55555555, 0xaaaaaaaa, 0xffffffff),),
        ((0, 3, True, 0x55555555, 0x77777777, 0x113a),
         (2, 1, False, 0xaaaaaaaa, 0x55555555, 0x123d)),
        ((0, 1, False, 0xffffffff, 0xffffffff, 0x16),
         (1, 3, True, 0xaaaaaaaa, 0xeeeeeeee, 0xb4d04),
         (3, 2, True, 0x80000101, 0x80010100, 0xfa804)),
        ((0, 0, True, 0x00001111, 0xffff1111, 0x2b44),
         (1, 2, True, 0xaa5a6aaa, 0x557d9ff5, 0x21504),
         (2, 3, False, 0xffff0000, 0x0000ffff, 0x01832),
         (3, 1, True, 0x314afc16, 0x55df3400, 0xa015)),
    )
    rows = []
    for starter in starters:
        assert starter['completed'] and participants.ENTRY in starter['executed_sites']
        for pattern in patterns:
            banks = {bank['address']: bytearray.fromhex(bank['after']) for bank in starter['banks']}
            roster = bytearray(16 * STRIDE)
            views = bytearray(((0x9a + n * 3 + starter['id']) & 255) for n in range(VIEW_STRIDE * 4))
            controllers = bytearray(CONTROL_STRIDE * 4)
            entries = []
            bitmap = 0
            for local_slot, controller, enabled, first, second, profile in pattern:
                index = (starter['id'] + local_slot * 5) % 16
                salt = 0xfa04 + local_slot * 0x013
                struct.pack_into('<H', roster, index * STRIDE, salt)
                struct.pack_into('<I', roster, index * STRIDE + 0x24, controller)
                struct.pack_into('<I', banks[PLAYERS], 0xc + local_slot * 4, salt << 16 | index)
                bitmap |= 1 << index
                source = controller * CONTROL_STRIDE
                controllers[source] = 0x30 if enabled else 0xa4
                controllers[source + 0x18:source + 0x1f8] = bytes((n * 11 + controller * 7) & 255 for n in range(0x1e0))
                struct.pack_into('<II', controllers, source + 0x140, first, second)
                struct.pack_into('<I', controllers, source + 0x1f8, profile)
                entries.append(dict(local=local_slot, controller=controller, enabled=enabled, mask=first & second, profile=profile))
            # In mixed profiles, include a resident local player without a
            # controller. It still follows the original unassigned return arm.
            skipped = None
            if len(pattern) == 2:
                skipped = 3
                index, salt = (starter['id'] + 3 * 5) % 16, 0x94e4
                struct.pack_into('<H', roster, index * STRIDE, salt)
                struct.pack_into('<I', roster, index * STRIDE + 0x24, 0xffffffff)
                struct.pack_into('<I', banks[PLAYERS], 0xc + 4 * skipped, salt << 16 | index)
                bitmap |= 1 << index
            pool = banks[POOL]
            struct.pack_into('<II', pool, 0x20, 16, STRIDE)
            struct.pack_into('<II', pool, 0x38, bitmap.bit_length(), bitmap.bit_count())
            struct.pack_into('<II', pool, 0x44, RECORDS, BITMAP)
            banks.update({RECORDS: roster, BITMAP: words(bitmap), VIEW_BINDING: words(VIEWS), VIEWS: views, CONTROL: controllers})
            rows.append(dict(id=len(rows), name=f'{starter["name"]}_{len(rows)}', plans=entries, skipped=skipped,
                entry=local.TAIL_SITE, gameplay_entry=local.TAIL, return_pc=local.RETURN, gp=starter['boundary_gp'],
                eflags=starter['returned_eflags'], before_fp=starter['after_fp'], live_x87=[],
                banks=[dict(address=address, before=data.hex()) for address, data in sorted(banks.items())]))
    return rows


def comparison_rows(scratch):
    original, empty, unassigned = local.comparison_rows(scratch)
    populated = assigned_inputs(scratch)
    entries = {row['id']: row for row in physical(scratch, [dict(row, return_pc=local.TAIL)
        for row in copy.deepcopy(populated)], 'assigned-controller-native-entry')}
    published = 0
    for row in physical(scratch, populated, 'complete-original-assigned-controller-returns'):
        entry = entries[row['id']]
        assert row['completed'] and entry['completed'] and 0x1ef87b in row['executed_sites']
        stores = row['writes'][len(entry['writes']):]
        writes_at = lambda pc: sum(item['instruction'] == pc for item in stores)
        assigned = len(row['plans'])
        valid = sum(plan['enabled'] for plan in row['plans'])
        published += assigned
        assert writes_at(0x1ef739) == assigned
        assert writes_at(0x1ef701) == 120 * valid and writes_at(0x1ef710) == 120 * (assigned - valid)
        assert writes_at(0x1ef781) == 8 * assigned and writes_at(0x1ef820) == 8 * assigned
        banks = {bank['address']: bytes.fromhex(bank['after']) for bank in row['banks']}
        begins = {bank['address']: bank['after'] for bank in entry['banks']}
        old_views = bytes.fromhex(begins[VIEWS])
        expected_views = bytearray(old_views)
        for plan in row['plans']:
            view = plan['local'] * VIEW_STRIDE
            source = plan['controller'] * CONTROL_STRIDE
            if plan['enabled']:
                expected_views[view + 0x170:view + 0x190] = banks[CONTROL][source + 0x140:source + 0x160]
            else:
                expected_views[view + 0x170:view + 0x190] = bytes(0x20)
            struct.pack_into('<I', expected_views, view + 0x190, plan['profile'] if plan['enabled'] else 0xffffffff)
            for option in range(32):
                value = 5 if plan['enabled'] and (plan['mask'] & 1 << option) else 0
                struct.pack_into('<HH', expected_views, view + 4 * option, value, 0)
        assert banks[VIEWS] == expected_views, row['name']
        original.append(dict(name=row['name'], start=abi(entry), end=abi(row),
            assigned=True, stores=stores, banks=[dict(bank, before=begins[bank['address']]) for bank in row['banks']]))
    return original, empty, unassigned, len(populated), published


DRIVER = local.DRIVER.replace(
    '0u);\n                const auto expected',
    '4u);\n                const auto expected',
).replace(
    'if (memory.banks.contains(0x1008000u)) {',
    '''if (row.value("assigned", false) && row == rows[64]) {
            const auto saved = memory.banks;
            auto refuse = [&](auto candidate) {
                const auto before = memory.banks;
                const auto incoming = candidate;
                check(!try_run(memory, call, candidate, *candidate.floating_point, services, observe),
                    "an invalid assigned controller was admitted");
                check(before == memory.banks && stores.empty() && candidate.gp == incoming.gp &&
                    candidate.eflags == incoming.eflags, "invalid assigned controller changed source state");
                memory.banks = saved;
            };
            const auto players = r(memory, identity::players, 4u);
            const auto handle = r(memory, players + 0xcu, 4u);
            const auto row_address = 0x1008000u + (handle & 0xffffu) * 0x21cu;
            w(memory, {}, 0, row_address, 2u, 0u);
            refuse(state);
            w(memory, {}, 0, row_address + 0x24u, 4u, 4u);
            refuse(state);
            w(memory, {}, 0, 0x100b000u, 4u, 0u);
            refuse(state);
            w(memory, {}, 0, 0x52be64u, 4u, 0u);
            refuse(state);
            auto backwards = state;
            backwards.eflags |= 0x400u;
            refuse(backwards);
            memory.banks.at(0x100a400u).resize(0x190u);
            refuse(state);
        }
        if (!row.value("assigned", false) && memory.banks.contains(0x1008000u)) {''',
).replace('complete local control comparisons', 'complete local and assigned control comparisons')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    proof = (Path(__file__).resolve(), OBSERVER, HEADER, PROFILE, Path(local.__file__).resolve(),
        Path(local.creation.__file__).resolve(), Path(participants.__file__).resolve(), *(ROOT / path for path in (
            'src/campaign/native_campaign_map_participant_identities_tu15.hpp',
            'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
            'tools/validate_native_campaign_ai_save_timer_tu15.py',
            'tools/validate_native_campaign_save_pending_tu15.py')))
    pins = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    assert digest(NEW_DEFAULT) == NEW_PIN
    reference(Xbe(NEW_DEFAULT), scratch)
    rows, empty, unassigned, assigned, published = comparison_rows(scratch)
    data, driver = scratch / 'assigned-control.json', scratch / 'assigned-control.cpp'
    data.write_text(json.dumps(rows))
    driver.write_text(DRIVER)
    results = {}
    for label, compiler, options in (('gcc', 'g++', ['-O2']), ('clang', 'clang++', ['-O2']),
            ('sanitizers', 'g++', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie'])):
        executable = scratch / f'assigned-control-{label}'
        run([compiler, '-std=c++20', *options, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, '-o', executable])
        results[label] = run([executable, data])
        print(results[label], flush=True)
    assert pins == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN, original_owner_sha256=local.PIN,
        original_caller=hex(local.TAIL_SITE), original_return=hex(local.RETURN),
        empty_roster_returns=empty, unassigned_control_returns=unassigned, assigned_control_returns=assigned,
        assigned_control_publications=published, explicit_nonmutating_declines=6,
        ordered_stores=sum(len(row['stores']) for row in rows), source_hashes=pins, native_results=results,
        owned_scratch=str(scratch), retained_large_artifacts=[], world_source_edited=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
