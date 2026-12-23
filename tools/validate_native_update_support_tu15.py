#!/usr/bin/env python3
"""Check relocated TU1.5 damage and vehicle owners on their source ABIs."""
import argparse
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

import native_frame_update_support as binding
import native_world_float_control_replacements as control
from specialize_native_operands import specialize


ROOT = Path(__file__).resolve().parents[1]
TEST = ROOT / 'tests/native_tu15_update_support_tests.cpp'
DAMAGE = ROOT / 'src/gameplay/units/source_damage_delivery_runtime_generated.cpp'
MATH = ROOT / 'src/physics/vehicles/physics_vehicle_motion_math_generated.cpp'
PHANTOM = ROOT / 'src/physics/physics_phantom_world_tu15_generated.cpp'


def vehicle_sites():
    table = re.search(r'constexpr std::array<Binding,\d+> vehicle_sites=\{\{.*?\}\};',
                      PHANTOM.read_text(), re.S)[0]
    raw = MATH.read_text()
    header = (ROOT / 'src/physics/runtime/native_tu15_update_support.hpp').read_text()
    for key, array in (('183c50', 'query_sites'), ('32e3f8', 'remainder_sites')):
        pcs = re.findall(r's\.services\.instruction\(0x([0-9a-f]+)u\)', binding.body(raw, key)[0])
        matched = re.search(rf'Word {array}\[\]\{{(.*?)\}};', header, re.S)[1]
        if pcs != re.findall(r'0x([0-9a-f]+)', matched):
            raise ValueError(f'Incomplete vehicle remap authentication at {key}')
    return table.replace('array<Binding,', 'array<PhysicsInstructionRemapTu15::Binding,')


def emit_unit(source, names, namespace):
    raw = source.read_text()
    installed, _ = specialize(raw)
    selector = re.search(r'^std::uint32_t selected\([^\n]+', raw, re.M)[0]
    code = [f'namespace {namespace} {{', selector]
    if source == DAMAGE:
        branch = re.search(r'^std::uint32_t canonical_branch\([^\n]+', raw, re.M)[0]
        if '159ef0' in binding.install(raw.replace(branch, ''), raw)[1]:
            raise ValueError('Missing class resolver accepted')
        code += [branch, re.search(r'^struct ObservedDamageState .*?\n\};', raw, re.M | re.S)[0],
                 binding.OBSERVATION, re.search(r'^__m128 damage_mulss\(.*?\n\}', raw, re.M | re.S)[0]]
    else:
        code.append('using namespace halo2::physics_vehicle_motion_math_detail;')
    if binding.install(raw.replace(selector, ''), raw)[1]:
        raise ValueError('Missing source address map accepted')
    for key in names:
        origin = binding.body(raw, key)[0]
        mutated = raw.replace(origin, origin.replace('s.', 'z.', 1))
        if key in binding.install(mutated, raw)[1] or key in binding.install(raw, mutated)[1]:
            raise ValueError(f'Changed source or prepared {key} admitted')
        ref = binding.reference(key, origin)
        if ref not in installed:
            raise ValueError(f'{key} not installed through production specialization')
    for suffix, text in [('original', raw), ('candidate', installed)]:
        code.append(f'namespace {suffix} {{')
        if source == MATH:
            for name in control.ENTRIES:
                child = control.body(text, 'math', name)[0]
                if name in ('327855', '327866'):
                    start = child.index('\n')
                    child = child[:start] + f'\n    child_entry(s,0x{name}u);' + child[start:]
                code.append(child)
        for key in names:
            body = binding.body(text, key)[0]
            if source == DAMAGE:
                start = body.index('\n')
                body = body[:start] + '\n    s.selected_observation_pcs = policy & 1;' + body[start:]
            if suffix == 'candidate':
                ref = binding.reference(key, binding.body(raw, key)[0])
                body = body.replace('static void run_', 'static bool run_', 1)
                body = body.replace(ref, 'REPLAY').replace('return;', 'return true;').replace('REPLAY', ref)
                body = body.replace('case 0xffffffffu:break;', 'case 0xffffffffu:return false;')
                body = body.replace(' == 0)return true;', ' == 0)return true;else return false;')
            code.append(body)
        code.append('}')
    code.append('}')
    return '\n'.join(code)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cases', type=int, default=512)
    parser.add_argument('--report', type=Path)
    parser.add_argument('--sanitize', action='store_true')
    args = parser.parse_args()
    if not os.environ.get('HALO2_TEST_SCRATCH') or args.cases < 32:
        parser.error('Run through tools/run_test.py with at least 32 cases')
    paths = (TEST, DAMAGE, MATH, PHANTOM, Path(binding.__file__), Path(control.__file__), Path(__file__),
             ROOT / 'src/physics/runtime/native_tu15_update_support.hpp',
             ROOT / 'src/physics/runtime/physics_instruction_remap_tu15.hpp',
             ROOT / 'src/physics/runtime/native_tu15_world_float_controls.hpp',
             ROOT / 'src/gameplay/players/native_tu15_player_factor.hpp',
             ROOT / 'src/gameplay/players/native_tu15_player_factor_systems.hpp',
             ROOT / 'src/physics/runtime/native_tu15_move_queries.hpp',
             ROOT / 'tests/native_tu15_frame_misc_harness.hpp', ROOT / 'tests/native_tu15_update_query_harness.hpp')
    hashes = {str(path.relative_to(ROOT)): sha256(path.read_bytes()).hexdigest() for path in paths}
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as scratch:
        work = Path(scratch)
        (work / 'support.inc').write_text(vehicle_sites() + '\n' +
                                          emit_unit(DAMAGE, ['da150', '159ef0'], 'damage') + '\n' +
                                          emit_unit(MATH, ['183c50', '32e3f8'], 'vehicle'))
        binary = work / 'update_support'
        flags = [os.environ.get('CXX', 'c++'), '-std=c++20', '-O2', '-fno-fast-math',
                 '-ffp-contract=off', '-frounding-math', '-Iinclude', '-Isrc']
        if args.sanitize:
            flags += ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
        subprocess.run([*flags, '-I' + scratch, TEST, '-o', binary], cwd=ROOT, check=True)
        env = os.environ.copy()
        for key in ('HALO2_REFERENCE_UPDATE_SUPPORT', 'HALO2_VERIFY_UPDATE_SUPPORT',
                    'HALO2_REFERENCE_WORLD_FLOAT_CONTROLS', 'HALO2_CENSUS_NATIVE_BRIDGES'):
            env.pop(key, None)
        results = {}
        for mode in ('normal', 'verify', 'census', 'reference'):
            output = subprocess.run([binary, str(args.cases), mode], cwd=work, env=env,
                                    text=True, stdout=subprocess.PIPE, check=True).stdout
            results[mode] = json.loads(output)
            print(mode, output.strip())
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(dict(flags=flags, sha256=hashes, cases=args.cases, results=results),
                                          indent=2, sort_keys=True) + '\n')


if __name__ == '__main__':
    main()
