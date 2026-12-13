#!/usr/bin/env python3
"""Verify sealed RGB leaves through configured public providers and i386 originals."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import random
import re
import shlex
import struct
import subprocess
import sys

from build_launcher_engine import freeze_source, source_hashes
from collect_native_production_closure import prepare_peer_source
from instrument_native_execution import instrument_translation
from native_model_color_production import OWNERS
from native_model_marker_lookup_replacements import function
from split_native_translation_unit import split
from validate_native_tu15_crc32_external_world import compile_args, run
from validate_native_tu15_prt_helpers import PIN, physical_original


ROOT = Path(__file__).resolve().parent.parent
PROVIDERS = {
    'physics_live_support': ('physics/physics_live_support_tu15_generated.cpp', '138780'),
    'model_render': ('rendering/models/source_model_render_tu15_generated.cpp', '138780'),
    'lens_draw': ('rendering/effects/source_lens_draw_tu15_generated.cpp', '2e3d0'),
}
REGIONS = ((0x46a000, 4096), (0x4ec000, 4096), (0x61000000, 32768), (0x62000000, 8192),
           (0x450000, 4096), (0x4f0000, 4096))
RETURN = 0x63000000


def configure(mode, scratch, source, peer, report):
    scratch.mkdir()
    command = [sys.executable, '-B', source/'tools/run_tests.py', '--build-worker', '--build-only',
               '--source', source, '--output', report, '--target', 'help', '--cmake-arg=-G', '--cmake-arg=Ninja',
               '--cmake-arg=-DCMAKE_EXPORT_COMPILE_COMMANDS=ON', '--cmake-arg=-DHALO2_STAGE_CUSTOM_ASSETS=OFF',
               '--cmake-arg=-DFETCHCONTENT_FULLY_DISCONNECTED=ON',
               f'--cmake-arg=-DFETCHCONTENT_SOURCE_DIR_HALO2_DATACHANNEL={peer}',
               f'--cmake-arg=-DPython3_EXECUTABLE={sys.executable}',
               '--cmake-arg=-DHALO2_SPECIALIZE_NATIVE_OPERANDS=' + ('ON' if mode == 'selected' else 'OFF')]
    run(command, source, env={**os.environ, 'HALO2_TEST_SCRATCH': str(scratch)})
    return scratch/'build', list(map(str, command))


def scope_provider(text, owner):
    _, caller = PROVIDERS[owner]
    bodies = [entry for entry in OWNERS[owner] if entry != 'resolver']
    # Only the genuine caller's unexercised alternate branches need additional
    # static leaves for this scoped link. Discover them from the exact body.
    todo = [caller]
    while todo:
        entry = todo.pop()
        if entry in bodies:
            continue
        bodies.append(entry)
        body = function(text, 'run_'+entry)
        todo.extend(re.findall(r'\brun_([0-9a-f]+)\(s\)', body))
    definitions = [function(text, 'run_'+entry) for entry in bodies]
    symbol = f'source_run_{owner}_tu15'
    wrapper = function(text, symbol)
    wrapper = re.sub(r'^case 0x([0-9a-f]+)u:run_[0-9a-f]+\(s\);break;$',
                     lambda match: match[0] if match[1] in bodies else '', wrapper, flags=re.M)
    first_declaration = re.search(r'^static void run_[a-f0-9]+\(WorldState &\);', text, re.M)
    prefix = text[:first_declaration.start()]
    declarations = ''.join(f'static void run_{entry}(WorldState &);\n' for entry in bodies)
    return prefix + declarations + '\n'.join(definitions) + '\n} // namespace\n' + wrapper + '\n}\n'


def provider(scratch, source, build, mode, owner):
    name, caller = PROVIDERS[owner]
    canonical_path = source/'src'/name
    alias = build/'native-operands'/name
    relative = alias.relative_to(build).as_posix()
    ninja = (build/'build.ninja').read_text().splitlines()
    index, = (i for i, line in enumerate(ninja)
              if line.startswith(f'build {relative} ') and ': CUSTOM_COMMAND ' in line)
    tokens = shlex.split(next(line.split(' = ', 1)[1] for line in ninja[index+1:] if line.startswith('  COMMAND = ')))
    assert tokens[:3] == ['cd', str(build), '&&']
    run(tokens[3:], build)
    prepared = alias.read_text()
    receipt = json.loads(alias.with_suffix('.operands.json').read_text())['native_model_color_entries']
    assert receipt.keys() == (OWNERS[owner].keys() - {'resolver'})
    translated, manifest, _ = instrument_translation(prepared, canonical_path.read_text(), 'src/'+name, source)
    rows = {row['symbol']: row for row in manifest['functions']}
    for entry, info in receipt.items():
        assert info['literal_callbacks'] == (mode == 'selected') and not info['reference_body_retained']
        assert not rows[entry]['literal_sites'] and not rows[entry]['dynamic_instruction_forwarders']
    assert not any(row['symbol'].endswith('reference_'+entry) for row in manifest['functions'] for entry in receipt)
    directory = scratch/owner
    directory.mkdir()
    accounted = directory/alias.name
    accounted.write_text(translated)
    compdb = {Path(row['file']): row for row in json.loads((build/'compile_commands.json').read_text())}
    inputs = {}
    if owner == 'physics_live_support':
        shards = build/'native-translations'/alias.stem
        plan = split(accounted, shards, 32)
        for item in plan['entries']:
            if item['entry'].removeprefix('run_') in receipt.keys() | {caller}:
                path = shards/f"body_{item['chunk']:03d}.cpp"
                inputs[path] = compdb[path]
    else:
        inputs[accounted] = compdb[alias]
    for index, (path, row) in enumerate(inputs.items()):
        run(compile_args(row, path, directory/f'provider-{index}.o'), build)
    scoped = directory/'link.cpp'
    scoped.write_text(scope_provider(translated, owner))
    exe = directory/'rgb'
    compiler = 'clang++' if mode == 'selected' else 'g++'
    command = [compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
               '-I'+str(source/'include'), '-I'+str(source/'src'),
               f'-DHALO2_TEST_MODEL_COLOR_PROVIDER=source_run_{owner}_tu15',
               source/'tests/native_tu15_model_lighting_leaves_tests.cpp', scoped,
               source/'src/runtime/native_execution_accounting.cpp', '-o', exe]
    if mode == 'selected':
        command.extend(('-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-fno-sanitize-recover=all'))
    run(command, build)
    return exe, dict(receipt=receipt, accounting={entry: rows[entry] for entry in receipt},
                     alias_sha256=sha256(prepared.encode()).hexdigest(), preparation=tokens[3:],
                     verified_preparation=manifest.get('verified_preparation'),
                     remaining_bodies=sum(row['literal_sites'] > 0 for row in rows.values()),
                     compiled_inputs={path.relative_to(build if path.is_relative_to(build) else directory).as_posix():
                                      sha256(path.read_bytes()).hexdigest() for path in inputs},
                     scoped_input_sha256=sha256(scoped.read_bytes()).hexdigest(), caller=caller)


def fixture(image, entry, variant, stop=0):
    rng = random.Random(entry ^ variant)
    banks = [bytearray(rng.randbytes(size)) for _, size in REGIONS]
    stack = 0x62001000
    color = 0x61001000
    for i in (0, 4, 5):
        banks[i][:] = image.read(*REGIONS[i])
    # The template harness transports the original read-only table separately
    # from mutable banks so the physical fixture can execute pristine code.
    banks[5][0x800:0x860] = image.read(0x138bbc, 0x60)

    def put(address, *values):
        data = struct.pack('<' + 'I'*len(values), *values)
        for (base, size), bank in zip(REGIONS, banks, strict=True):
            if base <= address and address + len(data) <= base + size:
                bank[address-base:address-base+len(data)] = data
                return
        raise ValueError(f'RGB fixture escaped its data banks at {address:x}')

    gp = [rng.getrandbits(32) for _ in range(8)]
    gp[4] = stack
    arguments = [color, 0, 0, 0]
    if entry == 0x1346c0:
        gp[0] = stack-12 if variant == 7 else color
        gp[1] = 0x1122e1 if variant == 0 else rng.getrandbits(32)
    elif entry == 0x1349e0:
        put(color, 0x3f420101, 0x3e333333, 0xbf090909)
        if variant == 1:
            put(color, 0x7f800001, 0xffc0abcd, 1)
        if variant == 7:
            arguments[0] = stack-8
    elif entry == 0x138780:
        gp[0], gp[1], gp[2] = 0, color, 0x14
        # Select the original packed RGB path through its authored jump table.
        selectors = [i for i in range(24) if image.read(0x138bbc+4*i, 4) == struct.pack('<I', 0x1389e2)]
        gp[2], = selectors
        put(color, 0x3e800000, 0x3f000000, (0x3f400000, 0xbf400000)[variant & 1])
    elif entry == 0x2e3d0:
        gp[0], gp[2], gp[6], gp[7] = color, 0, color+0x100, 0
        arguments[0] = 0
        put(gp[6], 2)
        put(gp[6]+0x14, 0x00664199)
        put(0x4f0414, 0x61003000)
        put(0x61003028, 0x61003100)
        put(0x61003128, 0)
    put(stack, RETURN, *arguments)
    x87 = ['0000000000000080ff3f', '00000000000000000080'][:variant % 3]
    xmm = [[rng.getrandbits(32) for _ in range(4)] for _ in range(8)]
    cw = (0x7f, 0x27f, 0x37f)[variant % 3] | ((variant % 4) << 10)
    sw = ((variant % 8) << 11) | (0x4500 if variant & 1 else 0) | (variant & 3)
    mx = 0x1f80 | ((variant % 4) << 13)
    flags = 0x202 | (rng.getrandbits(12) & 0x8d5)
    row = dict(name=f'{entry:x}-{variant}-{stop:x}', entry=entry, gp=gp, eflags=flags, xmm=xmm,
               before_fp=[cw, sw, mx], live_x87=x87, matrix=arguments[0], source=arguments[1],
               stack_arguments=arguments[2:], return_pc=RETURN, strict_writes=True,
               banks=[dict(address=base, before=bank.hex()) for (base, _), bank in zip(REGIONS, banks, strict=True)])
    if stop and stop < 0x80000000:
        row['stop_before_entries'] = [stop]
    packet = (struct.pack('<15I', entry, stop, *gp, flags, mx, cw, sw, len(x87)) +
              b''.join(bytes.fromhex(value) for value in x87) +
              struct.pack('<32I', *(value for lane in xmm for value in lane)) + b''.join(banks))
    return row, packet


def expected(case):
    fp = case['after_fp']
    x87 = case['boundary_x87']
    return (struct.pack('<I', len(x87)) + b''.join(bytes.fromhex(value) for value in x87) +
            struct.pack('<12I', *case['boundary_gp'], case['boundary_eflags'], fp[2], fp[1], fp[0]) +
            struct.pack('<32I', *(value for lane in case['boundary_xmm'] for value in lane)) +
            b''.join(bytes.fromhex(bank['after']) for bank in case['banks']) +
            struct.pack('<I', len(case['writes'])) +
            b''.join(struct.pack('<3I', store['instruction'], store['address'], len(bytes.fromhex(store['written']))) +
                     bytes.fromhex(store['before']).ljust(4, b'\0') + bytes.fromhex(store['written']).ljust(4, b'\0')
                     for store in case['writes']))


def compare_provider(exe, directory, cases, owner):
    environment = {**os.environ, 'HALO2_NATIVE_EXECUTION_REPORT': str(directory/'execution.json')}
    input_bytes = b''.join(packet for packet, _ in cases)
    actual = subprocess.run([exe], input=input_bytes, capture_output=True, check=False, env=environment)
    if actual.returncode:
        raise ValueError(actual.stderr.decode(errors='replace'))
    index, observed = 0, set()
    for packet, original in cases:
        count, = struct.unpack_from('<I', actual.stdout, index)
        instructions = struct.unpack_from(f'<{count}I', actual.stdout, index+4)
        expected_sites = set(original['executed_sites'])
        stop = struct.unpack_from('<I', packet, 4)[0]
        if stop & 0x80000000:
            assert (stop & 0x7fffffff) in instructions
        assert set(instructions) == expected_sites, (owner, original['id'], stop)
        observed.update(instructions)
        index += 4*(count+1)
        reference = expected(original)
        received = actual.stdout[index:index+len(reference)]
        if received != reference:
            offset = next((i for i, (a, b) in enumerate(zip(received, reference)) if a != b), len(received))
            raise ValueError(f'{owner} fixture {original["id"]} mismatch at {offset}: '
                             f'{received[offset:offset+16].hex()} vs {reference[offset:offset+16].hex()}')
        index += len(reference)
    assert index == len(actual.stdout)
    counts = json.loads((directory/'execution.json').read_text())
    entries = [entry for entry in OWNERS[owner] if entry != 'resolver']
    rows = [dict(zip(counts['row_fields'], row, strict=True)) for row in counts['rows']]
    accounted = {row['symbol']: row for row in rows if row['symbol'] in entries and row['entries']}
    assert accounted.keys() == set(entries)
    for row in accounted.values():
        assert not row['literal_statements'], row
    return dict(cases=len(cases), observed_sites=len(observed), accounted=accounted,
                stream_sha256=sha256(actual.stdout).hexdigest())


def prove_original(scratch, xbe):
    sys.path.insert(0, str(ROOT/'tools/reference/halo2-decompiled/tools'))
    from xbe import Xbe
    assert sha256(xbe.read_bytes()).hexdigest() == PIN
    image = Xbe(xbe)
    cases = [fixture(image, entry, variant) for entry in (0x1346c0, 0x1349e0, 0x2e3d0, 0x138780)
             for variant in range(8)]
    for entry, sites in ((0x1346c0, (0x1346c0, 0x1346d1, 0x1346dc, 0x1346ef, 0x1346f1, 0x134710, 0x134724, 0x134728)),
                         (0x1349e0, (0x1349e0, 0x1349e3, 0x1349fe, 0x134a04, 0x134a0c, 0x134a0e, 0x134a1b, 0x134a2c, 0x134a46))):
        cases.extend(fixture(image, entry, 1, stop) for stop in sites)
    for site, entry, ordinal in ((0x1346ef, 0x1346c0, 2), (0x134a0e, 0x1349e0, 2), (0x134a3d, 0x1349e0, 10)):
        row, packet = fixture(image, entry, 1, site | 0x80000000)
        row['fault'] = dict(phase='after_write', ordinal=ordinal)
        cases.append((row, packet))
    rows = [dict(row, id=i) for i, (row, _) in enumerate(cases)]
    entries = (0x1346c0, 0x1349e0, 0x2e3d0, 0x138780, 0x134960, 0x138360)
    actual, receipt = physical_original(image, rows, scratch, entries=entries, regions=REGIONS,
                                        capture_boundary_x87=True)
    paired = {}
    for row, (_, packet), result in zip(rows, cases, actual['cases'], strict=True):
        if row.get('fault'):
            assert result['boundary']['instruction'] == int(row['name'].rsplit('-', 1)[1], 16) & 0x7fffffff
        if row['entry'] in (0x2e3d0, 0x138780):
            child = 0x1346c0 if row['entry'] == 0x2e3d0 else 0x1349e0
            assert child in result['executed_sites'], row['name']
        paired.setdefault(row['entry'], []).append((packet, result))
    return paired, receipt


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--provider', choices=PROVIDERS, action='append', dest='providers')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    report_path = args.report.resolve()
    report_path.parent.mkdir(parents=True, exist_ok=True)
    source = scratch/'source'
    report = dict(passed=False, owned_scratch=str(scratch), retained_large_artifacts=[], configured={})
    try:
        pins = freeze_source(ROOT, source)
        peer, _ = prepare_peer_source(ROOT/'build-perf-4k60/_seed/halo2_datachannel-src', scratch)
        with ThreadPoolExecutor(5) as pool:
            physical = pool.submit(prove_original, scratch, args.xbe)
            targets = {}
            for mode in ('raw', 'selected'):
                # The two configurations reuse one pinned dependency checkout.
                # Its configure step applies the SCTP patches in place.
                build, command = configure(mode, scratch/mode, source, peer,
                                           report_path.parent/f'cmake-{mode}')
                report['configured'][mode] = dict(cmake=command, providers={})
                for owner in args.providers or PROVIDERS:
                    targets[mode, owner] = pool.submit(provider, scratch/mode, source, build, mode, owner)
            paired, report['physical'] = physical.result()
            for (mode, owner), future in targets.items():
                exe, results = future.result()
                report['configured'][mode]['providers'][owner] = results
                entries = results['receipt'].keys() | {results['caller']}
                results['linked'] = compare_provider(exe, scratch/mode/owner,
                    [case for entry in sorted(entries) for case in paired[int(entry, 16)]], owner)
        assert source_hashes(source) == pins
        report['source_manifest_sha256'] = sha256(json.dumps(pins, sort_keys=True, separators=(',', ':')).encode()).hexdigest()
        report['passed'] = True
    except BaseException as error:
        report['error'] = str(error)
        raise
    finally:
        report_path.write_text(json.dumps(report, indent=2)+'\n')


if __name__ == '__main__':
    main()
