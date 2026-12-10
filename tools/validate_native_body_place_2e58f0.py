#!/usr/bin/env python3
"""Qualify SceneDevice's TU1.5 packed body-placement binding."""

import argparse
import copy
import hashlib
import json
import os
from pathlib import Path
import random
import struct
import subprocess

from native_body_place_2e58f0_replacements import HOOK, OWNER, install
from native_model_marker_lookup_replacements import digest, function
import specialize_native_operands


ROOT = Path(__file__).resolve().parents[1]
SCENE = 'src/rendering/renderer/source_scene_device_constructor_tu15_generated.cpp'
HEADER = 'src/rendering/renderer/native_tu15_body_place_2e58f0.hpp'
BINDER = 'tools/native_body_place_2e58f0_replacements.py'
TEST = 'tests/native_body_place_2e58f0_tests.cpp'
DIRECT_CHILDREN = ('315c90', '315cb0', '2e56a0', '1e1010', '2e5760')
REGIONS = ((0x61000000, 4096), (0x62000000, 8192))


def command(argv, env=None):
    result = subprocess.run(argv, cwd=ROOT, env=env, text=True, capture_output=True)
    if result.returncode:
        raise RuntimeError(f'{argv[0]} failed:\n{result.stdout[-2500:]}{result.stderr[-7500:]}')
    return result.stdout


def original_prefixes(scratch):
    from native_mopp_ray_dense_original import physical_original_dense
    from oracle_smg_firing_1_1 import Xbe
    from research_mp_sandbox_update_functions import NEW_DEFAULT, NEW_PIN

    if hashlib.sha256(NEW_DEFAULT.read_bytes()).hexdigest() != NEW_PIN:
        raise ValueError('Original TU1.5 executable differs')
    image = Xbe(NEW_DEFAULT)
    rows = []
    rng = random.Random(0x2e58f0)
    packed_values = (0, 0x80000000, 0x3f800000, 0xbf000000, 0x7fc010e0, 0xffc02030,
                     0x00000001, 0x7f7fffff)
    for seed in range(16):
        banks = [bytearray(rng.randbytes(size)) for _, size in REGIONS]
        body, motion = 0x61000100, 0x61000200
        struct.pack_into('<I', banks[0], body + 0x3c - REGIONS[0][0], motion)
        for offset, phase in ((0x400, seed), (0x270, seed + 1)):
            struct.pack_into('<4I', banks[0], offset,
                             *(packed_values[(phase + n) % len(packed_values)] for n in range(4)))
        stack = 0x62001000 + 4 * (seed % 4)
        rate = packed_values[(seed + 2) % len(packed_values)]
        struct.pack_into('<5I', banks[1], stack - REGIONS[1][0],
                         0x63000000, 0x61000400, 0x61000500, rate, body)
        gp = [rng.getrandbits(32) for _ in range(8)]
        gp[4] = stack
        rows.append(dict(id=seed, name=f'body-placement-prefix-{seed}', entry=0x2e58f0,
                         gp=gp, eflags=0x202 | (rng.getrandbits(12) & 0xcd5),
                         xmm=[[rng.getrandbits(32) for _ in range(4)] for _ in range(8)],
                         before_fp=[0x27f | ((seed % 4) << 10), (seed % 8) << 11,
                                    0x1f80 | ((seed % 4) << 13)],
                         live_x87=[], matrix=0x61000400, source=0x61000500,
                         stack_arguments=[rate, body], physical_stop=0x2e5810,
                         banks=[dict(address=base, before=bytes(data).hex())
                                for (base, _), data in zip(REGIONS, banks, strict=True)],
                         max_steps=64, stop_before_entries=[0x2e5810]))
    measured, proof = physical_original_dense(
        image, rows, scratch, entries=(0x2e58f0,), regions=REGIONS, preserve_x87_prefix=True)
    first_sites = set()
    packed_rows = []
    staged = []
    for row, original in zip(rows, measured['cases'], strict=True):
        if not original['completed'] or original['stopped_at'] != 0x2e5810:
            raise ValueError('Unchanged physical original missed the placement child boundary')
        first_sites.update(original['executed_sites'])
        row['original'] = original
        packed = copy.deepcopy({key: value for key, value in row.items() if key != 'original'})
        packed.update(name=row['name']+'-linear', physical_stop=0x315c90,
                      provider_lanes=[packed_values[(row['id'] + n + 1) % len(packed_values)] for n in range(4)])
        # Start the next independent original probe at the genuine provider
        # return address. Its caller bank and saved registers come from the
        # physical prefix. Only the provider's return packet is declared here.
        bank_snapshot = [dict(address=bank['address'], before=bank['after']) for bank in original['banks']]
        gp = original['boundary_gp'].copy()
        gp[4] += 12
        stack = bytearray.fromhex(bank_snapshot[1]['before'])
        struct.pack_into('<4I', stack, gp[1] - REGIONS[1][0], *packed['provider_lanes'])
        # The shared runner writes its synthetic top three caller words.
        # Feed it the 12 saved bytes already there for this continuation case.
        return_pc, matrix, source = struct.unpack_from('<3I', stack, gp[4] - REGIONS[1][0])
        bank_snapshot[1]['before'] = stack.hex()
        staged.append(dict(packed, entry=0x2e5913, gp=gp, eflags=original['boundary_eflags'],
                           xmm=original['boundary_xmm'], before_fp=original['after_fp'],
                           banks=bank_snapshot, return_pc=return_pc, matrix=matrix, source=source,
                           stack_arguments=[], stop_before_entries=[0x315c90]))
        packed_rows.append(packed)

    packed_dir = scratch / 'physical-packed'
    packed_dir.mkdir()
    packed_result, packed_proof = physical_original_dense(
        image, staged, packed_dir, entries=(0x2e5913,), regions=REGIONS, preserve_x87_prefix=True)
    packed_sites = set()
    for row, original in zip(packed_rows, packed_result['cases'], strict=True):
        if not original['completed'] or original['stopped_at'] != 0x315c90:
            raise ValueError('Unchanged physical packed arithmetic missed the first publication child')
        packed_sites.update(original['executed_sites'])
        row['original'] = original
    fixture = scratch / 'physical-prefix.json'
    fixture.write_text(json.dumps({'cases': rows + packed_rows}))
    return fixture, {
        'first_child': {'cases': len(rows), 'sites': sorted(hex(pc) for pc in first_sites),
                        'stop': '2E5810', 'authority': proof},
        'linear_correction': {'cases': len(packed_rows), 'sites': sorted(hex(pc) for pc in packed_sites),
                              'entry': '2E5913', 'stop': '315C90', 'authority': packed_proof},
    }


def qualify(args, scratch, result):
    canonical = (ROOT / SCENE).read_text()
    prepared, receipt = specialize_native_operands.specialize(canonical)
    if receipt.get('native_spatial_owners', []).count('2e58f0') != 1:
        raise ValueError('2E58F0 production operand preparation did not report its native binding')
    if install(canonical, prepared) != (prepared, ['2e58f0']):
        raise ValueError('2E58F0 production owner did not authenticate after binding')

    for changed in (canonical.replace('s.push(0x1d92a9u,selected(0x1d92aeu,s.image));run_2e58f0(s);',
                                      's.push(0x1d92a9u,selected(0x1d92aeu,s.image));run_2e5810(s);', 1),
                    canonical.replace('case 0x2e58f0u:run_2e58f0(s);break;',
                                      'case 0x2e58f0u:run_2e5810(s);break;', 1)):
        if changed == canonical:
            raise ValueError('2E58F0 binding mutation did not change the source')
        try:
            install(changed, prepared)
        except ValueError:
            continue
        raise ValueError('2E58F0 binding admitted a changed route')
    result['rejected_binding_mutations'] = 2

    fixture = None
    if args.physical:
        fixture, result['physical'] = original_prefixes(scratch)
    owner = function(prepared, OWNER)
    reference = owner.replace(HOOK, '', 1).replace(OWNER, 'reference_2e58f0', 1)
    child_routes = '\n'.join(f'void run_{entry}(WorldState &s) {{ '
                             f'dispatch(s,0x{entry}u,static_cast<Memory &>(s.memory).pc,false); }}'
                             for entry in DIRECT_CHILDREN)
    owner_input = scratch / 'body_place_2e58f0_owner.inc'
    owner_input.write_text(child_routes + '\n' + reference + '\n' + owner + '\n')
    result['fixture_source_sha256'] = digest(owner_input.read_text())
    if args.full_syntax:
        from instrument_native_execution import instrument_translation
        accounted, manifest, _ = instrument_translation(prepared, canonical, SCENE, ROOT)
        owner_row, = [row for row in manifest['functions'] if row['symbol'] == '2e58f0']
        if owner_row['literal_sites'] != 115 or owner_row['dynamic_instruction_forwarders']:
            raise ValueError('2E58F0 literal fallback accounting domain changed')
        result['accounting_manifest_owner'] = owner_row
        result['accounted_source_sha256'] = manifest['output_sha256']
    flags = ['-std=c++20', '-O1', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
             '-Iinclude', '-Isrc', '-I' + str(scratch)]
    for compiler in args.compiler or ['g++', 'clang++']:
        if args.full_syntax:
            for name, text in (('ordinary', prepared), ('accounted', accounted)):
                alias = scratch / f'{name}.cpp'
                alias.write_text(text)
                command([compiler, *flags, '-fsyntax-only', str(alias)])
        destination = scratch / (Path(compiler).name + '-focused')
        variants = []
        for sanitizer in (False, True) if args.sanitizers else (False,):
            options = ['-fsanitize=address,undefined', '-fno-sanitize-recover=all'] if sanitizer else []
            argv = [compiler, *flags, *options, TEST, '-o', str(destination)]
            command(argv)
            env = {k: v for k, v in os.environ.items() if k != 'HALO2_REFERENCE_BODY_PLACE_2E58F0'}
            if sanitizer:
                env['ASAN_OPTIONS'] = 'detect_leaks=0'
            run = [str(destination), *([str(fixture)] if fixture else [])]
            variants.append({'sanitized': sanitizer, 'command': argv,
                             'result': json.loads(command(run, env=env))})
        result['compilers'].append({'compiler': compiler, 'variants': variants})
    result['prepared_source_sha256'] = receipt['specialized_sha256']
    result['passed'] = True


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', action='append')
    parser.add_argument('--physical', action='store_true')
    parser.add_argument('--sanitizers', action='store_true')
    parser.add_argument('--full-syntax', action='store_true')
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch_path = os.environ.get('HALO2_TEST_SCRATCH')
    if not scratch_path:
        parser.error('Run through tools/run_test.py for owned scratch')
    scratch = Path(scratch_path)
    inputs = (SCENE, HEADER, BINDER, TEST, 'tools/validate_native_body_place_2e58f0.py')

    def pins():
        return {name: hashlib.sha256((ROOT / name).read_bytes()).hexdigest() for name in inputs}

    report = dict(passed=False, compilers=[], input_sha256=pins(), owned_scratch=str(scratch),
                  retained_large_artifacts=[])
    try:
        qualify(args, scratch, report)
        if pins() != report['input_sha256']:
            raise ValueError('2E58F0 source changed during qualification')
    except Exception as error:
        report.update(passed=False, error=str(error))
        raise
    finally:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
