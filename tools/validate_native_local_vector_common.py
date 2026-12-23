"""Build and verify the native local-vector owners in private storage."""
import argparse
from copy import deepcopy
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

from validate_native_object_scalar_transfer_tu15 import ROOT, STATS, UNITS, Xbe, sha
from validate_native_tu15_prt_helpers import PIN


def exercise(binary, fixture, env, report, controls, expected, counters, label):
    report['results'] = {}
    for control in ('', *controls):
        options = {'HALO2_' + control: '1'} if control else {}
        result = subprocess.run([binary, fixture], env={**env, STATS: '1', **options}, text=True,
                                capture_output=True, timeout=90)
        if result.returncode != 0:
            raise RuntimeError(f'{control} comparison exited {result.returncode}\n{result.stderr}')
        values = json.loads(result.stdout)
        lines = re.findall(rf'^Native {re.escape(label)}: (.+)$', result.stderr, re.MULTILINE)
        stats = [{k: int(v) for k, v in re.findall(r'(\w+)=(-?\d+)', line)} for line in lines]
        if values != {**expected, 'direct': 0 if control else expected['direct']} or stats != ([] if control else [counters]):
            raise ValueError(f'Unexpected {control} result {values}, {stats}')
        report['results'][control or 'direct'] = dict(comparison=values, counters=stats)


def reject_mutations(binary, rows, env, report):
    # Validate the comparison itself, including a single missed C1
    # direction and an otherwise correct store at the wrong PC.
    report['rejected'] = []
    for tag, error in [('rounding', 'Xbox vector state differs'),
                       ('instruction', 'Xbox vector ordered writes'),
                       ('register', 'Xbox vector state differs')]:
        altered = deepcopy(rows[0])
        if tag == 'rounding':
            altered['final_fp'][1] ^= 0x200
        elif tag == 'instruction':
            altered['writes'][0]['instruction'] += 1
        else:
            altered['final_gp'][1] ^= 1
        invalid = binary.parent / f'{tag}.json'
        invalid.write_text(json.dumps([altered]))
        result = subprocess.run([binary, invalid], env=env, text=True, capture_output=True, timeout=30)
        if result.returncode != 1 or error not in result.stderr:
            raise RuntimeError(f'{tag} control did not fail at the intended comparison {result.stderr}')
        report['rejected'].append(tag)


def validate(description, test, paths, bindings, cases, controls, expected, counters, label):
    def sources():
        return {name: sha(ROOT / name) for name in (
            *paths, 'tests/native_tu15_local_vector_common.hpp', 'tools/validate_native_local_vector_common.py',
            'src/physics/runtime/native_tu15_frame_tick.hpp', 'tools/observe_native_campaign_ai_vector_math_tu15.cpp')}

    parser = argparse.ArgumentParser(description=description)
    parser.add_argument('--xbe', type=Path, required=True)
    parser.add_argument('--report', type=Path)
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--sanitizers', action='store_true')
    args = parser.parse_args()
    if not os.environ.get('HALO2_TEST_SCRATCH'):
        parser.error('Run through tools/run_test.py')
    if sha(args.xbe) != PIN:
        raise ValueError('Expected the English TU1.5 executable')
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH')) as work:
        scratch = Path(work)
        report = dict(scratch=work, sanitizers=args.sanitizers, retained_large_artifacts=[], xbe_sha256=PIN,
                      source_sha256=sources(), owners=bindings())
        rows, report['physical'] = cases(Xbe(args.xbe), scratch)
        binary, fixture = scratch / 'check', scratch / 'cases.json'
        fixture.write_text(json.dumps(rows))
        command = [args.compiler, '-std=c++20', '-O1' if args.sanitizers else '-O2', '-fno-fast-math',
                   '-frounding-math', '-ffp-contract=off', '-ffunction-sections', '-fdata-sections',
                   '-Wl,--gc-sections', '-pthread', '-I' + str(ROOT / 'include'), '-I' + str(ROOT / 'src'),
                   '-I' + str(scratch), *(str(ROOT / path) for path in (test, *UNITS[:3])), '-o', str(binary)]
        if args.sanitizers:
            command.extend(('-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer'))
        subprocess.run(command, check=True, timeout=360)
        report['compiler_command'] = command
        env = {k: v for k, v in os.environ.items() if not k.startswith('HALO2_') or k == 'HALO2_TEST_SCRATCH'}
        exercise(binary, fixture, env, report, controls, expected, counters, label)
        reject_mutations(binary, rows, env, report)
        changed = [name for name, now in sources().items() if report['source_sha256'][name] != now]
        if sha(args.xbe) != PIN:
            changed.append('TU1.5 executable')
        if changed:
            raise ValueError('Inputs changed during comparison ' + ', '.join(changed))
    report['passed'] = not scratch.exists()
    if not report['passed']:
        raise RuntimeError('Local vector fixture was retained')
    if args.report:
        args.report.parent.mkdir(exist_ok=True, parents=True)
        args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report['results']['direct']))
