#!/usr/bin/env python3
"""Compare wide formatter character and counted-text continuations on i386."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import struct

from native_frame_misc_replacements import body, digest
from oracle_smg_firing_1_1 import ROOT, Xbe, _Code
from validate_native_crt_bounded_utf16 import compare, hardware_with_input_controls, replace_once, word
from validate_native_crt_bounded_wide_formatter import PROVIDER, SOURCE_PINS
from validate_native_crt_descriptor_mode import PROFILES, fixture, sha
from validate_native_crt_formatter_output import DRIVER
from validate_native_crt_parser_emission_binding import run


HEADER = ROOT / 'src/physics/runtime/native_tu15_crt_wide_parser_text.hpp'
CHARACTER, SCRATCH, COUNTED, SAVE = 0x32DEBC, 0x32DEC3, 0x32DED4, 0x32E1A4
EMIT, SUBTRACT = 0x32E1A7, 0x32DFDE
PINS = {
    'tu15': '65b5dc5584247f7a7e7d46d07766333a1903125359b183fb6038b51300a59437',
    'mappack11': '34f967987552908140c0e6631ba5ec12ead493533112a9adeed51411138c45b5',
}


def fixtures(profile, image):
    delta = profile[2]
    frame, args, descriptor, text = 0x61218000, 0x61310000, 0x61310100, 0x61310300
    null_text = 0x41BDB4 if delta else 0x41F824
    guard = 0x61501000
    rows = []

    def add(entry, *, wide=False, count=5, present=True, data=True, value=0x8204A9,
            mutation=None, fault=None):
        row = fixture(profile, len(rows), 0, 0, True)
        row.update(entry=entry - delta, parser_text_finalize=True)
        row['exit_entry'] = (SUBTRACT if entry == COUNTED and not (present and data) else EMIT) - delta
        row['entry_abi']['gp'][0] = value
        row['entry_abi']['gp'][4:6] = [frame - 0x460, frame]
        stack = bytearray(0x640)
        stack[0x610:0x614] = word(args)
        stack[0x5fc:0x600] = word(0x800 if wide else 0)
        stack[0x5e4:0x5e8] = word(17)
        row['initial_banks'] = [dict(address=address, hex=raw.hex()) for address, raw in (
            (frame - 0x600, stack), (args, word(descriptor if present else 0)),
            (descriptor, struct.pack('<HHI', count & 0xffff, 0x1234, text if data else 0)),
            (text, b'hello\0'), (null_text, image.read(null_text, 22)))]
        if mutation is not None:
            site, gp, words = mutation
            row['mutation'] = dict(site=site - delta, gp=gp, words=words)
        if fault is not None:
            site, width, write = fault
            row.update(exit_entry=site - delta, fault=dict(instruction=site - delta, address=guard,
                                                          width=width, write=write))
        rows.append(row)

    for entry in (CHARACTER, SCRATCH, SAVE):
        for value in (0, 0xa9, 0x8000, 0xffff, 0x82345678):
            add(entry, value=value)
    for wide in (False, True):
        for count in (0, 1, 2, 5, -1, -2, -5, 32767, -32768):
            add(COUNTED, wide=wide, count=count)
        add(COUNTED, wide=wide, present=False)
        add(COUNTED, wide=wide, data=False)
    add(COUNTED, mutation=(0x32DEE9, [], [[frame-4, 0x800], [descriptor, 0xfffb]]))
    for entry, site, reg, value, width, write in (
        (CHARACTER, CHARACTER, 5, guard+0x454, 2, True),
        (COUNTED, 0x32DEE2, 0, guard-4, 4, False),
        (COUNTED, 0x32DEED, 0, guard, 2, False),
        (COUNTED, 0x32DF1A, 0, guard, 1, False),
        (SAVE, SAVE, 5, guard+0x10, 4, True),
    ):
        add(entry, present=(site != 0x32DF1A), mutation=(site, [[reg, value]], []), fault=(site, width, write))
    return rows


def verify(label, scratch, binary, canonical_sites, execute):
    profile = PROFILES[label]
    path, pin, delta = profile[:3]
    assert sha(path) == pin
    image = Xbe(path)
    code = _Code(image, '.text')
    sites = {site - delta for site in canonical_sites}
    listing = ''.join(f'{site:08x} {code.at(site).bytes.hex()} {code.at(site).mnemonic} {code.at(site).op_str}\n'
                      for site in sorted(sites))
    assert sha256(listing.encode()).hexdigest() == PINS[label]
    selected = dict(address_map={}, entries={f'{site-delta:x}': site-delta for site in (CHARACTER,SCRATCH,COUNTED,SAVE)},
                    instruction_map={f'{site:x}': site for site in sites})
    rows = fixtures(profile, image)
    image_name = '1.1' if delta else '1.5'
    full = execute(dict(image=image_name, cases=rows), selected, scratch / 'continuations')
    prefixes = {}
    for row, output in zip(rows, full['cases'], strict=True):
        if 'fault' in row:
            continue
        for site in output['instructions']:
            prefixes.setdefault(site, dict(row, exit_entry=site, id=len(rows) + len(prefixes)))
    assert set(prefixes) == sites, sorted(sites - set(prefixes))
    stopped = execute(dict(image=image_name, cases=list(prefixes.values())), selected, scratch / 'prefixes')
    requests = scratch / 'comparison.json'
    requests.write_text(json.dumps(rows + list(prefixes.values()), separators=(',', ':')))
    corpus = full['cases'] + stopped['cases']
    comparison = compare(binary, label, requests, corpus)
    return dict(image_sha256=pin, listing_sha256=PINS[label], sites=len(sites), prefixes=len(prefixes),
                continuations=sum('fault' not in row for row in rows), faults=sum('fault' in row for row in rows),
                original_steps=sum(output['single_stepped_original_instructions'] for output in (full,stopped)),
                original_instruction_patches=full['original_instruction_patches'], **comparison)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--compiler', default='g++')
    parser.add_argument('--sanitizers', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve(strict=True)
    sources = (HEADER, DRIVER, PROVIDER, Path(__file__).resolve())
    report = dict(passed=False, owned_scratch=str(scratch), retained_large_artifacts=[],
                  inputs={str(path.relative_to(ROOT)): sha(path) for path in sources})
    args.report.parent.mkdir(parents=True, exist_ok=True)
    try:
        parser_body = body(PROVIDER.read_text(), '32db25', complete_cfg=True)
        assert digest(parser_body) == SOURCE_PINS['32db25']
        sites = {int(pc, 16) for pc in re.findall(r'instruction\(0x([0-9a-f]+)u\)', parser_body[0])}
        sites = {pc for pc in sites if CHARACTER <= pc < 0x32DF26 or pc == SAVE}
        assert len(sites) == 33
        source = DRIVER.read_text()
        source = replace_once(source, 'native_tu15_crt_parser_text_finalize.hpp', 'native_tu15_crt_wide_parser_text.hpp')
        source = replace_once(source, 'finalize_parser_text<Literal, Image>(state, entry)',
                              'finalize_wide_parser_text<Literal, Image>(state, entry)')
        driver = scratch / 'wide-text-driver.cpp'
        driver.write_text(source)
        binary = scratch / 'wide-text'
        command = [args.compiler, '-std=c++20', '-O2', '-fno-fast-math', '-Isrc', '-Iinclude', '-Itests',
                   '-DHALO2_TEST_CRT_PARSER_TEXT_FINALIZE', '-DHALO2_TEST_NATIVE_FORMATTER_FLUSH', str(driver), '-o', str(binary)]
        if args.sanitizers:
            command.extend(('-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-fno-sanitize-recover=all'))
        report['compile_command'] = command
        execute, pin = hardware_with_input_controls(scratch)
        report['tracer_sha256'] = pin
        with ThreadPoolExecutor(max_workers=3) as workers:
            compilation = workers.submit(run, command, timeout=210)
            compilation.result()
            reports = {label: workers.submit(verify, label, scratch / label, binary, sites, execute) for label in PROFILES}
            report['images'] = {label: future.result() for label, future in reports.items()}
        assert all(sha(ROOT / path) == digest for path, digest in report['inputs'].items())
        report['passed'] = True
    except BaseException as error:
        report['error'] = repr(error)
        raise
    finally:
        args.report.write_text(json.dumps(report, indent=2, sort_keys=True) + '\n')


if __name__ == '__main__':
    main()
