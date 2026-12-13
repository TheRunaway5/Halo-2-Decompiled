#!/usr/bin/env python3
"""Compare the native decoded-conversion tail against original CRT execution."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import struct
import subprocess

from generate_physics_live_support_tu15 import complete_body
from native_frame_misc_replacements import body, digest
from oracle_sandbox_first_person_hardware_tu15 import execute
from oracle_smg_firing_1_1 import Xbe, _Code
from validate_native_crt_formatter_output import COUNTS, ENTRIES, PARSER_SOURCE_PIN, PROVIDER
from validate_native_tu15_crt_divide import ABI_KEYS, PROFILES, RETURN, fixture


DRIVER = 'tests/native_tu15_crt_formatter_output_tests.cpp'
HEADER = 'src/physics/runtime/native_tu15_crt_parser_emission.hpp'
ENTRY, CLEANUP, RESUME = 0x32d8a8, 0x32d997, 0x32d9aa
STREAM, BUFFER, INPUT, FRAME = 0x61301000, 0x61302000, 0x61304000, 0x6120d000
SLICE_PINS = {
    'tu15': '88223fde052f240e75f993b3faf664c66729a0870ba28e82a2ee6a2044edeba2',
    'mappack11': '88d417763bd8f3bcff8564c272b78973e27c18a3a3a18d524bb5e40d977aaecb',
}
CHILDREN = {0x32d1fd, 0x32d221, 0x3305b9, 0x32ed91}


def word(value):
    return struct.pack('<I', value & 0xffffffff)


def row(index, delta, spec):
    name, format_flags, width, length, head, wide, capacity, stream_flags = spec
    case = fixture(index, ENTRY-delta, 0, 0)
    sp = FRAME-0x25c
    case['entry_abi']['gp'][4:6] = [sp, FRAME]
    case['entry_abi']['gp'][6] = 0
    fs = case['entry_abi']['fs_base']
    stack = bytearray(0x500)
    origin = FRAME-0x400

    def set_word(offset, value):
        at = FRAME-origin+offset
        stack[at:at+4] = word(value)

    for slot, val in ((8, STREAM), (4, RETURN), (-4, format_flags), (-0xc, INPUT), (-0x10, length),
                      (-0x14, 0), (-0x1c, len(head)), (-0x20, width), (-0x24, bool(wide)),
                      (-0x28, BUFFER if name.startswith('release') else 0), (-0x30, int(name == 'suppressed'))):
        set_word(slot, val)
    stack[0x400-0x18:0x400-0x18+len(head)] = head
    if stream_flags & 0x40 and name == 'count-only':
        position = base = 0
    else:
        position = base = BUFFER
    state = b''.join(word(v) for v in (position, capacity, base, stream_flags, 7, 0, 0, 0))
    payload = (wide if wide else b'Ab\x80 xyz') + bytes(8)
    mode = 0x573720 if not delta else 0x56b800
    case.update(name=name, exit_entry=RESUME-delta, initial_banks=[
        dict(address=origin,hex=stack.hex()), dict(address=STREAM,hex=state.hex()),
        dict(address=BUFFER,hex=bytes(64).hex()), dict(address=INPUT,hex=payload.hex()),
        dict(address=mode,hex=word(0).hex()), dict(address=fs,hex=word(0x81928394).hex()),
    ])
    if name == 'wide-invalid':
        case['exit_entry'] = 0x32f1e5-delta
    if name == 'release-direct':
        case.update(entry=CLEANUP-delta, exit_entry=0x2db419-(0x3ab0 if delta else 0))
    if name == 'release-after-output':
        case['exit_entry'] = 0x32ed91-delta
    return case


def verify(label, binary, directory):
    directory.mkdir()
    path, pin, delta, _ = PROFILES[label]
    assert sha256(path.read_bytes()).hexdigest() == pin
    image = '1.1' if delta else '1.5'
    code = _Code(Xbe(path), '.text')
    authenticated = body(PROVIDER.read_text(), '32d258', complete_cfg=True)
    assert digest(authenticated) == PARSER_SOURCE_PIN
    addresses = {int(value,16) for value in re.findall(r'instruction\(0x([0-9a-f]+)u\)', authenticated[0])}
    own = {value-delta for value in addresses if ENTRY <= value < RESUME}
    listing = ''.join(f'{p:08x} {code.at(p).bytes.hex()} {code.at(p).mnemonic} {code.at(p).op_str}\n' for p in sorted(own))
    assert len(own) == 92 and sha256(listing.encode()).hexdigest() == SLICE_PINS[label]
    sites = set(own)
    # Keep each child body from reaching beyond its separate ownership scope.
    from oracle_smg_firing_1_1 import _trace
    roots = {value-delta for value in (*ENTRIES, 0x3305b9, 0x32ed91, 0x32a6e4, 0x32a71f)}
    for root, count in zip(ENTRIES, COUNTS, strict=True):
        child = _trace(code, root-delta, roots).code
        assert len(child) == count
        sites.update(child)
    for root in (0x3305b9, 0x32ed91, 0x32a6e4):
        sites.update(complete_body(code, root-delta).code)

    def hardware(rows, name):
        selected = dict(address_map={}, entries={f'{r["entry"]:x}':r['entry'] for r in rows},
                        instruction_map={f'{p:x}':p for p in sorted(sites)})
        return execute(dict(image=image, cases=rows), selected, directory/name)

    specs = [
        ('plain',0,3,3,b'',b'',20,0x42), ('before-space',0,8,3,b'',b'',20,0x42),
        ('after-space',4,8,3,b'',b'',20,0x42), ('zero-fill',8,8,3,b'0x',b'',20,0x42),
        ('zero-and-left',12,8,3,b'0X',b'',20,0x42), ('sign-minus',0x143,8,3,b'',b'',20,0x42),
        ('sign-plus',0x43,8,3,b'',b'',20,0x42), ('sign-space',0x42,8,3,b'',b'',20,0x42),
        ('signed-no-sign',0x40,0,0,b'',b'',20,0x42), ('signed-wide-zero',0x40,0,0,b'',b'A\0',20,0x42),
        ('count-only',0,3,3,b'',b'',20,0x42), ('exact-fill',0,3,3,b'',b'',3,0x42),
        ('short-output',0,3,3,b'',b'',2,0x42), ('none-output',4,8,3,b'',b'',0,0x42),
        ('wide-one',4,4,1,b'',b'\xfe\0',20,0x42), ('wide-repeat',0,3,3,b'',b'A\0\xfe\0B\0',20,0x42),
        ('wide-invalid',0,2,2,b'',b'A\0\x00\x01',20,0x42), ('suppressed',0,8,3,b'',b'',20,0x42),
        ('release-direct',0,8,3,b'',b'',20,0x42), ('release-after-output',0,3,3,b'',b'',20,0x42),
    ]
    requests = [row(index, delta, spec) for index,spec in enumerate(specs)]
    full = hardware(requests, 'segments')
    prefix_requests = {}
    for request, result in zip(requests, full['cases'], strict=True):
        for pc in result['instructions']:
            if pc in own and pc not in prefix_requests:
                prefix_requests[pc] = dict(request, id=100+len(prefix_requests), exit_entry=pc)
    unused = {0x32d9a5-delta, 0x32d9a9-delta}
    assert set(prefix_requests) == own-unused, sorted(hex(p+delta) for p in own-prefix_requests.keys())
    prefixes = hardware(list(prefix_requests.values()), 'prefixes')

    # Get allocation cleanup after a real free return with a null read. An
    # instruction observer changes the allocation word to zero after its
    # nonzero comparison. Resume hardware at the parser PUSH with that change.
    request = requests[-2]
    push_site = 0x32d99d-delta
    before, = hardware([dict(request, exit_entry=push_site)], 'before-release-mutation')['cases']
    changed_banks = []
    for bank in before['final_banks']:
        raw = bytearray.fromhex(bank['hex'])
        offset = FRAME-0x28-bank['address']
        if 0 <= offset < len(raw):
            raw[offset:offset+4] = word(0)
        changed_banks.append(dict(bank, hex=raw.hex()))
    replay = dict(request, id=250, entry=push_site, exit_entry=RESUME-delta,
                  entry_abi=dict(before['exit'],fs_base=request['entry_abi']['fs_base']), initial_banks=changed_banks)
    sites.update(complete_body(code,0x32a71f-delta).code)
    resumed, = hardware([replay],'null-release-returns')['cases']
    for key in ('instructions','writes'):
        resumed[key] = before[key]+resumed[key]
    mutation = dict(request, id=250, exit_entry=RESUME-delta,
                    mutation=dict(site=push_site,gp=[],words=[[FRAME-0x28,0]]))

    invalid = dict(requests[0],id=999,entry=0x32d8ac-delta,invalid_parser_entry=True)
    capture = [*full['cases'], *prefixes['cases'], resumed, dict(invalid,exit=invalid['entry_abi'],
               instructions=[],writes=[],final_banks=invalid['initial_banks'])]
    path = directory/'inputs.json'
    path.write_text(json.dumps([*requests,*prefix_requests.values(),mutation,invalid],separators=(',', ':')))
    found = json.loads(subprocess.check_output([binary,label,path],timeout=180))
    for expected, (raw,literal) in zip(capture,found,strict=True):
        tag = label,expected['id'],hex(expected['exit_entry'])
        assert raw == literal, tag
        for key in ABI_KEYS:
            assert raw[key] == expected['exit'][key], (tag,key,raw[key],expected['exit'][key])
        for key in ('instructions','writes','final_banks'):
            assert raw[key] == expected[key], (tag,key)
        calls = []
        for pc in expected['instructions']:
            inst = code.at(pc)
            if pc in own and inst.mnemonic == 'call':
                target = int(inst.op_str,16)
                assert target+delta in CHILDREN
                calls.append([pc+inst.size,target])
        assert raw['parser_calls'] == calls, (tag,'calls',raw['parser_calls'],calls)
    return dict(image_sha256=pin, original_slice_listing_sha256=SLICE_PINS[label], original_sites=len(own),
                original_sites_exercised=len(own & {pc for case in capture for pc in case['instructions']}),
                original_return_to_parser=sum(c['exit_entry']==RESUME-delta for c in full['cases'])+1,
                original_native_child_boundaries=sum(c['exit_entry']!=RESUME-delta for c in full['cases']),
                before_instruction_prefixes=len(prefix_requests), callback_directed_release_returns=1,
                rejected_mid_instruction_entries=1, comparisons_both_callback_modes=2*len(found),
                original_instruction_patches=full['original_instruction_patches'], backend=full['oracle_backend'])


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',default='clang++')
    p.add_argument('--sanitizers',action='store_true')
    p.add_argument('--report',type=Path,required=True)
    args = p.parse_args()
    if 'HALO2_TEST_SCRATCH' not in os.environ:
        p.error('Run through tools/run_test.py')
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    binary = scratch/'crt-parser-emission'
    command = [args.compiler,'-std=c++20','-O2','-fno-fast-math','-Isrc','-Iinclude','-Itests',
               '-DHALO2_TEST_CRT_PARSER_EMISSION','-DHALO2_TEST_NATIVE_FORMATTER_FLUSH',DRIVER,'-o',str(binary)]
    if args.sanitizers:
        command.extend(('-fsanitize=address,undefined','-fno-sanitize-recover=all','-fno-omit-frame-pointer'))
    sources = (DRIVER, HEADER, __file__, PROVIDER, 'src/physics/runtime/native_tu15_crt_formatter_output.hpp',
               'src/physics/runtime/native_tu15_crt_formatter_flush.hpp',
               'src/physics/runtime/native_tu15_crt_exit.hpp', 'src/physics/runtime/native_tu15_crt_character_conversion.hpp',
               'include/halo2/detail/native_process_startup.hpp', 'src/physics/runtime/native_crt_stack_store.hpp',
               'tools/oracle_sandbox_first_person_hardware_tu15.py')
    report = dict(passed=False,owned_scratch=str(scratch),retained_large_artifacts=[],compile_command=command,
                  source_sha256={str(p):sha256(Path(p).read_bytes()).hexdigest() for p in sources})
    args.report.parent.mkdir(parents=True,exist_ok=True)
    try:
        subprocess.run(command,check=True,timeout=240)
        with ThreadPoolExecutor(2) as pool:
            jobs = {label:pool.submit(verify,label,binary,scratch/label) for label in PROFILES}
            report['images'] = {label:job.result() for label,job in jobs.items()}
        report['passed'] = True
    except BaseException as error:
        report['error'] = repr(error)
        raise
    finally:
        args.report.write_text(json.dumps(report,indent=2,sort_keys=True)+'\n')


if __name__ == '__main__':
    main()
