#!/usr/bin/env python3
"""Compare the two 4BC76 fade conversions with original TU1.5 instructions.

Run under tools/run_test.py. Only the compact result leaves the owned scratch
directory. The physical runner executes both original CALLs and their real
32CC0C bodies with no instruction replacements.
"""

import argparse
import copy
import hashlib
import json
import os
from pathlib import Path
import random
import re
import struct
import subprocess
from unittest.mock import patch

import native_frame_shadow_culling as binding
from native_shadow_frame_table import digest, function
from specialize_native_operands import specialize
from validate_native_crt_ftol2 import (ENTRY, LISTING_SHA, PROFILES, Xbe, _Code, _trace,
                                      fixture, hardware, replace_once)

ROOT = Path(__file__).resolve().parents[1]
SHADOW = 'src/rendering/shadows/source_shadow_frame_tu15_generated.cpp'
WORDS = 'src/rendering/native_tu15_fade_words.hpp'
TEST = 'tests/native_tu15_fade_pair_tests.cpp'
UNITS = ('src/runtime/source_runtime_memory.cpp', 'src/runtime/source_runtime_snapshot_bytes.cpp',
         'src/assets/cache_file_snapshot.cpp')
SOURCES = (SHADOW, WORDS, TEST, *UNITS, 'tools/validate_native_fade_pair_tu15.py',
           'tools/native_frame_shadow_culling.py', 'tools/native_shadow_frame_table.py',
           'tools/specialize_native_operands.py', 'tools/validate_native_crt_ftol2.py',
           'tools/validate_native_crt_descriptor_mode.py', 'tools/validate_native_crt_bounded_utf16.py',
           'tools/oracle_sandbox_first_person_hardware_tu15.py', 'tools/sandbox_first_person_hardware_trace_tu15.cpp',
           'src/physics/physics_live_world_tu15.cpp', 'src/physics/runtime/native_crt_ftol2.hpp',
           'src/physics/runtime/native_tu15_frame_inputs.hpp', 'src/physics/runtime/native_crt_stack_store.hpp',
           'src/physics/runtime/physics_contact_runtime_internal.hpp', 'src/rendering/native_tu15_object_fade.hpp',
           'src/rendering/native_tu15_object_fade_systems.hpp', 'src/rendering/native_tu15_model_unit_push.hpp',
           'include/halo2/source_runtime_write_protection.hpp', 'src/runtime/source_runtime_write_protection.inc')
TAIL = (0x4bc76, 0x4bc7a, 0x4bc80, 0x4bc85, 0x4bc89, 0x4bc8d, 0x4bc93, 0x4bc95, 0x4bc9a, 0x4bc9e)
TAIL_PIN = '7973e280d1a6784d1dbd2e1fd5298c51be7bb87402bbd23d4d648df7afaac65e'
DISABLE = ('REFERENCE_FRAME_FADE_CONVERSION', 'REFERENCE_OBJECT_SUBMIT', 'REFERENCE_SHADOW_FADE',
           'VERIFY_SHADOW_FADE', 'REFERENCE_MODEL_UNIT_PUSH', 'REFERENCE_SCOPED_ACCESS',
           'REFERENCE_FRAME_WORDS', 'REFERENCE_OBJECT_FADE')


def sha(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def require(ok, note):
    if not ok:
        raise ValueError(note)


def prepare(scratch):
    """Extract the actual permitted state and check rejection of altered owners."""
    canonical = (ROOT / SHADOW).read_text()
    install = binding.install
    with patch.object(binding, 'install', wraps=install) as hooked:
        prepared, _ = specialize(canonical)
    hooked.assert_called_once()
    source, prior = hooked.call_args.args
    rejected = []
    for owner in ('run_4bae0', 'run_32cc0c', 'dispatch'):
        body = function(prior, owner)
        changed = replace_once(prior, body, body.replace('{', '{ ', 1))
        try:
            install(source, changed)
        except ValueError as exc:
            if 'fade call' not in str(exc):
                raise
            rejected.append(owner)
    require(len(rejected) == 3, 'Accepted changed fade owner')
    live = prepared[prepared.index('struct LiveState :'):prepared.index('using WorldState=LiveState;')]
    require(live.count('using ObjectFadeFrame = halo2::native_model_unit_push::FadeWords;') == 1,
            'Missing live fade permission')
    (scratch / 'live.inc').write_text(live)

    # Record every instruction and store through a temporary copy of the
    # admitted owner. No hooks or runtime switches are added to the product.
    words = (ROOT / WORDS).read_text()
    code = replace_once(words, 'void at(Word pc) {cursor=pc;}', 'void at(Word pc) {visited.push_back(pc);cursor=pc;}')
    anchor = '    void write(Word address,unsigned width,std::uint64_t value) noexcept {'
    code = replace_once(code, anchor, anchor + '\n        capture(cursor,address,width,value,frame.data()+(address-base));')
    header = scratch / 'rendering' / Path(WORDS).name
    header.parent.mkdir()
    header.write_text(code)
    return dict(prepared_sha256=digest(prepared), live_sha256=digest(live),
                instrumented_sha256=sha(header), rejected=rejected)


def fixtures(pilot):
    # The arithmetic inputs cover signed zero, ties near byte boundaries,
    # all three possible CRT exits, denormals and exceptional values.
    values = [0, 0x80000000, 0x3f800000, 0x3f000000, 0x3dcccccd, 0x3e4ccccd, 0x3f7fffff,
              0x3f800001, 0x3f666666, 1, 0x80000001, 0x7f800000, 0x7fc00015, 0x7f800015,
              0xff800000, 0xffc00015, 0xff800015, 0xbf000000, 0xbf7fffff, 0xc2000000,
              0x7f7fffff, 0xff7fffff, 0x4b800000, 0x4f800000, 0x5f800000, 0x3eaaaaab]
    values.extend(int.from_bytes(struct.pack('<f', (n + .5) / 255), 'little')
                  for n in (0, 1, 48, 120, 176, 254))
    cases = []
    for cw in (0x7f, 0x27f, 0x37f, 0x77f, 0xb7f, 0xf7f):
        for i, value in enumerate(values):
            n = len(cases)
            row = fixture(PROFILES['tu15'], n, 0, 0, True)
            abi = row['entry_abi']
            rng = random.Random(TAIL[0] + n)
            top = 0x600ef600 + 4 * (n % 4)
            abi['gp'][4] = top
            abi.update(x87_values=[], x87_tag=0xffff, x87_control_word=cw,
                       x87_status=rng.getrandbits(16) & 0x473f, eflags=abi['eflags'] & ~0x400)
            stack = bytearray(rng.randbytes(80 + 0x244))
            second = values[(i * 5 + n // len(values)) % len(values)]
            struct.pack_into('<5I', stack, 80 + 0x10, second, value, 0x136414, top + 0x1f4, top + 0x37)
            struct.pack_into('<I', stack, 80 + 0x21c, 0x136269)
            row.update(entry=TAIL[0], exit_entry=0x4bca0, initial_banks=[
                dict(address=top - 80, hex=stack.hex()), dict(address=0x46a148, hex='00007f43')])
            cases.append(row)
    models = cases[:8] if pilot else cases[:]
    cases = models[:]
    for parent in (0x3d8c0, 0x3d93d):
        for original in models:
            row = copy.deepcopy(original)
            row['id'] = len(cases)
            # Live shadow roots start 0x110 below the source-call stack.
            # 3D7E0 and its child have another 0x50 in use at 4BC76.
            # Exercise that precise alignment alongside the synthetic ones.
            top = row['entry_abi']['gp'][4]
            if not (top & 15):
                top = 0x600f0000 - 0x110 - 0x50
                row['entry_abi']['gp'][4] = top
                row['initial_banks'][0]['address'] = top - 80
            stack = bytearray.fromhex(row['initial_banks'][0]['hex'])
            struct.pack_into('<3I', stack, 80 + 0x18, parent, top + 0x37, top + 0x54)
            struct.pack_into('<4I', stack, 80 + 0x50, 0x60300000, 0x40100000, top + 0x60, top + 0x64)
            struct.pack_into('<I', stack, 80 + 0x21c, 0xabcd1234)
            row['initial_banks'][0]['hex'] = stack.hex()
            cases.append(row)
    return cases


def physical(path, scratch, pilot):
    image = Xbe(path)
    decoder = _Code(image, '.text')
    sites = sorted(_trace(decoder, ENTRY, {ENTRY}).code)

    def listing(pcs):
        return digest(''.join(f"{pc:x} {decoder.at(pc).bytes.hex()} {decoder.at(pc).mnemonic} {decoder.at(pc).op_str}\n"
                              for pc in pcs))

    require(listing(TAIL) == TAIL_PIN and listing(sites) == LISTING_SHA['tu15'], 'Changed original fade instructions')
    require(image.read(0x46a148, 4) == struct.pack('<f', 255), 'Changed byte scale')
    mapping = dict(address_map={}, entries={f'{TAIL[0]:x}': TAIL[0]},
                   instruction_map={f'{pc:x}': pc for pc in (*sites, *TAIL)})
    execute, tracer_sha = hardware(scratch)
    result = execute(dict(image='1.5', cases=fixtures(pilot)), mapping, scratch / 'original', xbe_path=path)
    cases = result['cases']
    require(all(c['instructions'].count(ENTRY) == 2 and c['instructions'][-1] == TAIL[-1]
                for c in cases), 'Incomplete physical pair')
    return cases, dict(image_sha256=sha(path), tracer_sha256=tracer_sha, fade_sha256=TAIL_PIN,
                       converter_sha256=LISTING_SHA['tu15'], cases=len(cases),
                       stores=sum(len(c['writes']) for c in cases),
                       instructions=result['single_stepped_original_instructions'], patches=[])


def pack_cases(stream, rows):
    """Small binary stream for the standalone C++ driver, in the owned workspace."""
    def words(*xs):
        stream.write(struct.pack(f'<{len(xs)}I', *xs))

    words(len(rows))
    for row in rows:
        words(row['id'])
        for abi in (row['entry_abi'], row['exit']):
            require(abi['x87_tag'] == 65535 and not abi['x87_values'], 'Unexpected x87 depth')
            words(*abi['gp'], abi['eflags'], row['entry_abi']['fs_base'], abi['x87_status'],
                  abi['x87_control_word'], abi['mxcsr'])
            for register in abi['xmm']:
                stream.write(int(register, 16).to_bytes(16, 'little'))
        for key in ('initial_banks', 'final_banks'):
            frame, scale = row[key]
            require(scale == dict(address=0x46a148, hex='00007f43') and len(frame['hex']) == (80 + 0x244) * 2,
                    'Unexpected original memory extent')
            stream.write(bytes.fromhex(frame['hex']))
        words(len(row['instructions']), *row['instructions'])
        words(len(row['writes']))
        for event in row['writes']:
            before, after = bytes.fromhex(event['before']), bytes.fromhex(event['written'])
            require(len(before) == len(after) and len(after) in (1, 4, 8), 'Unexpected fade write')
            words(event['instruction'], event['address'], len(after))
            stream.write(before.ljust(8, b'\0') + after.ljust(8, b'\0'))


def compare(report, scratch, switch):
    env = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_') or k == 'HALO2_TEST_SCRATCH'}
    env['HALO2_RECEIVER_TRANSFER_STATS'] = '1'
    if switch:
        env['HALO2_' + switch] = '1'
    proc = subprocess.run([str(scratch / 'check'), 'cases.bin', str(int(bool(switch)))],
                          cwd=scratch, env=env, capture_output=True, text=True, timeout=180)
    require(proc.returncode == 0, switch + ' ' + proc.stderr[-1200:])
    result = json.loads(proc.stdout)
    require(result['cases'] == report['physical']['cases'] and result['writes'] == report['physical']['stores']
            and result['direct'] == (0 if switch else result['cases']), 'Missed physical cases')
    require(min(result[k] for k in ('denied', 'interruptions', 'changed', 'refused_mount')) > 0,
            'Missing negative controls')
    rows = {}
    for name, data in re.findall(r'^Fade conversion (model|shadow): (.+)$', proc.stderr, re.M):
        counts = {k: int(v) for k, v in (item.split('=') for item in data.split())}
        direct = counts['direct']
        require(name not in rows and counts['calls'] == direct + counts['declined'] > 0 and
                counts['conversions'] == 2 * direct and 12 * direct <= counts['stores'] <= 14 * direct and
                bool(direct) == (not switch), 'Invalid fade transfer counters')
        rows[name] = counts
    if not switch or switch in DISABLE[:4]:
        require(set(rows) == {'model', 'shadow'}, 'Both root counters required')
    report['controls'][switch or 'default'] = dict(result, counters=rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--compiler', default='clang++')
    parser.add_argument('--sanitizers', '--sanitize', action='store_true')
    parser.add_argument('--pilot', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve(strict=True)
    report = dict(passed=False, scratch=str(scratch), retained_large_artifacts=[], controls={},
                  source_hashes={p: sha(ROOT / p) for p in SOURCES})
    try:
        require(sha(args.xbe) == PROFILES['tu15'][1], 'Expected the original TU1.5 image')
        report['binding'] = prepare(scratch)
        rows, report['physical'] = physical(args.xbe, scratch, args.pilot)
        with (scratch / 'cases.bin').open('wb') as stream:
            pack_cases(stream, rows)
        command = [args.compiler, '-std=c++20', '-O3', '-DNDEBUG', '-fno-fast-math', '-ffp-contract=off',
                   '-frounding-math', '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-pthread',
                   '-I' + str(scratch), '-Isrc', '-Iinclude', TEST, *UNITS, '-o', str(scratch / 'check')]
        if args.sanitizers:
            command[1:1] = ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
        report['build'] = command
        subprocess.run(command, cwd=ROOT, check=True, timeout=300)
        for switch in ('', *DISABLE):
            compare(report, scratch, switch)
        changed = [p for p, pin in report['source_hashes'].items() if sha(ROOT / p) != pin]
        require(not changed, 'Changed inputs ' + ', '.join(changed))
        report['passed'] = True
        print(report['physical'])
        print(report['controls']['default'])
    except Exception as error:
        report['error'] = str(error)[-1800:]
        raise
    finally:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
