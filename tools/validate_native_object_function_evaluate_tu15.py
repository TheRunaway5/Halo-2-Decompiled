#!/usr/bin/env python3
"""Compare the exact BC8F0 native frame and retained LiveSupport source."""

import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import sys

import native_object_function_evaluate_replacements as binding
import native_object_function_scalar_replacements as scalar
import native_object_type_query_replacements as type_query
from specialize_native_operands import specialize


ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'src/physics/physics_live_support_tu15_generated.cpp'
HEADER = ROOT / 'src/gameplay/objects' / binding.BASENAME
TEST = ROOT / 'tests/native_tu15_object_function_evaluate_tests.cpp'
CHILDREN = {'10fb70': 'cache', '10de40': 'type', '13e670': 'curve', 'bcb70': 'scale'}


def fixture_source(original, retained, compiled, *, literal):
    functions = {name: scalar.complete_body(original, name) for name in CHILDREN}
    functions['10de40'] = type_query.canonical_body(functions['10de40'])
    functions['bcb70'] = scalar.ordered_shifts(scalar.canonical_body(functions['bcb70']), False)
    if literal:
        functions = {name: binding.DIRECT.sub(r's.instruction_literal(\1);', text) for name, text in functions.items()}
    helpers = re.findall(r'^std::uint32_t sign_extend[^\n]+\{.*?^\}', original, re.M | re.S)
    if len(helpers) != 1:
        raise ValueError('Missing generated child sign extension helper')
    lines = ['namespace ' + ('prepared' if literal else 'direct') + ' {']
    lines += [f'static void run_{name}(WorldState&);' for name in CHILDREN | {'bc8f0': ''}]
    lines += [
        'void run_13de70(WorldState&) { throw std::runtime_error("Fixture reached an unprovided authored curve"); }',
        'void dispatch(WorldState&, std::uint32_t, std::uint32_t, bool) {',
        '    throw std::runtime_error("Fixture reached an unprovided type callback");',
        '}',
        helpers[0],
    ]
    for name, text in functions.items():
        lines.append(text.replace(f'run_{name}(', f'real_{name}(', 1))
    for name, label in CHILDREN.items():
        lines += [f'static void run_{name}(WorldState& state) {{',
                  f'    child_event(state, 0x{name}u);',
                  f'    if (memory(state).fixture.real_children) real_{name}(state);',
                  f'    else test_{label}(state);', '}']
    sites = binding.DIRECT.findall(binding.body(original))
    lines += [retained.replace('run_bc8f0(', 'retained_bc8f0(', 1), compiled,
              'constexpr std::array parent_sites{' + ','.join(sites) + '};', '}']
    return '\n'.join(lines) + '\n'


def command_result(command, env=None):
    proc = subprocess.run(command, text=True, capture_output=True, env=env, timeout=360)
    if proc.returncode:
        print(proc.stdout[-5000:], end='', file=sys.stderr)
        print(proc.stderr[-8000:], end='', file=sys.stderr)
        raise subprocess.CalledProcessError(proc.returncode, command)
    return proc.stdout


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    if 'HALO2_TEST_SCRATCH' not in os.environ:
        parser.error('Use tools/run_test.py')
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    report = {'passed': False, 'owned_scratch': str(scratch), 'retained_large_artifacts': []}
    try:
        original = SOURCE.read_text()
        raw = binding.body(original)
        bound, receipt = specialize(original)
        if binding.ENTRY not in receipt['native_spatial_owners'] or not bound.startswith(binding.INCLUDE):
            raise ValueError('LiveSupport specialization did not install BC8F0')
        prepared = binding.strip(bound)
        _, entries = binding.install(original, bound)
        assert entries == ['bc8f0'] and binding.install(original, prepared) == (bound, entries)
        assert scalar.installed_entries(bound) == ['bcb70']
        try:
            binding.install(original, prepared.replace('s.instruction_literal(0xbc8f0u);',
                                                       's.instruction_literal(0xbc8f1u);', 1))
        except ValueError:
            pass
        else:
            raise ValueError('BC8F0 binder admitted changed prepared ingress')
        direct = raw.replace(binding.HEADER, binding.HEADER + binding.BRIDGE.replace('<true>', '<false>'), 1)
        (scratch / 'bc8f0_direct.inc').write_text(fixture_source(original, raw, direct, literal=False))
        (scratch / 'bc8f0_literal.inc').write_text(fixture_source(original, binding.body(prepared), binding.body(bound), literal=True))
        binary = scratch / 'native-bc8f0'
        build = [args.compiler, '-std=c++20', '-O2', '-fno-fast-math', '-frounding-math', '-ffp-contract=off',
                 '-I'+str(scratch), *('-I'+str(ROOT / item) for item in ('src', 'include', 'tests')),
                 str(TEST), str(ROOT / 'src/rendering/effects/source_effect_compiled_symbols_tu15.cpp'), '-o', str(binary)]
        command_result(build)
        for label in ('native', 'rollback'):
            env = os.environ.copy()
            env.pop('HALO2_REFERENCE_OBJECT_FUNCTION_EVALUATE', None)
            env.pop('HALO2_CENSUS_NATIVE_BRIDGES', None)
            if label == 'rollback':
                env['HALO2_REFERENCE_OBJECT_FUNCTION_EVALUATE'] = '1'
            result = scratch / (label + '.json')
            command_result([str(binary), str(result)], env)
            report[label] = json.loads(result.read_text())
        report.update(passed=True, compiler=args.compiler, installed_entries=entries,
                      source_sha256=binding.digest(original), native_frame_sha256=binding.digest(HEADER.read_text()),
                      raw_body_sha256=binding.digest(raw), prepared_body_sha256=binding.digest(binding.body(prepared)),
                      prepared_sha256=receipt['specialized_sha256'], live_source_unchanged=SOURCE.read_text() == original)
    except Exception as error:
        report['error'] = str(error)
        raise
    finally:
        args.report.write_text(json.dumps(report, indent=2, sort_keys=True) + '\n')
    print(json.dumps(report, sort_keys=True))


if __name__ == '__main__':
    sys.exit(main())
