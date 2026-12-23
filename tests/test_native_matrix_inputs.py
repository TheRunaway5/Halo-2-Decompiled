#!/usr/bin/env python3
"""Exercise the live 145560 matrix prefix, optionally against the original i386 body."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import statistics
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
SOURCE = 'src/physics/physics_live_support_tu15_generated.cpp'
HARNESS = 'tests/native_tu15_matrix_inputs_tests.cpp'
OWNER = 'src/physics/runtime/native_tu15_matrix_leaves.hpp'
FILES = (SOURCE, HARNESS, OWNER, 'tests/test_native_matrix_inputs.py',
         'tools/specialize_native_operands.py', 'include/halo2/physics_contact_record.hpp')
REFERENCE = 'HALO2_REFERENCE_MATRIX_INPUTS'
COUNTS = 'HALO2_NATIVE_FRAME_TICK_STATS'


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def inputs(directory, prepared):
    import specialize_native_operands as generator

    source = (ROOT / SOURCE).read_text()
    raw = generator.leaf_body(source, '145560')[0]
    literal = generator.INSTRUCTION.sub(lambda m: f's.instruction_literal({m[1]});', raw)
    bound, installed = generator.install_leaves(source, literal)
    if installed != ['145560']:
        raise ValueError('LiveSupport 145560 leaf was not admitted')
    native = generator.leaf_body(bound, '145560')[0]
    if prepared and generator.leaf_body(prepared.read_text(), '145560')[0] != native:
        raise ValueError('Focused 145560 binding differs from the complete prepared alias')
    helpers = [re.search(re.escape(signature) + r'\(.*?\n\}', source, re.S)[0]
               for signature in ('__m128 native_load_half', 'void native_store_half')]
    (directory / 'matrix_inputs.inc').write_text('\n'.join(helpers + [
        'namespace reference {', raw, '}', 'namespace production {', native, '}']))
    return hashlib.sha256(native.encode()).hexdigest()


def physical(directory, xbe):
    # Reuse the 192-case original product corpus independently of the
    # gameplay Effect dispatch. The tested production owner is LiveSupport.
    import oracle_native_campaign_screen_lifecycle_tu15 as common
    from oracle_smg_firing_1_1 import Xbe
    from validate_native_effect_transform_product_tu15 import REGIONS, corpus
    from validate_native_tu15_prt_helpers import PIN, physical_original

    if digest(xbe) != PIN:
        raise ValueError('Expected the TU1.5 original image')
    image = Xbe(xbe)
    entries, previous = common.ENTRIES, common.metadata

    def metadata(reader):
        result = previous(reader)
        code = common._Code(reader, '.text')
        for site in result['sites']:
            instruction = code.at(site['instruction'])
            if instruction.mnemonic == 'ret':
                site['operands'].append(dict(base=4, index=-1, scale=1, displacement=0,
                                             bytes=4, read=True, write=False))
            # Capstone omits the access bit on MOVHPS memory destinations.
            if site['instruction'] in (0x1455d2, 0x145605, 0x145638, 0x145666):
                if instruction.mnemonic != 'movhps' or bytes(instruction.bytes)[:2] != b'\x0f\x17':
                    raise ValueError('Original MOVHPS opcode drift')
                operand, = site['operands']
                operand.update(read=False, write=True, bytes=8)
        return result

    rows = corpus()
    try:
        common.ENTRIES = (0x145560,)
        common.metadata = metadata
        original, proof = physical_original(image, rows, directory, entries=common.ENTRIES,
                                            regions=REGIONS, preserve_x87_prefix=True)
    finally:
        common.ENTRIES, common.metadata = entries, previous
    for row, end in zip(rows, original['cases'], strict=True):
        if (row['id'] != end['id'] or not end['completed'] or not end['live_x87_unchanged']
                or len(end['executed_sites']) != 69 or len(end['writes']) != 9):
            raise ValueError('Incomplete physical transform observation')
        row.update(final_gp=end['boundary_gp'], final_eflags=end['boundary_eflags'],
                   final_xmm=end['boundary_xmm'], final_fp=end['after_fp'], writes=end['writes'])
        for before, after in zip(row['banks'], end['banks'], strict=True):
            before['after'] = after['after']
    fixture = directory / 'original.json'
    fixture.write_text(json.dumps(rows))
    return fixture, proof


def benchmark(binary, env):
    """Alternate order to limit thermal drift and time only the in-process call loop."""
    samples = {'grouped': [], 'scalar': []}
    checksums = set()
    for trial in range(9):
        for mode in (('grouped', 'scalar') if trial % 2 else ('scalar', 'grouped')):
            result = subprocess.run([binary, '--benchmark'], check=True, env={**env, REFERENCE: '1' if mode == 'scalar' else ''},
                                    capture_output=True, text=True)
            row = json.loads(result.stdout)
            samples[mode].append(row['ns_per_call'])
            checksums.add(row['checksum'])
    if len(checksums) != 1:
        raise ValueError('Matrix benchmark owners returned different data')
    return dict(samples_ns=samples, median_ns={key: statistics.median(values) for key, values in samples.items()},
                iterations_per_trial=row['count'], checksum=checksums.pop(), bank='SourceRuntimeMemory',
                affinity=sorted(os.sched_getaffinity(0)) if hasattr(os, 'sched_getaffinity') else None)


def validate(compiler='c++', prepared=None, xbe=None, sanitizers=False, timing=False):
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as work:
        directory = Path(work)
        alias = inputs(directory, prepared)
        files = list(FILES)
        report = dict(alias_sha256=alias, full_alias_compared=bool(prepared), sanitizers=sanitizers,
                      scratch=str(directory), retained_large_artifacts=[])
        fixture = []
        if xbe:
            path, report['physical'] = physical(directory, xbe)
            fixture = [path]
            files.extend(('tools/validate_native_effect_transform_product_tu15.py',
                          'tools/validate_native_tu15_prt_helpers.py'))
        binary = directory / 'matrix_inputs'
        command = [compiler, '-std=c++20', '-O2' if sanitizers else '-O3', '-fno-fast-math',
                   '-ffp-contract=off', '-frounding-math', '-pthread', '-I' + str(ROOT / 'include'),
                   '-I' + str(ROOT / 'src'), '-I' + str(directory), str(ROOT / HARNESS), '-o', str(binary)]
        if xbe:
            command.append('-DMATRIX_ORIGINAL_CHECK')
        if timing:
            runtime = ('src/runtime/source_runtime_memory.cpp', 'src/runtime/source_runtime_snapshot_bytes.cpp',
                       'src/assets/cache_file_snapshot.cpp')
            command.extend(('-DMATRIX_RUNTIME_TIMING', '-ffunction-sections', '-fdata-sections',
                            '-Wl,--gc-sections', *(str(ROOT / path) for path in runtime)))
            files.extend(runtime)
        if sanitizers:
            command.extend(('-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer'))
        subprocess.run(command, check=True, timeout=240)
        report.update(compiler_command=command, source_sha256={path: digest(ROOT / path) for path in files})
        env = {k: v for k, v in os.environ.items() if k not in (
            'HALO2_REFERENCE_MATRIX_LEAVES', 'HALO2_VERIFY_MATRIX_LEAVES', 'HALO2_CENSUS_NATIVE_BRIDGES',
            COUNTS, REFERENCE)}
        for mode in ('grouped', 'scalar'):
            result = subprocess.run([binary, *fixture], capture_output=True, text=True, timeout=120,
                                    env={**env, COUNTS: '1', REFERENCE: '1' if mode == 'scalar' else ''})
            if result.returncode:
                raise RuntimeError(result.stderr[-5000:])
            row = json.loads(result.stdout)
            grouped, scalar = map(int, re.fullmatch(
                r'Native matrix inputs: grouped=(\d+) scalar=(\d+)\s*', result.stderr).groups())
            if (grouped, scalar) != (row['grouped'], row['scalar']) or (mode == 'grouped') != bool(grouped):
                raise ValueError(f'Unexpected matrix admissions in {mode}: {row} {result.stderr}')
            report[mode] = row
        if timing:
            report['direct_page_microbenchmark'] = benchmark(binary, env)
        report['passed'] = True
        return report


class MatrixInputTests(unittest.TestCase):
    def test_live_matrix_inputs(self):
        validate()


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--prepared', type=Path)
    parser.add_argument('--xbe', type=Path)
    parser.add_argument('--sanitizers', action='store_true')
    parser.add_argument('--benchmark', action='store_true')
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    summary = validate(args.compiler, args.prepared, args.xbe, args.sanitizers, args.benchmark)
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(summary, indent=2) + '\n')
    print(json.dumps({k: v for k, v in summary.items() if k in ('grouped', 'scalar', 'direct_page_microbenchmark')}))
