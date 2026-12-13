#!/usr/bin/env python3
"""Compare the native ASCII case-folding CRT against the original i386 bodies."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import random
import re
import shutil
import struct
import subprocess
import sys

from generate_physics_live_support_tu15 import complete_body
from generated_routine_ownership import function_bodies
from oracle_smg_firing_1_1 import ROOT, Xbe, _Code
from validate_native_crt_bounded_utf16 import hardware_with_input_controls
from validate_native_tu15_crt_wide_compare import DATA, DRIVER, LEFT, PROFILES, RIGHT, STACK_STORE, fixture


ENTRY = 0x32D9E0
HEADER = 'src/physics/runtime/native_crt_ascii_compare.hpp'
PIN = {
    'tu15': '3064be33512f36312507fb11d56c4b3c50b64d2021a37e7683e910e5d0926f85',
    'mappack11': 'd8c08bb012aaef5f5c845c47d920f860d270ef3f1c305c95948091cb965f3137',
}
LOCALE_ENTRY = 0x32A604
AI_FRAME = 'src/campaign/ai/source_ai_frame_tu15_generated.cpp'
CRT_CHARACTER_OWNER = 'src/platform/source_crt_float_tu15_generated.cpp'
LOCALE_PINS = {
    'tu15': ('a31af94fb223f07463b49672d5cebe8b8ae901f903d4acffb15c033f41ae2c24',
             '4b9e74bab56bc4a6b111aa56cf640d93913bc2b03f41cfee904a16ab59af219e',
             '14eb5f7ef2aa094e770f73f78dfaeab43756d71e6420b40b911ff3e2c505f2b2'),
    'mappack11': ('aca85784d9c68ead63b866fa391938207d452e92c25fbc8cc8f7c19ee6fc60bb',
                  '4f90c2b877bb88b0a6af24304822e5fb53ae9d4ec8cdede43609372738e6e769',
                  'ee9083289b22524036079cb563ac4a7d7dd5b764ea7ded81beb4b6cba89af9b0'),
}


def ascii_row(index, entry, left, right, count):
    row = fixture(index, entry, [], [], count)
    bank = bytearray.fromhex(row['initial_banks'][1]['hex'])
    for address, content in ((LEFT, left), (RIGHT, right)):
        bank[address - DATA:address - DATA + len(content) + 1] = content + b'\0'
    row['initial_banks'][1]['hex'] = bank.hex()
    return row


def verify(label, binary, directory, execute):
    directory.mkdir()
    path, pin, delta, _ = PROFILES[label]
    assert sha256(path.read_bytes()).hexdigest() == pin
    code = _Code(Xbe(path), '.text')
    entry = ENTRY - delta
    sites = sorted(complete_body(code, entry).code)
    listing = ''.join(f'{p:08x} {code.at(p).bytes.hex()} {code.at(p).mnemonic} {code.at(p).op_str}\n'
                      for p in sites)
    assert len(sites) == 48 and sha256(listing.encode()).hexdigest() == PIN[label]
    selected = dict(address_map={}, entries={f'{entry:x}': entry}, instruction_map={f'{p:x}': p for p in sites})
    image = '1.5' if label == 'tu15' else '1.1'
    vectors = [(b'', b'', 0), (b'', b'', 1), (b'', b'A', 5), (b'A', b'', 5), (b'A', b'Z', 3),
               (b'Z', b'A', 3), (b'@A[', b'@a[', 5), (b'[`z', b'[`Z', 4), (b'a', b'A', 1),
               (b'\xff', b'\x80', 1), (b'123', b'123', 3), (b'1234', b'123X', 3)]
    rng = random.Random(ENTRY)
    for i in range(140):
        left = bytes(rng.randrange(1, 256) for _ in range(i % 31))
        right = left.swapcase()
        if i % 3:
            right += bytes([rng.randrange(1, 256)])
        if i % 4 == 0 and right:
            at = rng.randrange(len(right))
            right = right[:at] + bytes([rng.randrange(0, 256)]) + right[at + 1:]
        vectors.append((left, right, rng.choice((0xffffffff, len(left), i % 10, len(right) + 1))))
    rows = [ascii_row(i, entry, *vector) for i, vector in enumerate(vectors)]
    original = execute(dict(image=image, cases=rows), selected, directory / 'returns')
    prefixes = {}
    for row, returned in zip(rows, original['cases'], strict=True):
        for site in returned['instructions']:
            if site not in prefixes:
                prefixes[site] = dict(row, id=len(rows) + len(prefixes), exit_entry=site)
    assert set(prefixes) == set(sites), [hex(site) for site in set(sites) - set(prefixes)]
    interrupted = execute(dict(image=image, cases=list(prefixes.values())), selected, directory / 'prefixes')
    directed = []
    for site, register, value, width, write in (
        (0x32D9FC, 6, LEFT + 1, 0, False),
        (0x32DA16, 2, 0x0100, 0, False),
        (0x32DA00, 7, 0x61501000, 1, False),
        (0x32D9E3, 4, 0x61501004, 4, True),
        (0x32DA3F, 5, 0x61501000, 4, False),
    ):
        pc = site - delta
        row = dict(rows[6], id=len(rows) + len(prefixes) + len(directed),
                   mutation=dict(site=pc, gp=[[register, value]]))
        if width:
            address = value - 4 if write else value
            row.update(exit_entry=pc, fault=dict(instruction=pc, address=address, width=width, write=write))
        directed.append(row)
    observed = execute(dict(image=image, cases=directed), selected, directory / 'observer-and-faults')
    requests = directory / 'requests.json'
    requests.write_text(json.dumps([*rows, *prefixes.values(), *directed]))
    output = json.loads(subprocess.check_output([binary, label, requests], timeout=120))
    references = [*original['cases'], *interrupted['cases'], *observed['cases']]
    for expected, (raw, literal) in zip(references, output, strict=True):
        assert raw == literal, (label, expected['id'], 'callback modes')
        assert raw['access_fault'] == expected.get('observed_read_fault'), (label, expected['id'], 'fault')
        for key in ('instructions', 'writes', 'final_banks'):
            assert raw[key] == expected[key], (label, expected['id'], key)
        for key in ('gp', 'eflags', 'mxcsr', 'x87_control_word', 'x87_status', 'x87_tag', 'xmm'):
            assert raw[key] == expected['exit'][key], (label, expected['id'], key, raw[key], expected['exit'][key])
    return dict(image_sha256=pin, listing_sha256=PIN[label], original_sites=len(sites), returns=len(rows),
                interrupted_sites=len(prefixes), physical_faults=3, observer_returns=2, native_comparisons=2 * len(output),
                source_steps=sum(run['single_stepped_original_instructions'] for run in (original, interrupted, observed)))


def verify_locale(label, binary, directory, execute):
    directory.mkdir()
    path, pin, delta, _ = PROFILES[label]
    assert sha256(path.read_bytes()).hexdigest() == pin
    image = Xbe(path)
    code = _Code(image, '.text')
    entry = LOCALE_ENTRY - delta
    sites = set(complete_body(code, ENTRY - delta).code)
    wrapper = []
    site = entry
    while site <= 0x32A658 - delta:
        wrapper.append(site)
        site += code.at(site).size
    assert len(wrapper) == 41 and site == 0x32A659 - delta
    lowercase = sorted(complete_body(code, 0x32B98D - delta).code)
    classify = sorted(complete_body(code, 0x32F05C - delta).code)
    for owned, expected in zip((wrapper, lowercase, classify), LOCALE_PINS[label], strict=True):
        instructions = ''.join(f'{p:08x} {code.at(p).bytes.hex()} {code.at(p).mnemonic} {code.at(p).op_str}\n'
                               for p in owned)
        assert sha256(instructions.encode()).hexdigest() == expected
        sites.update(owned)
    selected = dict(address_map={}, entries={f'{entry:x}': entry}, instruction_map={f'{p:x}': p for p in sites})
    image_label = '1.5' if label == 'tu15' else '1.1'
    locale, width, table_cell, original_table = (
        (0x48D508, 0x46E8E8, 0x46E8E0, 0x41FA48) if label == 'tu15'
        else (0x488208, 0x469828, 0x469820, 0x41BFD8))
    table = image.read(original_table, 512)
    assert sha256(table).hexdigest() == '09d75887352cae7ff56c1be973d3136b1a888626a640def020350a4567bf0383'
    vectors = [(b'', b'', 0), (b'A', b'', 2), (b'', b'A', 2), (b'ABc', b'abc', 12), (b'ABd', b'ABC', 12),
               (b'Z', b'a', 8), (b'\xff', b'\x80', 1), (b'Alpha', b'Alpha', 3), (b'@A[', b'@a[', 3)]
    rows = []
    for locale_value, width_value in ((0, 1), (1, 1), (1, 2)):
        for vector in vectors:
            row = ascii_row(len(rows), entry, *vector)
            row['initial_banks'].extend(dict(address=address, hex=data.hex()) for address, data in (
                (locale, struct.pack('<I', locale_value)), (width, struct.pack('<I', width_value)),
                (table_cell, struct.pack('<I', original_table)), (original_table, table)))
            rows.append(row)
    original = execute(dict(image=image_label, cases=rows), selected, directory / 'returns')
    prefixes = {}
    reachable = set(wrapper) | set(lowercase) | set(classify)
    for row, returned in zip(rows, original['cases'], strict=True):
        for address in returned['instructions']:
            if address in reachable and address not in prefixes:
                prefixes[address] = dict(row, id=len(rows) + len(prefixes), exit_entry=address)
    # The wrappers zero-extend input bytes, so CLASSIFY's out-of-range
    # return is unreachable through this pair of callers.
    assert reachable - set(prefixes) == {0x32F07A - delta, 0x32F07C - delta}
    interruptions = execute(dict(image=image_label, cases=list(prefixes.values())), selected, directory / 'prefixes')
    fixtures = directory / 'requests.json'
    fixtures.write_text(json.dumps([*rows, *prefixes.values()]))
    native = json.loads(subprocess.check_output([binary, label, fixtures], timeout=120))
    for expected, (raw, literal) in zip([*original['cases'], *interruptions['cases']], native, strict=True):
        assert raw == literal, (label, expected['id'], 'callback modes')
        for key in ('instructions', 'writes', 'final_banks'):
            assert raw[key] == expected[key], (label, expected['id'], key)
        for key in ('gp', 'eflags', 'mxcsr', 'x87_control_word', 'x87_status', 'x87_tag', 'xmm'):
            assert raw[key] == expected['exit'][key], (label, expected['id'], key, raw[key], expected['exit'][key])
    return dict(image_sha256=pin, original_listings_sha256=LOCALE_PINS[label], returns=len(rows),
                interrupted_sites=len(prefixes), native_comparisons=len(native) * 2,
                source_steps=sum(r['single_stepped_original_instructions'] for r in (original, interruptions)))


def public_slice(source, public, arms, bodies=''):
    preamble_end = re.search(r'^(?:\[\[gnu::noinline\]\] )?static void run_[0-9a-f]+\(\w+ &\);', source, re.M)
    entry = re.search(rf'^void {public}\(.*?^}}', source, re.M | re.S)
    assert preamble_end is not None and entry is not None
    assert all(entry[0].count(arm) == 1 for arm in arms)
    entry = re.sub(r'^case 0x[0-9a-f]+u:.*\n', lambda case: case[0] if case[0].strip() in arms else '',
                   entry[0], flags=re.M)
    return source[:preamble_end.start()] + bodies + '\n} // namespace\n' + entry + '\n} // namespace halo2\n'


def verify_public_locale(args, scratch, execute, report):
    binder_tools = scratch / 'binder-tools'
    shutil.copytree(ROOT / 'tools', binder_tools,
                    ignore=shutil.ignore_patterns('__pycache__', '*.pyc'))
    for relative in ('native_frame_misc_replacements.py', 'native_object_lookup_production.py'):
        assert sha256((binder_tools / relative).read_bytes()).hexdigest() == report['source_hashes'][f'tools/{relative}']
    crt = scratch / 'crt-character.cpp'
    driver = scratch / Path(DRIVER).name
    pinned_driver = (ROOT / DRIVER).read_bytes()
    assert sha256(pinned_driver).hexdigest() == report['source_hashes'][DRIVER]
    driver.write_bytes(pinned_driver)
    character_source = (ROOT / CRT_CHARACTER_OWNER).read_text()
    crt.write_text(public_slice(character_source, 'source_run_crt_float_tu15',
        {'case 0x32b98du:native_tu15_crt_character::lowercase(s);break;'}))
    report['crt_character_slice_sha256'] = sha256(crt.read_bytes()).hexdigest()
    report['providers'] = []
    for mode in ('raw', 'prepared'):
        working = scratch / mode
        working.mkdir()
        alias = working / 'full.cpp'
        bind = [sys.executable, '-B', str(binder_tools / 'native_object_lookup_production.py'), '--source',
                str(ROOT / AI_FRAME),
                '--output', str(alias)]
        if mode == 'prepared':
            bind.append('--specialize')
        subprocess.run(bind, cwd=ROOT, check=True, stdout=subprocess.DEVNULL, timeout=120)
        source = alias.read_text()
        selected = {'32a604', '32d9e0'}
        bodies = {body.symbol: text for body, text in function_bodies(source) if body.symbol in selected}
        assert set(bodies) == selected
        assert 'native_crt_ascii_compare::compare_current_locale<' in bodies['32a604']
        assert 'native_crt_ascii_compare::compare_bounded<' in bodies['32d9e0']
        # The full AIFrame switch falls through to required() for this external CRT owner.
        # Refuse an unexpected target in the slice rather than supplying a callee result.
        assert not re.search(r'\bif\s*\(target==selected\(0x32b98du,s.image\)\)', source)
        external_route = '''static void dispatch(WorldState& s, std::uint32_t target, std::uint32_t site, bool tail) {
    s.required(site, target, tail);
}
'''
        unit = working / 'ai-frame-locale.cpp'
        unit.write_text(public_slice(source, 'source_run_ai_frame_tu15',
            {f'case 0x{entry}u:run_{entry}(s);break;' for entry in selected},
            external_route + bodies['32d9e0'] + '\n' + bodies['32a604']))
        binary = working / 'locale-provider'
        command = [args.compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                   '-Isrc', '-Iinclude', '-Itests', '-DHALO2_TEST_ASCII_COMPARE_PUBLIC',
                   str(driver), str(unit), str(crt), '-o', str(binary)]
        provider = dict(mode=mode, binder=bind, command=command, alias_sha256=sha256(source.encode()).hexdigest(),
                        slice_sha256=sha256(unit.read_bytes()).hexdigest())
        report['providers'].append(provider)
        subprocess.run(command, cwd=ROOT, check=True, timeout=180)
        provider['verification'] = verify_locale('tu15', binary, working / 'original', execute)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', required=True, type=Path)
    parser.add_argument('--compiler', default='g++')
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--locale', action='store_true')
    mode.add_argument('--public-locale', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve(strict=True)
    binary = scratch / 'ascii-compare'
    source = (HEADER, STACK_STORE, DRIVER, 'src/platform/native_tu15_crt_character.hpp',
              str(Path(__file__).relative_to(ROOT)))
    if args.public_locale:
        source += (AI_FRAME, CRT_CHARACTER_OWNER, 'tools/native_frame_misc_replacements.py',
                   'tools/native_object_lookup_production.py')
    command = [args.compiler, '-std=c++20', '-O2', '-fno-fast-math', '-Isrc', '-Iinclude', '-Itests',
               '-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer', '-no-pie',
               DRIVER, '-o', str(binary)]
    report = dict(passed=False, owned_scratch=str(scratch), retained_large_artifacts=[], command=command,
                  source_hashes={name: sha256((ROOT / name).read_bytes()).hexdigest() for name in source})
    try:
        execute, report['tracer_sha256'] = hardware_with_input_controls(scratch)
        if args.public_locale:
            del report['command']
            verify_public_locale(args, scratch, execute, report)
        else:
            subprocess.run(command, cwd=ROOT, check=True, timeout=200)
            with ThreadPoolExecutor(2) as pool:
                compare = verify_locale if args.locale else verify
                tasks = {label: pool.submit(compare, label, binary, scratch / label, execute) for label in PROFILES}
                report['images'] = {label: task.result() for label, task in tasks.items()}
        drift = [name for name, pin in report['source_hashes'].items()
                 if sha256((ROOT / name).read_bytes()).hexdigest() != pin]
        report['checkout_drift'] = drift
        frozen = {DRIVER, 'tools/native_frame_misc_replacements.py', 'tools/native_object_lookup_production.py'}
        assert set(drift) <= (frozen if args.public_locale else set()), drift
        report['passed'] = True
    except BaseException as error:
        report['error'] = repr(error)
        raise
    finally:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
