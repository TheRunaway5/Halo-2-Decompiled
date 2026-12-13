#!/usr/bin/env python3
"""Compare the virtual allocation wrapper against unchanged TU1.5 i386."""

import argparse
from hashlib import sha256
import json
import os
from pathlib import Path
import random
import struct

from generate_physics_live_support_tu15 import complete_body
from oracle_smg_firing_1_1 import Xbe, _Code
from validate_native_crt_bounded_utf16 import hardware_with_input_controls, replace_once
from validate_native_stack_probe_observed_tu15 import DRIVER, compare, run
from validate_native_tu15_crt_divide import PROFILES, RETURN, fixture


HEADER = 'src/rendering/renderer/native_tu15_virtual_alloc_observed.hpp'
ENTRY, IMPORT, IMPORT_TARGET = 0x33b3ac, 0x41b6d4, 0x30012000
LAST_STATUS, ALLOC_RETURN, ERROR_RETURN = 0x2dbc84, 0x33b3c5, 0x33b3d4
LISTING = '1df2c0df0b859e695b53582b239a40fbe12ac66c78c51d553f39a28bb29d9db6'
GUARD = 0x61501000


def word(value):
    return struct.pack('<I', value)


def make_row(index, status):
    case = fixture(index, ENTRY, 0, 0)
    rng = random.Random(ENTRY + index)
    sp = case['entry_abi']['gp'][4]
    case['initial_banks'] = [
        dict(address=sp-0x80, hex=(rng.randbytes(0x80) + word(RETURN)
             + b''.join(map(word, (0, 0x1011+index, 0x101000, 4))) + rng.randbytes(0x60)).hex()),
        dict(address=IMPORT, hex=word(IMPORT_TARGET).hex()),
    ]
    case['allocate'] = dict(eax=status, ecx=rng.getrandbits(32), edx=rng.getrandbits(32),
                            flags=0x201, base=0x75000000+index*0x1000, size=0x2000)
    case['status'] = dict(eax=8, ecx=rng.getrandbits(32), edx=8, flags=0x246)
    return case


def resume(request, result, target, continuation, reply):
    saved = dict(result['exit'], gp=list(result['exit']['gp']), fs_base=request['entry_abi']['fs_base'])
    sp = saved['gp'][4]
    bank, imp = result['final_banks']
    storage = bytearray.fromhex(bank['hex'])
    offset = bank['address']

    def read(address):
        return struct.unpack_from('<I', storage, address-offset)[0]

    assert read(sp) == continuation
    writes = []
    if target == IMPORT_TARGET:
        assert read(sp+8) == 0 and read(sp+16) == 0x101000 and read(sp+20) == 4
        for address, value in ((read(sp+4), reply['base']), (read(sp+12), reply['size'])):
            prior = storage[address-offset:address-offset+4].hex()
            storage[address-offset:address-offset+4] = word(value)
            writes.append(dict(instruction=target, address=address, before=prior, written=word(value).hex()))
    else:
        assert read(sp+4) == request['allocate']['eax']
    saved['gp'][:3] = [reply['eax'], reply['ecx'], reply['edx']]
    saved['gp'][4] += 24 if target == IMPORT_TARGET else 8
    saved['eflags'] = (saved['eflags'] & ~0x8d5) | (reply['flags'] & 0x8d5)
    return dict(request, entry=continuation, entry_abi=saved,
                initial_banks=[dict(bank, hex=storage.hex()), imp]), writes


def reference(cases, execute, sites, scratch, name):
    def hardware(rows, part):
        if not rows:
            return []
        paired = dict(address_map={}, entries={f'{r["entry"]:x}': r['entry'] for r in rows},
                      instruction_map={f'{pc:x}': pc for pc in sites})
        result = execute(dict(image='1.5', cases=rows), paired, scratch / f'{name}-{part}')
        assert not result['original_instruction_patches']
        return result['cases']

    order = {pc: i for i, pc in enumerate(sites)}
    index = {row['id']: row for row in cases}
    first = []
    for case in cases:
        stop = case['exit_entry']
        if stop in order and order[stop] <= order[0x33b3bf]:
            first.append(case)
        else:
            first.append(dict(case, exit_entry=IMPORT_TARGET))
    combined = {result['id']: result for result in hardware(first, 'entry')}
    second = []
    for identity, result in combined.items():
        request = index[identity]
        if result['exit_entry'] != IMPORT_TARGET or request['exit_entry'] == IMPORT_TARGET:
            continue
        frame, writes = resume(request, result, IMPORT_TARGET, ALLOC_RETURN, request['allocate'])
        result['instructions'].append(IMPORT_TARGET)
        result['writes'].extend(writes)
        failure = request['allocate']['eax'] & 0x80000000
        stop = request['exit_entry']
        if failure and (stop == RETURN or stop == LAST_STATUS or order[stop] > order[0x33b3cf]):
            stop = LAST_STATUS
        second.append(dict(frame, exit_entry=stop))

    def append(result):
        original = combined[result['id']]
        original['instructions'].extend(result['instructions'])
        original['writes'].extend(result['writes'])
        for key in ('exit', 'exit_entry', 'final_banks', 'observed_read_fault'):
            if key in result:
                original[key] = result[key]
        return original

    third = []
    for result in hardware(second, 'status'):
        original = append(result)
        request = index[result['id']]
        if result['exit_entry'] != LAST_STATUS or request['exit_entry'] == LAST_STATUS:
            continue
        frame, _ = resume(request, original, LAST_STATUS, ERROR_RETURN, request['status'])
        original['instructions'].append(LAST_STATUS)
        third.append(frame)
    for result in hardware(third, 'error'):
        append(result)
    assert all(combined[row['id']]['exit_entry'] == row['exit_entry'] for row in cases)
    return [combined[row['id']] for row in cases]


def tracer_diagnostics(source, script):
    # PUSH [mem] can fault on its read after the observer has staged a valid
    # stack-slot preimage. Discard the pending write only after the real fault.
    return replace_once(source, 'check(allow_read_fault&&stores.empty(),"Unexpected original hardware fault");',
                        'if(!allow_read_fault) throw std::runtime_error('
                        '"Unexpected original hardware fault in case " + std::to_string(id)'
                        ' + " at decimal PC " + std::to_string(old)'
                        ' + " stack " + std::to_string(r.rsp));'), script


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', default='g++')
    parser.add_argument('--sanitizers', action='store_true')
    parser.add_argument('--report', required=True, type=Path)
    args = parser.parse_args()
    if 'HALO2_TEST_SCRATCH' not in os.environ:
        parser.error('Run through tools/run_test.py')
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    report = dict(passed=False, owned_scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    try:
        image_path, pin, *_ = PROFILES['tu15']
        assert sha256(image_path.read_bytes()).hexdigest() == pin
        code = _Code(Xbe(image_path), '.text')
        sites = sorted(complete_body(code, ENTRY).code)
        listing = ''.join(f'{i.address:08x} {i.bytes.hex()} {i.mnemonic} {i.op_str}\n'
                          for i in (code.at(pc) for pc in sites))
        assert len(sites) == 19 and sha256(listing.encode()).hexdigest() == LISTING
        execute, tracer_hash = hardware_with_input_controls(scratch, customize=tracer_diagnostics)
        returns = [make_row(i, status) for i, status in enumerate(
            (0, 1, 0x102, 0x7fffffff, 0x80000000, 0x80000005, 0xc0000017, 0xffffffff)*4)]
        originals = reference(returns, execute, sites, scratch, 'returns')
        prefixes = {}
        for row, observed in zip(returns, originals, strict=True):
            for pc in observed['instructions']:
                if pc not in prefixes:
                    prefixes[pc] = dict(row, id=100+len(prefixes), exit_entry=pc)
        assert set(prefixes) == {*sites, IMPORT_TARGET, LAST_STATUS}
        mutations = [
            dict(make_row(200, 0), mutation=dict(site=0x33b3b8, gp=[[0, 0x612007c0]])),
            dict(make_row(201, 0), mutation=dict(site=0x33b3c9, gp=[[5, 0x612007c0]])),
        ]
        # The first mutation moves the size pointer to a different backed stack word.
        faults = []
        for pc, reg, value, write in ((0x33b3ac, 4, GUARD+4, True),
                                      (0x33b3af, 5, GUARD-0x14, False),
                                      (0x33b3be, 4, GUARD+4, True)):
            faults.append(dict(make_row(300+len(faults), 0), exit_entry=pc,
                fault=dict(instruction=pc, address=GUARD, width=4, write=write),
                mutation=dict(site=pc, gp=[[reg, value]]), **{('blocked_write' if write else 'blocked_read'):GUARD}))
        requests = [*returns, *prefixes.values(), *mutations, *faults]
        expected = originals + reference([*prefixes.values(), *mutations, *faults], execute, sites, scratch, 'prefix')
        packet_file = scratch / 'cases.json'
        packet_file.write_text(json.dumps(requests, separators=(',', ':')))
        binary = scratch / 'allocate'
        command = [args.compiler, '-std=c++20', '-O2', '-fno-fast-math', '-Isrc', '-Iinclude',
                   '-Itests', '-DHALO2_TEST_VIRTUAL_ALLOC_OBSERVED', DRIVER, '-o', binary]
        if args.sanitizers:
            command.extend(('-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer'))
        run(command)
        native = json.loads(run([binary, 'tu15', 'virtual-alloc-observed', packet_file]))
        for packet, original, pair in zip(requests, expected, native, strict=True):
            assert pair[0] == pair[1], packet['id']
            observed = pair[0]
            compare(observed, original, 'full', packet['id'])
            assert observed['instructions'] == original['instructions'], packet['id']
            assert ('observed_read_fault' in original) == ('fault' in packet), packet['id']
        report.update(passed=True, image_sha256=pin, listing_sha256=LISTING, trampoline_hash=tracer_hash,
                      cases=len(requests), comparisons=2*len(requests), complete_returns=len(returns),
                      before_instruction_and_child_prefixes=len(prefixes), observer_mutations=len(mutations),
                      physical_faults=len(faults), original_instruction_patches=[],
                      declared_child_replies=['NtAllocateVirtualMemory', 'SetLastNTStatus'],
                      sources_sha256={p:sha256(Path(p).read_bytes()).hexdigest() for p in (HEADER, DRIVER, __file__)})
    except BaseException as error:
        report['error'] = repr(error)
        raise
    finally:
        args.report.write_text(json.dumps(report, indent=2)+'\n')


if __name__ == '__main__':
    main()
