#!/usr/bin/env python3
"""Compare fixed and mixed VirtualAlloc calls against the two physical original images."""

import argparse
from hashlib import sha256
import json
import os
from pathlib import Path
import subprocess

from generate_physics_live_support_tu15 import complete_body
from oracle_smg_firing_1_1 import Xbe, _Code
from validate_native_crt_bounded_utf16 import hardware_with_input_controls
from validate_native_stack_probe_observed_tu15 import compare
from validate_native_tu15_crt_divide import PROFILES, RETURN
from validate_native_virtual_alloc_wrapper import make_row, resume, word


DRIVER = 'tests/native_legacy_virtual_alloc_wrapper_tests.cpp'
INPUTS = (
    DRIVER, 'src/physics/runtime/native_legacy_virtual_alloc_wrapper.hpp',
    'src/rendering/renderer/native_tu15_virtual_alloc_observed.hpp',
    'tools/native_mappack11_virtual_alloc_replacements.py',
    'tools/native_mappack11_crt_replacements.py', 'tools/native_crt_bounded_bytes_legacy_replacements.py',
    'src/gameplay/units/death_startup_runtime_generated.cpp', 'src/physics/physics_pool_startup_runtime_generated.cpp',
)
LISTINGS = {
    'mappack11': '2d8c91cea36445acc9a8921a86800429120421722bb25ba5cf561af535d04e15',
    'tu15': '1df2c0df0b859e695b53582b239a40fbe12ac66c78c51d553f39a28bb29d9db6',
}
TARGET = 0x30012000
CONVERT_STATUS = 0x30013000


def physical(label, directory, execute, fixed_status=False):
    legacy = label == 'mappack11'
    diff = 0x3B50 if legacy else 0
    path, pin, *_ = PROFILES[label]
    assert sha256(path.read_bytes()).hexdigest() == pin
    code = _Code(Xbe(path), '.text')
    entry = 0x33B3AC-diff
    error = 0x2D81D4 if legacy else 0x2DBC84
    sites = sorted(complete_body(code, entry).code)
    listing = ''.join(f'{pc:08x} {code.at(pc).bytes.hex()} {code.at(pc).mnemonic} {code.at(pc).op_str}\n'
                      for pc in sites)
    assert len(sites) == 19 and sha256(listing.encode()).hexdigest() == LISTINGS[label]
    wrapper_sites = set(sites)
    if fixed_status:
        assert legacy
        converter, tls_status = 0x2D81D4, 0x2D81A6
        sites.extend(sorted(complete_body(code, converter).code))
        sites.extend(sorted(complete_body(code, tls_status).code))
        assert len(set(sites)) == 36

    def oracle(rows, name):
        if not rows:
            return []
        paired = dict(address_map={}, entries={f'{row["entry"]:x}': row['entry'] for row in rows},
                      instruction_map={f'{pc:x}': pc for pc in sites})
        result = execute(dict(image='1.1' if legacy else '1.5', cases=rows), paired, directory/name)
        assert not result['original_instruction_patches']
        return result['cases']

    def trace(rows, name):
        requests = {row['id']: row for row in rows}
        allocation_site, error_site = 0x33B3BF-diff, 0x33B3CF-diff
        first = [dict(row, exit_entry=row['exit_entry'] if entry <= row['exit_entry'] <= allocation_site else TARGET)
                 for row in rows]
        combined = {row['id']: row for row in oracle(first, name + '-entry')}
        queued = []
        for identity, current in combined.items():
            request = requests[identity]
            dest = request['exit_entry']
            if current['exit_entry'] != TARGET or dest == TARGET:
                continue
            frame, writes = resume(request, dict(current, final_banks=current['final_banks'][:2]),
                                   TARGET, 0x33B3C5-diff, request['allocate'])
            frame['initial_banks'].extend(current['final_banks'][2:])
            current['instructions'].append(TARGET)
            current['writes'].extend(writes)
            failure = request['allocate']['eax'] & 0x80000000
            if failure and (dest in (error, RETURN, CONVERT_STATUS) or error_site < dest):
                dest = error
            queued.append(dict(frame, exit_entry=dest))

        def append(row):
            initial = combined[row['id']]
            initial['instructions'].extend(row['instructions'])
            initial['writes'].extend(row['writes'])
            for key in ('exit', 'exit_entry', 'final_banks'):
                initial[key] = row[key]
            return initial

        last = []
        for response in oracle(queued, name + '-allocation'):
            current = append(response)
            request = requests[response['id']]
            if current['exit_entry'] != error:
                continue
            dest = request['exit_entry']
            if fixed_status:
                if dest == error:
                    continue
                state = dict(current['exit'], fs_base=request['entry_abi']['fs_base'])
                last.append(dict(request, entry=error, exit_entry=CONVERT_STATUS, entry_abi=state,
                                 initial_banks=current['final_banks']))
            elif dest != error:
                frame, _ = resume(request, current, error, 0x33B3D4-diff, request['status'])
                current['instructions'].append(error)
                last.append(frame)
        finish_status = []
        for response in oracle(last, name + '-error'):
            current = append(response)
            if not fixed_status:
                continue
            request = requests[response['id']]
            dest = request['exit_entry']
            assert current['exit_entry'] == CONVERT_STATUS
            if dest == CONVERT_STATUS:
                continue
            status = request['status']
            state = dict(current['exit'], gp=list(current['exit']['gp']), fs_base=request['entry_abi']['fs_base'])
            stack_address = state['gp'][4]
            stack = current['final_banks'][0]
            offset = (stack_address-stack['address'])*2
            assert stack['hex'][offset:offset+16] == (word(0x2D81DE)+word(request['allocate']['eax'])).hex()
            state['gp'][:3] = [status['eax'], status['ecx'], status['edx']]
            state['gp'][4] += 8
            state['eflags'] = (state['eflags'] & ~0x8d5) | (status['flags'] & 0x8d5)
            current['instructions'].append(CONVERT_STATUS)
            finish_status.append(dict(request, entry=0x2D81DE, entry_abi=state,
                                      initial_banks=current['final_banks']))
        for response in oracle(finish_status, name + '-status-finish'):
            append(response)
        assert all(combined[row['id']]['exit_entry'] == row['exit_entry'] for row in rows)
        return [combined[row['id']] for row in rows]

    statuses = (0, 1, 0x102, 0x7fffffff, 0x80000000, 0x80000005, 0xc0000017, 0xffffffff)
    returns = []
    for i, status in enumerate(statuses * 3):
        row = dict(make_row(i, status), entry=entry, import_target=TARGET)
        row['initial_banks'][1] = dict(address=0x417C34 if legacy else 0x41B6D4, hex=word(TARGET).hex())
        if fixed_status:
            fs, tls, record = row['entry_abi']['fs_base'], 0x61410000, 0x61411000
            row['convert_status_target'] = CONVERT_STATUS
            row['initial_banks'].extend(dict(address=address, hex=hex_bytes) for address, hex_bytes in (
                (0x417B70, word(CONVERT_STATUS).hex()), (0x487620, word(0).hex()),
                (fs+4, word(tls).hex()), (fs+0x24, '02'), (tls, word(record).hex()),
                (record+8, word(0xabcddcba).hex())))
        returns.append(row)
    originals = trace(returns, 'returns')
    prefixes = {}
    boundaries = {*wrapper_sites, TARGET, error}
    if fixed_status:
        boundaries.add(CONVERT_STATUS)
    for row, original in zip(returns, originals, strict=True):
        for pc in original['instructions']:
            if pc in boundaries:
                prefixes.setdefault(pc, dict(row, id=100+len(prefixes), exit_entry=pc))
    assert set(prefixes) == boundaries
    mutations = []
    for index, (site, offset, value) in enumerate(((0x33B3AF, 16, 4), (0x33B3C9, 4, 0x72123450))):
        row = dict(returns[index], id=200+index)
        address = row['entry_abi']['gp'][4]+offset
        if index == 0:
            # Force the protection argument to be read from the callback's
            # new bytes. The declared child still requires the original 4.
            banks = [dict(bank) for bank in row['initial_banks']]
            raw = bytearray.fromhex(banks[0]['hex'])
            start = address-banks[0]['address']
            raw[start:start+4] = word(0x40)
            banks[0]['hex'] = raw.hex()
            row['initial_banks'] = banks
        row['mutation'] = dict(site=site-diff, words=[[address, value]], gp=[])
        mutations.append(row)
    requests = returns + list(prefixes.values()) + mutations
    expected = originals + trace(list(prefixes.values())+mutations, 'prefix')
    # Canonical stores and dispatch IDs are a pre-existing mixed provider policy.
    # The original physical reference supplies the selected instruction and
    # continuation addresses, stack values and writes before that projection.
    for reference in expected:
        calls = []
        for pc in reference['instructions']:
            if pc == 0x33B3BF-diff:
                calls.append([0x33786F, TARGET, False])
            if pc == 0x33B3CF-diff and not fixed_status:
                calls.append([0x33787F, error, False])
            if pc == 0x2D81D8 and fixed_status:
                calls.append([pc, CONVERT_STATUS, False])
        reference['calls'] = calls
        for write in reference['writes']:
            if write['instruction'] in wrapper_sites:
                write['instruction'] -= 0 if legacy else 0x3B50
    return requests, expected, dict(image_sha256=pin, listing_sha256=LISTINGS[label], wrapper_sites=len(wrapper_sites),
                                    complete_returns=len(returns), before_instruction_and_child_prefixes=len(prefixes),
                                    observer_mutations=len(mutations),
                                    genuine_fixed_status_helper_sites=(len(sites)-len(wrapper_sites) if fixed_status else 0))


def verify(label, directory, binary, installed, execute, fixed_status=False):
    directory.mkdir()
    requests, expected, report = physical(label, directory, execute, fixed_status)
    packets = directory/'requests.json'
    packets.write_text(json.dumps(requests))
    executables = ([(provider, executable) for provider, executable in installed if provider == 'fixed']
                   if fixed_status else [('private', binary), *((p, b) for p, b in installed if p == 'pool')])
    results = []
    for provider, executable in executables:
        response = directory/f'{provider}-{len(results)}.json'
        subprocess.run([str(executable), label, provider, str(packets), str(response)],
                       check=True, capture_output=True, text=True, timeout=60)
        for request, actual, reference in zip(requests, json.loads(response.read_text()), expected, strict=True):
            key = (label, provider, request['id'], hex(request['exit_entry']))
            compare(actual, reference, 'full', key)
            assert actual['instructions'] == reference['instructions'] and actual['calls'] == reference['calls'], key
        results.append(dict(provider=provider, comparisons=len(requests)))
    return dict(report, results=results, backend='physical i386 and declared existing platform child boundaries')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', default='g++')
    parser.add_argument('--sanitizers', action='store_true')
    parser.add_argument('--report', required=True, type=Path)
    parser.add_argument('--linked-fixed', action='append', default=[], type=Path)
    parser.add_argument('--linked-pool', action='append', default=[], type=Path)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve(strict=True)
    binary = scratch/'native-legacy-virtual-alloc'
    command = [args.compiler, '-std=c++20', '-O2', '-fno-fast-math', '-Isrc', '-Iinclude', '-Itests',
               DRIVER, '-o', str(binary)]
    if args.sanitizers:
        command += ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
    def pins():
        return {source: sha256(Path(source).read_bytes()).hexdigest() for source in (*INPUTS, __file__)}
    report = dict(passed=False, owned_scratch=str(scratch), retained_large_artifacts=[], command=command,
                  source_sha256=pins(), images={})
    linked = [('fixed', binary) for binary in args.linked_fixed] + [('pool', binary) for binary in args.linked_pool]
    try:
        subprocess.run(command, check=True, capture_output=True, text=True, timeout=120)
        execute, report['hardware_observer_sha256'] = hardware_with_input_controls(scratch)
        for label in PROFILES:
            report['images'][label] = verify(label, scratch/label, binary, linked, execute)
        if args.linked_fixed:
            report['images']['mappack11_fixed'] = verify('mappack11', scratch/'mappack11-fixed',
                                                        binary, linked, execute, fixed_status=True)
        assert pins() == report['source_sha256']
        report['passed'] = True
    except Exception as error:
        report['error'] = repr(error)
        report['stderr'] = (getattr(error, 'stderr', '') or '')[-5000:]
        raise
    finally:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2)+'\n')


if __name__ == '__main__':
    main()
