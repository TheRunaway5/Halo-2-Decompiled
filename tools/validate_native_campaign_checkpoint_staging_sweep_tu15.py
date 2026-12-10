#!/usr/bin/env python3
"""Compare the complete physical-allocation callback sweep with original i386."""

import argparse
import copy
import json
import os
import struct
from pathlib import Path

import validate_native_campaign_checkpoint_resource_retire_tu15 as retirement
from validate_native_campaign_checkpoint_resource_retire_tu15 import (
    ARENA, BUFFER, CACHE_STATE, COMPLETE, FREE, HEADER, NEW_DEFAULT, NEW_PIN, OBSERVER,
    PAGE_POOL, RECORD_POOL, RELEASE, RESOURCE, ROOT, SCAN, Xbe, _Code, abi, allocation,
    digest, physical, run, words,
)

CALLERS = (0x12f110, 0x1499a3)
HEAD = 0x4f2d2c
SCAN_PIN = 'e2a45e00a102c780309ed5fb998855a6ee64302327fc027d57e531ad43b6ef6d'


def reference(image, scratch):
    metadata = scratch / 'metadata.json'
    layout = json.loads(metadata.read_text())
    code = _Code(image, '.text')
    for caller in CALLERS:
        original = code.at(caller)
        assert original.mnemonic == 'call' and original.operands[0].imm == SCAN and original.size == 5
        layout['sites'].append(dict(instruction=caller, bytes=original.bytes.hex(), operands=[dict(
            base=4, index=-1, scale=1, displacement=0xfffffffc, bytes=4, read=False, write=True)]))
    metadata.write_text(json.dumps(layout))


def cases(before, freed):
    choices = (
        ('ready_exact', 'complete_exact_32', CALLERS[0], None),
        ('ready_short', 'complete_short_4096', CALLERS[1], None),
        ('in_flight_first', 'complete_in_flight_4096', CALLERS[0], None),
        ('in_flight_second', 'complete_in_flight_32', CALLERS[1], None),
        ('associated_release', 'release_associated_4096', CALLERS[0], RESOURCE),
        ('known_foreign_callback', 'complete_in_flight_32', CALLERS[1], RELEASE),
        ('no_callback', 'complete_in_flight_32', CALLERS[0], None),
        ('empty_after_original_free', 'complete_exact_32', CALLERS[1], None),
    )
    inputs = {row['name']: row for row in before}
    rows = []
    for id_, (name, source, caller, residual) in enumerate(choices):
        row = copy.deepcopy(inputs[source])
        row.update(id=id_, name=name, entry=caller, gameplay_entry=SCAN,
            return_pc=residual or caller + 5, caller=caller, residual=residual or 0)
        if name == 'empty_after_original_free':
            row['banks'] = [dict(bank, before=bank['after']) for bank in freed['banks']]
            row['use_host_protection'] = False
        if name in ('known_foreign_callback', 'no_callback'):
            arena = next(bank for bank in row['banks'] if bank['address'] == ARENA)
            authored = bytearray.fromhex(arena['before'])
            struct.pack_into('<I', authored, HEADER - ARENA + 0x14, RELEASE if residual else 0)
            arena['before'] = authored.hex()
        rows.append(row)
    return rows


def comparisons(scratch, rows):
    entries = {row['id']: row for row in physical(scratch, [dict(row, return_pc=SCAN,
        use_host_protection=False) for row in copy.deepcopy(rows)], 'actual-12ef10-entries')}
    expected = physical(scratch, copy.deepcopy(rows), 'actual-12ef10-returns')
    results = []
    for row in expected:
        first = entries[row['id']]
        assert row['completed'] and first['completed'] and row['caller'] in first['executed_sites']
        assert row['host_protections'] == int(row['use_host_protection'])
        end = {bank['address']: bytes.fromhex(bank['after']) for bank in row['banks']}
        expected_callback = row['name'] not in ('empty_after_original_free', 'known_foreign_callback', 'no_callback')
        assert (COMPLETE in row['executed_sites']) == expected_callback
        if row['residual'] == 0:
            assert 0x12ef57 in row['executed_sites']
        if row['name'].startswith('ready_'):
            assert all(pc in row['executed_sites'] for pc in (FREE, 0x21bb82, 0x12ef31, 0x12ef4b))
            assert end[HEAD][:4] == end[CACHE_STATE][8:12] == bytes(4)
            assert end[PAGE_POOL][0x3c:0x40] == end[RECORD_POOL][0x3c:0x40] == bytes(4)
        if row['name'].startswith('in_flight') or row['name'] == 'no_callback':
            assert 0x12ef4f in row['executed_sites'] and FREE not in row['executed_sites']
            assert end[HEAD][:4] == words(HEADER) and end[CACHE_STATE][8:12] == words(BUFFER)
        starts = {bank['address']: bank['after'] for bank in first['banks']}
        results.append(dict(name=row['name'], before=abi(first), after=abi(row), owner=SCAN,
            expected_handoff=row['residual'], size=row['size'], protection=row['use_host_protection'],
            stores=row['writes'][len(first['writes']):],
            banks=[dict(bank, before=starts[bank['address']]) for bank in row['banks']]))
    return results


def driver():
    previous = retirement.DRIVER
    begin = previous.index('            if (row.at("owner") == 0x21bb90u)')
    end = previous.index('\n        } catch (const Child &child)', begin)
    previous = previous[:begin] + '''            native_campaign_checkpoint_staging_sweep_tu15(
                memory,state,*state.floating_point,services,observe);''' + previous[end:]
    release = '(call.target == 0x2dbf74u && call.instruction == 0x21bba9u && !call.tail)'
    assert previous.count(release) == 1
    previous = previous.replace(release, '(call.target == 0x21bb90u && call.instruction == 0x12ef2fu && !call.tail)')
    return previous.replace('native_campaign_checkpoint_staging_release_tu15.hpp',
        'native_campaign_checkpoint_staging_sweep_tu15.hpp').replace('resource retirement comparisons', 'callback sweep comparisons')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    assert digest(NEW_DEFAULT) == NEW_PIN
    image = Xbe(NEW_DEFAULT)
    source = ROOT / 'src/campaign/ai/native_campaign_checkpoint_staging_sweep_tu15.cpp'
    release = ROOT / 'src/campaign/ai/native_campaign_checkpoint_staging_release_tu15.cpp'
    host = tuple(ROOT / name for name in ('src/runtime/source_runtime_memory.cpp',
        'src/runtime/source_runtime_host_physical_memory.cpp', 'src/runtime/source_runtime_snapshot_bytes.cpp',
        'src/assets/cache_file_snapshot.cpp'))
    proof = (source, release, OBSERVER, Path(__file__).resolve(), *host,
        ROOT / 'include/halo2/native_campaign_checkpoint_staging_sweep_tu15.hpp',
        ROOT / 'include/halo2/native_campaign_checkpoint_staging_release_tu15.hpp',
        ROOT / 'src/campaign/ai/native_campaign_checkpoint_resource_retire_tu15.hpp',
        ROOT / 'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
        ROOT / 'src/platform/native_tu15_physical_protection_abi.hpp',
        ROOT / 'src/physics/runtime/native_tu15_page_retire_abi.hpp',
        ROOT / 'src/physics/runtime/native_tu15_datum_delete_abi.hpp',
        ROOT / 'include/halo2/native_tu15_page_retire_kernel.hpp',
        ROOT / 'include/halo2/native_tu15_datum_delete_kernel.hpp',
        ROOT / 'tools/validate_native_campaign_checkpoint_resource_retire_tu15.py',
        ROOT / 'tools/validate_native_campaign_checkpoint_allocate_tu15.py',
        ROOT / 'tools/validate_native_campaign_save_pending_tu15.py',
        ROOT / 'tools/validate_native_campaign_checkpoint_copy_tu15.py',
        ROOT / 'tools/validate_native_campaign_ai_save_timer_tu15.py')
    hashes = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    pins = allocation.reference(image, scratch)
    allocated = retirement.original_allocations(scratch)
    retirement.retirement_reference(image, scratch, pins)
    assert pins[hex(SCAN)] == SCAN_PIN
    reference(image, scratch)
    initial = retirement.cases(allocated)
    freed, = physical(scratch, [copy.deepcopy(next(row for row in initial if row['name'] == 'complete_exact_32'))],
        'staging-buffer-released-by-original')
    assert freed['completed'] and FREE in freed['executed_sites']
    rows = comparisons(scratch, cases(initial, freed))
    fixture, source_driver = scratch / 'sweep.json', scratch / 'sweep.cpp'
    fixture.write_text(json.dumps(rows))
    source_driver.write_text(driver())
    results = {}
    for label, compiler, options in (('gcc', 'g++', ['-O2']), ('clang', 'clang++', ['-O2']),
            ('sanitizers', 'g++', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie'])):
        executable = scratch / f'sweep-{label}'
        run([compiler, '-std=c++20', *options, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', source_driver, source, release, *host, '-o', executable])
        results[label] = run([executable, fixture])
        print(results[label], flush=True)
    assert hashes == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN, original_owners=pins,
        genuine_callers=[hex(pc) for pc in CALLERS], full_returns=[row['name'] for row in rows if not row['expected_handoff']],
        genuine_free_returns=[row['name'] for row in rows if row['name'].startswith('ready_')],
        residuals=[dict(case=row['name'], entry=hex(row['expected_handoff'])) for row in rows if row['expected_handoff']],
        ordered_stores=sum(len(row['stores']) for row in rows), native_results=results, source_hashes=hashes,
        production_binding=False, owned_scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
