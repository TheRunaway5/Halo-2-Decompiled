#!/usr/bin/env python3
"""Compare original callback frames against their production bindings via tools/run_test.py."""
import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

import native_frame_phantom as phantom
import native_frame_death_bodies as death_bodies
import native_frame_scene_callbacks as scene_callbacks
import native_frame_update_callbacks as update_callbacks
import native_frame_update_bodies as update_bodies
from native_execution_report import decode_manifest

ROOT = Path(__file__).resolve().parents[1]
TEST = ROOT / 'tests/native_tu15_frame_callbacks_tests.cpp'
PHANTOM = ROOT / 'src/physics/physics_phantom_world_tu15_generated.cpp'
VEHICLE = ROOT / 'src/physics/vehicles/physics_vehicle_constraint_cleanup_tu15_generated.cpp'
INPUTS = (TEST, PHANTOM, VEHICLE, Path(__file__), Path(phantom.__file__),
          ROOT / 'src/physics/runtime/native_tu15_frame_callbacks.hpp',
          ROOT / 'src/physics/runtime/native_tu15_frame_phantom.hpp',
          ROOT / 'src/physics/runtime/physics_instruction_remap_tu15.hpp',
          ROOT / 'src/physics/runtime/native_tu15_frame_world_queries_boundary.hpp',
          ROOT / 'tests/native_tu15_movement_differential.hpp',
          ROOT / 'tests/native_tu15_frame_misc_harness.hpp')
SCENE = ROOT / 'src/rendering/renderer/source_scene_device_constructor_tu15_generated.cpp'
ENGINES = ROOT / 'src/gameplay/multiplayer/source_multiplayer_engines_tu15_generated.cpp'
SANDBOX = ROOT / 'src/gameplay/objects/source_sandbox_special_tu15_generated.cpp'
SCENE_UNITS = {'Scene': SCENE, 'Engine': ENGINES, 'Sandbox': SANDBOX}
LIVE_SUPPORT = ROOT / 'src/physics/physics_live_support_tu15_generated.cpp'
UPDATE_TEST = ROOT / 'tests/native_tu15_frame_update_callbacks_tests.cpp'
BODY_TEST = ROOT / 'tests/native_tu15_frame_update_bodies_tests.cpp'
LIVE_TESTS = {'Update': (UPDATE_TEST, update_callbacks), 'Bodies': (BODY_TEST, update_bodies)}
DEATH = ROOT / 'src/gameplay/units/death_cycle_runtime_tu15_generated.cpp'
DEATH_TEST = ROOT / 'tests/native_tu15_frame_death_constraints_tests.cpp'
DEATH_INPUTS = (DEATH, DEATH_TEST, Path(death_bodies.__file__),
                ROOT / 'tests/native_tu15_frame_death_unit_fixtures.hpp',
                ROOT / 'include/halo2/source_first_person_action_tu15.hpp',
                ROOT / 'src/physics/runtime/native_tu15_frame_update_agents.hpp',
                ROOT / 'src/physics/runtime/native_tu15_packed_sse.hpp',
                *(ROOT / 'src' / path for path in death_bodies.INCLUDES))
UPDATE_INPUTS = (LIVE_SUPPORT, UPDATE_TEST, BODY_TEST, Path(update_callbacks.__file__), Path(update_bodies.__file__),
                 ROOT / 'src/physics/runtime/native_tu15_packed_sse.hpp',
                 *(ROOT / 'src' / path for path in update_callbacks.INCLUDES + update_bodies.INCLUDES))
INPUTS += (Path(scene_callbacks.__file__), ROOT / 'include/halo2/detail/native_tu15_cache_reference_range.hpp',
           *(SCENE_UNITS[k] for k in scene_callbacks.ACTIVE),
           *(ROOT / 'src' / rel for kind, rel, _, _ in scene_callbacks.UNITS.values()
             if kind in scene_callbacks.ACTIVE))


def hashes(owner=None):
    inputs = INPUTS
    if owner in LIVE_TESTS:
        inputs += UPDATE_INPUTS
    elif owner == 'Death':
        inputs += DEATH_INPUTS
    return {str(p.relative_to(ROOT)): phantom.digest(p.read_text()) for p in inputs}


def command(*args):
    return subprocess.run(args, check=True, cwd=ROOT, text=True, stdout=subprocess.PIPE).stdout


def accounting(unit, prepared, scratch, compiler, owners=None):
    def instrument(source):
        alias = scratch / 'accounting.cpp'
        report = scratch / 'accounting.json'
        command(sys.executable, '-B', 'tools/instrument_native_execution.py', '--root', ROOT,
                '--canonical', unit, '--source', source, '--output', alias, '--manifest', report)
        if source == prepared:
            for path in (source, alias):
                command(compiler, '-std=c++20', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                        '-Iinclude', '-Isrc', '-fsyntax-only', path)
        manifest = decode_manifest(report.read_text())
        return {row['symbol']: row['literal_sites'] for row in manifest['functions']}
    raw = instrument(unit)
    checked = instrument(prepared)
    # World units also contain independent wrappers and reference functions
    # emitted by the stock specializer. Check each installed callback itself
    # against its canonical symbol. MathState only has this one preparation.
    if owners is None and raw != checked:
        raise ValueError('Changed literal measurement sites ' + unit.name)
    sites = {}
    for key in owners or raw:
        if (owners is not None and not raw.get(key)) or raw[key] != checked.get(key):
            raise ValueError(f'Changed literal measurement sites {unit.name} {key}')
        sites[key] = raw[key]
    return dict(canonical_functions=len(raw), canonical_sites=sum(raw.values()),
                prepared_functions=len(checked), prepared_sites=sum(checked.values()),
                compared_sites=sites if owners is not None else 'all')


def world_fixtures(scratch, args, cases, bodies, pins, production):
    targets = set()
    spill = ''
    update = args.owner in LIVE_TESTS
    death = args.owner == 'Death'
    units = {args.owner: LIVE_SUPPORT} if update else {'Death': DEATH} if death else SCENE_UNITS
    for owner, unit in units.items():
        if (not update and not death and owner not in scene_callbacks.ACTIVE) or args.owner and owner != args.owner:
            continue
        raw = unit.read_text()
        output = scratch / unit.name
        if update:
            prep = ['tools/specialize_native_operands.py', '--bind-live-support-native-entries',
                    '--bind-bsp-contact-visit', '--bind-tu15-crc32-external-parent']
        elif death:
            prep = ['tools/specialize_native_operands.py']
        elif owner == 'Engine':
            prep = ['tools/specialize_native_operands.py', '--bind-stock-hostility-children', '--bind-file-seek']
        else:
            prep = ['tools/native_object_lookup_production.py', '--specialize']
        command(sys.executable, '-B', *prep, '--source', unit, '--output', output)
        prepared = output.read_text()
        receipt = json.loads(output.with_suffix('.operands.json').read_text())
        if receipt['canonical_sha256'] != phantom.digest(raw) or receipt['specialized_sha256'] != phantom.digest(prepared):
            raise ValueError('Changed prepared receipt ' + unit.name)
        owners = LIVE_TESTS[owner][1].PINS if update else death_bodies.PINS if death else {
            name: spec for name, spec in scene_callbacks.PINS.items() if spec[0] == owner}
        if args.syntax:
            expected = update_callbacks.PINS | update_bodies.PINS if update else owners
            production[unit.name] = accounting(unit, output, scratch, args.compiler, expected)
        selector, = re.findall(r'^std::uint32_t selected\([^\n]+', raw, re.M)
        selected = dict(re.findall(r'case 0x(\w+)u:return 0x(\w+)u;', selector))
        if update:
            helper, = re.findall(r'^std::uint32_t canonical_branch\([^\n]+', raw, re.M)
            if phantom.digest(helper) != update_callbacks.BRANCH:
                raise ValueError('Changed LiveSupport branch map')
            if '243dc0' in owners:
                for op in ('native_fcos', 'native_fsin'):
                    routine, = re.findall(rf'^long double {op}\(.*?\n\}}', raw, re.M | re.S)
                    helper += '\n' + routine
        else:
            helper = raw[raw.index('std::uint32_t native_single_spill('):raw.index('std::uint64_t native_double_spill(')]
        if spill and helper != spill:
            raise ValueError('Inconsistent x87 spill')
        spill = helper
        for name, pin in owners.items():
            _, method, raw_hash, prepared_hash = pin
            if name not in receipt.get('native_frame_owners', {}):
                raise ValueError('Missing prepared registration ' + name)
            original = scene_callbacks.body(raw, name)
            installed = scene_callbacks.body(prepared, name)
            signature = f'static void run_{name}(WorldState &s) {{'
            suffix = installed.index('\n    }\n') + 7
            tail = installed[suffix:]
            current = signature + '\n' + tail
            binder = death_bodies.bind if death else scene_callbacks.binding
            if death and name == '16b736':
                current = current.replace('L16b736: s.instruction_literal(', 's.instruction_literal(', 1)
            for _, resume, _ in scene_callbacks.routes(current):
                if resume is not None and f'L{resume}:' not in original:
                    current = re.sub(rf'^L{resume}: ', '', current, count=1, flags=re.M)
            if binder(original, current, name, pin) != installed:
                raise ValueError('Changed callback prefix ' + name)
            for changed, test in ((original + ' ', current), (original, current + ' ')):
                try:
                    binder(changed, test, name, pin)
                except ValueError:
                    continue
                raise ValueError('Accepted callback mutation ' + name)
            prefix = installed[:suffix].replace(signature, f'bool candidate_{name}(WorldState &s) {{', 1)
            prefix = prefix.replace('case 0: return;', 'case 0: return true;')
            prefix = prefix.replace('case 0xffffffffu: break;', 'case 0xffffffffu: return false;')
            candidate = prefix + tail.replace('return;', 'return true;')
            authority = original.replace(signature, f'void authority_{name}(WorldState &s) {{', 1)
            authority = re.sub(r'selected\(0x(\w+)u,s.image\)', lambda m: '0x' + selected[m[1]] + 'u', authority)
            targets.update(re.findall(r'run_(\w+)\(s\)', original))
            bodies += [authority, candidate]
            if name == '283450':
                bodies.append('void relocated_reference(WorldState &s) {\n' + tail)
            cases.append(f'case 0x{name}u: return qualify(entry, count, authority_{name}, candidate_{name});')
            callbacks = tuple(scene_callbacks.routes(current))
            pins[name] = dict(method=method, continuation_sites=[i[1] for i in callbacks if i[1] is not None],
                              sites=len(scene_callbacks.SITE.findall(current)), body_sha256=[raw_hash, prepared_hash])
            if death and name == '16b736':
                pins[name]['entry_observer'] = name
                pins[name]['continuation_sites'].append(name)
            if any(i[1] is None for i in callbacks):
                # Tail calls have no parent continuation. The fixture
                # can switch tracing at the target's first instruction.
                pins[name]['tail_targets'] = [{'31ec50': '325af0', '325ab2': '735190', '180470': '243dc0'}[pc]
                                              for pc, resume, _ in callbacks if resume is None]
            if name == '3181e0':
                # AND EAX,7FFFFFFF clears SF and OF. JGE is therefore
                # unconditional and the 3182FF growth call cannot execute.
                # Retain the edge, its receipt and its accounting sites.
                if ('s.flags.logic((s.reg(0,4,0))&(0x7fffffffu),4)' not in original or
                        '0x3182edu);} if(s.flags.sf==s.flags.of)goto L318307;' not in original):
                    raise ValueError('Changed 3182FF unreachable edge proof')
                pins[name]['unreachable'] = {'318304': '3182E8 clears SF and OF, so 3182ED always branches'}
    stubs = [f'void run_{target}(WorldState& s) {{ child(s, 0x{target}u); }}' for target in sorted(targets)]
    bodies[:0] = [spill, *stubs]


def fixtures(scratch, args):
    cases, bodies, pins, targets, production = [], [], {}, set(), {}
    for unit in (() if args.owner and args.owner != 'Phantom' else (PHANTOM, VEHICLE)):
        raw = unit.read_text()
        output = scratch / unit.name
        command(sys.executable, '-B', 'tools/native_frame_phantom.py',
                '--source', unit, '--output', output)
        prepared = output.read_text()
        receipt = json.loads(output.with_suffix('.operands.json').read_text())
        if receipt['canonical_sha256'] != phantom.digest(raw) or receipt['specialized_sha256'] != phantom.digest(prepared):
            raise ValueError('Changed prepared receipt ' + unit.name)
        try:
            phantom.install(raw + ' ')
        except ValueError:
            pass
        else:
            raise ValueError('Unauthenticated callback image ' + unit.name)
        if args.syntax:
            production[unit.name] = accounting(unit, output, scratch, args.compiler)
        for name, method in receipt['native_frame_owners'].items():
            original = phantom.body(raw, name)
            installed = phantom.body(prepared, name)
            signature = f'void run_{name}(MathState &s) {{'
            suffix = installed.index('\n    }\n') + 7
            prefix = installed[:suffix].replace(signature, f'bool candidate_{name}(MathState &s) {{', 1)
            prefix = prefix.replace('case 0: return;', 'case 0: return true;')
            prefix = prefix.replace('case 0xffffffffu: break;', 'case 0xffffffffu: return false;')
            candidate = prefix + installed[suffix:].replace('return;', 'return true;')
            authority = original.replace(signature, f'void authority_{name}(MathState &s) {{', 1)
            targets.update(re.findall(r'run_(\w+)\(s\)', original))
            bodies += [authority, candidate]
            cases.append(f'case 0x{name}u: return qualify(entry, count, authority_{name}, candidate_{name});')
            pins[name] = dict(method=method, continuation_sites=[i[1] for i in phantom.routes(original)],
                              sites=len(phantom.SITE.findall(original)), body_sha256=phantom.digest(original))
            if name == '1903a0':
                # Extract the actual Phantom vehicle adapter and verify the
                # full sorted table, including every interior reference PC.
                vehicle_sites, = re.findall(
                    r'constexpr std::array<Binding,16402> vehicle_sites=\{\{([\s\S]+?)\n\}\};',
                    PHANTOM.read_text())
                rows = [(int(a, 16), int(b, 16)) for a, b in re.findall(
                    r'\{0x(\w+)u,0x(\w+)u\}', vehicle_sites)]
                keys = [int(site, 16) for _, site, _ in phantom.SITE.findall(original)]
                if len(rows) != 16402 or rows != sorted(rows) or len(dict(rows)) != len(rows):
                    raise ValueError('Changed Phantom vehicle mapping')
                selected = [(k, v) for k, v in rows if keys[0] <= k <= keys[-1]]
                if selected != [(k, k) for k in keys]:
                    raise ValueError('Inexact vehicle reference map')
                pins[name]['mapped_sites'] = len(selected)
                bodies.append('constexpr PhysicsInstructionRemapTu15::Binding vehicle_sites[]{' +
                              ''.join(f'{{0x{k:x}u,0x{v:x}u}},' for k, v in selected) + '};')
    stubs = [f'void run_{target}(MathState& s) {{ child(s, 0x{target}u); }}' for target in sorted(targets)]
    world_fixtures(scratch, args, cases, bodies, pins, production)
    if not pins:
        raise ValueError('No callbacks selected')
    (scratch / 'callbacks.inc').write_text('\n'.join(stubs + bodies))
    (scratch / 'callback_cases.inc').write_text('\n'.join(cases))
    (scratch / 'callback_entries.inc').write_text(','.join('0x' + name for name in pins))
    return pins, production


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cases', type=int, default=96)
    parser.add_argument('--owner', choices=('Phantom', *SCENE_UNITS, *LIVE_TESTS, 'Death'),
                        help='Default tests the five scene and physics units. Death and LiveSupport have separate fixtures.')
    parser.add_argument('--syntax', action='store_true')
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--compiler', default=os.environ.get('CXX', 'c++'))
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    if not os.environ.get('HALO2_TEST_SCRATCH') or args.cases < 1:
        parser.error('Run via tools/run_test.py with positive case count')
    update = args.owner in LIVE_TESTS
    test = LIVE_TESTS[args.owner][0] if update else DEATH_TEST if args.owner == 'Death' else TEST
    before = hashes(args.owner)
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as path:
        scratch = Path(path)
        pins, production = fixtures(scratch, args)
        flags = ['-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math']
        if '283450' in pins:
            flags += ['-DCHECK_RELOCATED_CACHE']
        if '1903a0' in pins:
            flags += ['-DCHECK_VEHICLE_REMAP']
        if args.sanitize:
            flags += ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
        binary = scratch / 'callbacks'
        compile_args = [args.compiler, *flags, '-Iinclude', '-Isrc', '-I' + path, str(test.relative_to(ROOT)),
                        '-o', str(binary)]
        command(*compile_args)
        env = os.environ.copy()
        for key in ('HALO2_REFERENCE_FRAME_CALLBACKS', 'HALO2_CENSUS_NATIVE_BRIDGES'):
            env.pop(key, None)
        out = subprocess.check_output([str(binary), str(args.cases)], cwd=scratch, env=env, text=True)
        rows = [json.loads(line) for line in out.splitlines()]
        if [r['entry'] for r in rows] != list(pins):
            raise RuntimeError('Incomplete callback entry group')
        for row in rows:
            if row['entry'] == '1903a0' and (not row['mapped_comparisons'] or
                    row['invalid_maps'] != pins['1903a0']['mapped_sites'] * 2):
                raise RuntimeError('Incomplete Phantom vehicle remap validation')
            if row['faults'] != sum(row[k] for k in ('read_faults', 'write_faults', 'observers', 'children')):
                raise RuntimeError('Unexpected callback fault at ' + row['entry'])
        if args.cases >= 24:
            for row in rows:
                expected = set(pins[row['entry']]['continuation_sites'])
                expected.update(pins[row['entry']].get('tail_targets', ()))
                expected.difference_update(pins[row['entry']].get('unreachable', {}))
                if expected != set(row['resumed']):
                    raise RuntimeError(f'Changed callback continuations at {row["entry"]} '
                                       f'{expected.symmetric_difference(row["resumed"])}')
        print(len(rows), 'owners,', sum(r['compared'] for r in rows), 'comparisons,',
              sum(r['faults'] for r in rows), 'faults,', sum(len(r['resumed']) for r in rows),
              'continuations,', sum(r['traces'] for r in rows), 'full traces')
    if hashes(args.owner) != before:
        raise RuntimeError('Callback inputs changed during verification')
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(dict(
            passed=True, cases=args.cases, source_sha256=before, body_pins=pins, accounting=production,
            compiler=command(args.compiler, '--version').splitlines()[0],
            command=[s.replace(path, '@SCRATCH@') for s in compile_args], results=rows), indent=2) + '\n')


if __name__ == '__main__':
    main()
