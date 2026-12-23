#!/usr/bin/env python3
"""Compare observed weapon births and their services to the TU1.5 bodies."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

import native_frame_death_bodies as death
import native_frame_effect_combat as combat
import native_effect_observer_unlink_17a4a0_replacements as unlink
import specialize_native_operands as specialize
import native_frame_effect_runtime as effects
import native_frame_move_contacts as contacts
import native_frame_misc_replacements as misc
import native_tu15_sse_test_oracle as sse
from validate_native_update_queries_tu15 import literal

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'src/gameplay/units/death_cycle_runtime_tu15_generated.cpp'
COMBAT = ROOT / 'src/gameplay/units/source_combat_action_tu15_generated.cpp'
TEST = ROOT / 'tests/native_tu15_firing_observer_tests.cpp'
SYMBOLS = ROOT / 'src/rendering/effects/source_effect_compiled_symbols_tu15.cpp'
LIVE = ROOT / 'src/physics/physics_live_support_tu15_generated.cpp'
PARTICLE = ROOT / 'src/rendering/effects/source_effect_particle_frame_tu15_generated.cpp'
WORLD = ROOT / 'src/runtime/source_map_world_support_tu15_generated.cpp'
QUEUE = ROOT / 'tests/native_tu15_move_contacts_tests.cpp'
PLACEMENT = ROOT / 'tests/native_tu15_update_common_tests.cpp'
AUTHORED = ROOT / 'tests/native_tu15_authored_function_bridge_tests.cpp'
RELATION = ROOT / 'tests/native_tu15_player_relation_tests.cpp'
OBSERVED = {
    '17bd40': 'effect_element',
    '17c370': 'effect_follow',
    '17ba50': 'effect_particle_frame_resolve_event_location_basis',
    '17c5c0': 'effect_activity',
    '17e100': 'role_check',
    'bcfe0': 'object_ancestry',
    '18bbc0': 'packed_color',
}
FIXTURES = {
    'parts': 'effect_parts', 'curve': 'particle_property',
    'inputs': 'effect_particle_frame_evaluate_particle_property_input',
    'events': 'effect_runtime',
    **{'inputs_' + key: name for key, name in OBSERVED.items()},
}
INPUTS = [SOURCE, TEST, SYMBOLS, COMBAT, Path(__file__), Path(death.__file__), Path(effects.__file__),
          Path(combat.__file__), Path(unlink.__file__), Path(specialize.__file__),
          ROOT / 'src' / combat.HEADER,
          ROOT / 'src/gameplay/units/native_tu15_frame_weapon_events.hpp',
          ROOT / 'src/rendering/effects/native_tu15_effect_observer_unlink_17a4a0.hpp',
          ROOT / 'src/physics/runtime/native_tu15_two_bone_solve.hpp',
          ROOT / 'src/physics/runtime/native_tu15_matrix_leaves.hpp',
          Path(effects.contact.__file__),
          *sorted((ROOT / 'src/gameplay/units').glob('native_tu15_effect_runtime*.hpp')),
          ROOT / 'include/halo2/native_weapon_effect_birth_color_observer.hpp',
          ROOT / 'src/rendering/effects/native_tu15_particle_birth_observer.hpp',
          ROOT / 'src/physics/runtime/native_tu15_move_contacts.hpp',
          ROOT / 'src/gameplay/units/native_tu15_observed_effect_owner.hpp',
          ROOT / 'src/gameplay/units/native_tu15_effect_follow_systems.hpp',
          LIVE, PARTICLE,
          ROOT / 'src/physics/runtime/native_tu15_object_ancestry.hpp',
          ROOT / 'src/rendering/effects/native_tu15_packed_color.hpp',
          ROOT / 'src/rendering/effects/native_tu15_packed_color_systems.hpp',
          ROOT / 'src/gameplay/units/native_tu15_role_check.hpp',
          ROOT / 'src/gameplay/units/native_tu15_effect_activity.hpp',
          ROOT / 'src/gameplay/units/native_tu15_effect_element.hpp',
          ROOT / 'src/gameplay/units/native_tu15_effect_follow.hpp',
          ROOT / 'src/rendering/effects/native_tu15_effect_particle_frame_resolve_event_location_basis.hpp',
          Path(misc.__file__),
          *(ROOT / f'tests/native_tu15_{name}_tests.cpp' for name in FIXTURES.values()),
          ROOT / 'tests/native_tu15_particle_birth_observer_fixture.hpp',
          ROOT / 'tests/native_tu15_movement_differential.hpp',
          ROOT / 'tests/native_tu15_frame_misc_harness.hpp']


def inputs(xbe):
    paths = list(INPUTS)
    if xbe:
        paths.extend([WORLD, QUEUE, PLACEMENT, AUTHORED, RELATION, Path(contacts.__file__),
                      Path(sse.__file__),
                      ROOT / 'src/physics/runtime/native_tu15_player_relation.hpp',
                      ROOT / 'src/physics/runtime/native_tu15_player_relation_systems.hpp',
                      ROOT / 'src/core/native_tu15_authored_function_bridge.hpp',
                      ROOT / 'src/audio/native_tu15_update_attached_sound.hpp',
                      ROOT / 'src/physics/runtime/native_tu15_update_common.hpp'])
    return {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest() for p in paths}


def authoring():
    # Share the authored records and varied child behavior of the owner
    # differentials. No production algorithm or oracle is generated from it.
    declarations = []
    for ns, name in FIXTURES.items():
        text = (ROOT / f'tests/native_tu15_{name}_tests.cpp').read_text()
        if ns == 'events':
            subset = text[text.index('namespace {'):text.index('template<class Original, class Candidate>')]
            subset = subset.replace('#include "effect_bodies.inc"', '') + '\n}'
        else:
            if ns.startswith('inputs_'):
                subset = text.split('using namespace frame_misc_harness;', 1)[1].split('namespace original {', 1)[0]
            else:
                subset = text[text.index('namespace {'):text.index('namespace original {')]
            if ns == 'curve':
                subset = 'namespace owner = halo2::native_particle_property_detail;\n' + subset
            if ns == 'inputs':
                subset = 'namespace logic = halo2::native_effect_particle_frame_evaluate_particle_property_input;\n' + subset
            begin = text.index('namespace {', text.index('namespace original {'))
            subset += text[begin:text.index('bool native(', begin)] + '\n}'
        declarations.append('namespace ' + ns + ' {\n' + subset + '\n}')
    return '\n'.join(declarations)


def service_inputs():
    queue = QUEUE.read_text()
    queue = queue[queue.index('namespace {'):queue.index('bool check_entry(')]
    queue = queue.replace('#include "move_contacts_bodies.inc"', '')
    placement = PLACEMENT.read_text()
    head = placement[placement.index('namespace {'):placement.index('void dispatch(')]
    head += placement[placement.index('Case fixture('):placement.index('    if (pc == 0x2b3e0)')]
    section = placement.split('    } else if (pc == 0x18f1a0) {', 1)[1].split('    } else if', 1)[0]
    authored = AUTHORED.read_text()
    case = authored[authored.index('namespace {'):authored.index('struct RouteEvidence')]
    case += authored[authored.index('constexpr std::uint32_t one'):authored.index('bool native(')]
    player = RELATION.read_text()
    relation = player[player.index('namespace {'):player.index('namespace original {')]
    relation += player[player.index('namespace {\nCase author'):player.index('bool native(')]
    return ('\n#define FIRING_SERVICES 1\n'
            '#include "audio/native_tu15_update_attached_sound.hpp"\n'
            '#include "core/native_tu15_authored_function_bridge.hpp"\n'
            '#include "physics/runtime/native_tu15_player_relation.hpp"\n'
            'namespace relation_inputs {\n' + relation + '\n}}\n'
            'namespace queue_inputs {\n' + queue + '\n}}\n'
            'namespace placement_inputs {\n' + head + section + '\nreturn c;\n}}}\n'
            'namespace function_inputs {\n' + case + '\n}}\n')


def services(xbe, entries, routes, code):
    # These bindings require the same exact scoped observer. A refused
    # native entry must fail the comparison even if its scalar fallback agrees.
    live = LIVE.read_text()
    world = WORLD.read_text()
    for name in ('13de70', '18f1a0'):
        if not misc.admitted(live, name):
            raise ValueError('Missing firing service ' + name)
    owned = misc.body(live, '13de70')
    reference = misc.reference('13de70', owned)
    clamp = misc.authored_clamp_reference(owned)
    # Compare the prefix and clamp individually. Log the exact jump table
    # continuation as well as the ABI, including cases handled by other owners.
    symbol = misc.reference_name('13de70')
    code.append('namespace authored_entries {\n'
                'constexpr Word canonical_branch(Word pc, SourcePhysicsContactImage){return pc;}\n'
                'constexpr Word selected(Word value, SourcePhysicsContactImage){return value;}\n'
                + reference + clamp + f'using Fn = decltype(&{symbol});\n'
                + f'constexpr Fn prefix = &{symbol};\nconstexpr auto clamp = &{symbol}_clamp;\n}}')
    for name, section in (('13de70', reference), ('13e0d2', clamp)):
        entries[name] = dict(source=effects.digest(owned[0]), reference=effects.digest(section), continuations=[])
        routes.append(f'check_entry(0x{name}, requested, original_{name}, candidate_{name});')

    # The standalone materialized functions use the same labels and original
    # child edges as the installed versions. Check the 15 scalar SSE register
    # pairs against the supplied original title update before comparing NaNs.
    for key in ('18f1a0', '18cdd0', '223b20', '1902e0_world', '1902e0_live'):
        name, _, owner = key.partition('_')
        helpers, sites = [], {}
        if name in ('18f1a0', '1902e0'):
            source = world if owner == 'world' else live
            owned = misc.body(source, name)
            installed, names = misc.install(source, source, [name])
            if names != [name]:
                raise ValueError('Missing firing binding ' + key)
            actual = misc.body(installed, name)[0]
            original, prefix = owned[0], misc.prefix(name, owned)
            direct = misc.children(name, owned, 'direct')
            after = misc.OWNERS[name]['continuations']
            if name == '1902e0':
                if misc.admitted(source.replace(original, original.replace('0x190329u', '0x19032au')), name):
                    raise ValueError('Changed player relation admitted')
                for pc in after:
                    if actual.count(f'L{pc}: ') != 1 or actual.count(f'goto L{pc};') != 1:
                        raise ValueError('Missing player continuation ' + pc)
                    try:
                        misc.retained(original.replace(f'instruction(0x{pc}u)', 'instruction(0u)'), name)
                    except ValueError:
                        continue
                    raise ValueError('Altered player continuation admitted')
                if owner == 'world':
                    helpers.append('constexpr Word selected(Word pc, SourcePhysicsContactImage){return pc;}')
            helpers.append(misc.reference(name, owned))
        else:
            original = contacts.authenticate(world, name)
            actual = contacts.body(contacts.install(world, world)[0], name)
            prefix = contacts.prefix(name, original)
            direct, _, _, after = contacts.calls(original)
            helpers.extend(['using queue_inputs::selected;', 'using queue_inputs::dispatch;'])
        if actual.count(prefix) != 1 or 'case 0xffffffffu:break;' not in prefix:
            raise ValueError('Missing bounded firing service ' + name)
        candidate = actual.replace(prefix, '', 1).replace('static void run_', 'bool candidate_', 1)
        candidate = candidate.replace('return;', 'return true;')
        prefix = prefix.replace('case 0u:return;', 'case 0u:return true;')
        prefix = prefix.replace('case 0xffffffffu:break;', 'case 0xffffffffu:return false;')
        candidate = literal(candidate.replace('{\n', '{\n' + prefix, 1))
        raw = effects.digest(original)
        if name == '18f1a0':
            original = sse.original_arithmetic(original, sse.authenticated_image(xbe), sites, 15)
        namespace = 'service_' + key
        stubs = [f'void run_{target}(WorldState& s) {{ service(s, 0x{target}); }}' for target in direct]
        code.append('\n'.join(['namespace ' + namespace + ' {', *stubs, *helpers,
                              original.replace('static void run_', 'void original_', 1), candidate, '}']))
        routes.append(f'check_entry(0x{name}, requested, {namespace}::original_{name}, '
                      f'{namespace}::candidate_{name}, "{key[len(name):]}");')
        entries[key] = dict(source=raw, installed=effects.digest(actual), continuations=after, sse=sites)


def observed(death_raw, death_installed, entries, routes, code):
    for name in OBSERVED:
        raw, installed = death_raw, death_installed
        if name in ('bcfe0', '18bbc0'):
            raw = (LIVE if name == 'bcfe0' else PARTICLE).read_text()
            installed, bound = misc.install(raw, raw, [name])
            if bound != [name]:
                raise ValueError('Missing observed leaf ' + name)
        found = misc.body(raw, name)
        actual = misc.body(installed, name)[0]
        prefix = misc.prefix(name, found)
        if actual.count(prefix) != 1:
            raise ValueError('Missing collector binding ' + name)
        # Expose admission without changing any child lambdas. A resumed
        # owner returns through the original suffix just as in production.
        candidate = actual.replace(prefix, '', 1).replace('static void run_', 'bool candidate_', 1)
        candidate = candidate.replace('return;', 'return true;')
        if name in misc.EFFECT_RETURNS:
            prefix = prefix.replace('case 0u:return;', 'case 0u:return true;')
            prefix = prefix.replace('case 0xffffffffu:break;', 'case 0xffffffffu:return false;')
        else:
            prefix = prefix.replace(')return;', ')return true;else return false;')
        ns = 'observed_' + name
        code.append(f'namespace {ns} {{')
        if name in ('bcfe0', '18bbc0'):
            # These two units have their own selectors. The collector
            # fixtures use TU1.5 literals, never death-cycle remappings.
            code.append('Word selected(Word pc, SourcePhysicsContactImage) { return pc; }')
        code.extend(f'void run_{k}(WorldState& s) {{ service(s, 0x{k}); }}'
                    for k in sorted(set(misc.DIRECT.findall(found[0]))))
        code.append(found[0].replace('static void run_', 'void original_', 1))
        code.append(misc.reference(name, found))
        code.append(candidate.replace('{\n', '{\n' + prefix, 1))
        code.append('}')
        routes.append(f'check_entry(0x{name}, requested, {ns}::original_{name}, {ns}::candidate_{name});')
        entries[name] = dict(source=effects.digest(found[0]), installed=effects.digest(actual),
                             continuations=misc.EFFECT_RETURNS.get(name, ()))


def weapon_services(raw, installed, entries, routes, code, xbe):
    # Exercise the installed unlink routine, including its push/pop
    # adapters and both child returns inside an active birth.
    original = effects.body(raw, '17a4a0')
    active = effects.body(installed, '17a4a0')
    if active.count(unlink.NAMESPACE + '::bridge(') != 1 or active.count('default: break;') != 1:
        raise ValueError('Missing unlink admission')
    code.append('namespace unlink_test {')
    code.append('void run_17a420(WorldState& s) { service(s, 0x17a420); }')
    code.append('void run_17a380(WorldState& s) { service(s, 0x17a380); }')
    code.append(original.replace('static void run_', 'void raw_', 1))
    # Raw PUSH eagerly decrements ESP. The existing hardware-qualified
    # TU1.5 suffix commits ESP and memory-operand flags only on success.
    # Compare both on normal paths, then use that suffix for access faults.
    body_start = active.index('s.instruction_literal(0x17a4a0u);')
    code.append('void original_17a4a0(WorldState &s) {\n' + active[body_start:])
    candidate = active.replace('static void run_', 'bool candidate_', 1)
    code.append(candidate.replace('return;', 'return true;').replace('default: break;', 'default: return false;'))
    code.append('}')
    routes.append('check_entry(0x17a4a0, requested, unlink_test::original_17a4a0, '
                  'unlink_test::candidate_17a4a0, "", unlink_test::raw_17a4a0);')
    entries['17a4a0'] = dict(source=effects.digest(original), installed=effects.digest(active),
                              continuations=effects.calls(original)[3])

    live = LIVE.read_text()
    original = effects.body(live, '145560')
    active, bound = specialize.install_leaves(live, original)
    if bound != ['145560']:
        raise ValueError('Missing marker leaf')
    marker = active.split('// BEGIN native leaf145560', 1)[1].split('// END native leaf145560', 1)[0]
    if marker.count('))return;') != 1:
        raise ValueError('Changed marker leaf interface')
    code.append('namespace matrix_test {')
    code.append('using M = SourcePhysicsContactMemory;')
    code.append(live[live.index('__m128 native_load_half('):live.index('long double native_fpatan(')])
    code.append('Word selected(Word pc, SourcePhysicsContactImage) { return pc; }')
    # A commutative SSE intrinsic can exchange two NaN operands. Execute
    # the original operand order for all 23 authenticated instructions.
    sites = {}
    code.append(sse.original_arithmetic(original, sse.authenticated_image(xbe), sites, 23))
    code.append('bool candidate(WorldState& s) {' + marker.replace('))return;', '))return true;') + 'return false;}')
    code.append('}')
    routes.append('check_entry(0x145560, requested, matrix_test::run_145560, matrix_test::candidate);')
    entries['145560'] = dict(source=effects.digest(original), installed=effects.digest(marker),
                            continuations=[], arithmetic=sites)

    source = COMBAT.read_text()
    code.append('namespace channel_test {')
    code.append(combat.helper(source, 'selected'))
    code.append('void run_16945e(WorldState& s) { service(s, 0x16945e); }')
    for key in ('169151', '16945e', '22ac90'):
        original = combat.authenticate(source, key)
        literal = combat.literal_operands(original)
        prepared = specialize.INSTRUCTION.sub(r's.instruction_literal(\1);', literal)
        active = combat.bind_owner(original, prepared, key, False)
        if key in combat.LIVE_CHANNELS:
            if literal != combat.body(live, key) or effects.digest(literal) != combat.LIVE_CHANNELS[key]:
                raise ValueError('Weapon channel copies no longer agree')
        prefix = combat.prefix(key, original)
        if active.count(prefix) != 1:
            raise ValueError('Missing weapon service admission')
        candidate = active.replace(prefix, '', 1).replace('static void run_', 'bool candidate_', 1)
        candidate = candidate.replace('return;', 'return true;')
        prefix = prefix.replace('case 0u:return;', 'case 0u:return true;')
        prefix = prefix.replace('case 0xffffffffu:break;', 'case 0xffffffffu:return false;')
        code.append(original.replace('static void run_', 'void original_', 1))
        code.append(candidate.replace('{\n', '{\n' + prefix, 1))
        routes.append(f'check_entry(0x{key}, requested, channel_test::original_{key}, channel_test::candidate_{key});')
        entries[key] = dict(source=effects.digest(original), installed=effects.digest(active),
                            continuations=effects.calls(original)[3])
    code.append('}')


def generate(path, compiler, syntax, xbe):
    raw = SOURCE.read_text()
    output = path / SOURCE.name
    subprocess.run([sys.executable, '-B', 'tools/specialize_native_operands.py', '--source', str(SOURCE),
                    '--output', str(output)], cwd=ROOT, check=True, stdout=subprocess.DEVNULL)
    installed = output.read_text()
    if syntax:
        subprocess.run([compiler, '-std=c++20', '-Wno-ignored-attributes', '-Isrc', '-Iinclude',
                        '-fsyntax-only', str(output)], cwd=ROOT, check=True)
    code = [effects.helper(raw, k) for k in ('selected', 'canonical_branch', 'native_single_spill')]
    routes, entries, targets = [], {}, set()
    for name in (*death.FIRING, '17d210', '17b1f0', '17b450', '176e70', '177f10',
                 '17b980', '17b9c0', '17d730', '250410', '251930', '2520a0',
                 '17a230', '17a420', '1c180', '17c6e0', '176a30', '176a20',
                 '17c6a0', '17aeb0', '250400', '2503f0', '250440'):
        original, actual = effects.body(raw, name), effects.body(installed, name)
        prefix = effects.prefix(name, original)
        if name in death.FIRING:
            prefix = prefix.replace('::bridge<', '::firing<')
            marker = re.search(r'    // BEGIN native (?:effect owner|frame misc) .*?    // END native [^\n]*\n',
                               actual, re.S)
            if not marker:
                raise ValueError('Missing generic owner ' + name)
            candidate = actual.replace(marker[0], '', 1)
            unbound = actual.replace(prefix, '', 1)
            for site in effects.calls(original)[3]:
                if f'\nL{site}: ' not in original:
                    unbound = unbound.replace(f'\nL{site}: ', '\n', 1)
            if death.firing_body(original, unbound, name) != actual:
                raise ValueError('Incorrect observed entry ' + name)
            for left, right in ((original + ' ', unbound), (original, unbound + ' ')):
                try:
                    death.firing_body(left, right, name)
                except ValueError:
                    continue
                raise ValueError('Accepted altered firing body ' + name)
        else:
            candidate = effects.bind(raw, actual, name, True, effects.helper(raw, 'selected'))
        direct, _, _, after = effects.calls(original)
        targets.update(direct)
        if candidate.count(prefix) != 1:
            raise ValueError('Missing active binding ' + name)
        candidate = candidate.replace(prefix, '', 1).replace('static void run_', 'bool candidate_', 1)
        candidate = candidate.replace('return;', 'return true;')
        prefix = prefix.replace('case 0u:return;', 'case 0u:return true;')
        prefix = prefix.replace('case 0xffffffffu:break;', 'case 0xffffffffu:return false;')
        code.append(original.replace('static void run_', 'void original_', 1))
        code.append(candidate.replace('{\n', '{\n' + prefix, 1))
        routes.append(f'check_entry(0x{name}, requested, original_{name}, candidate_{name});')
        entries[name] = dict(source=effects.digest(original), installed=effects.digest(actual),
                             continuations=after)
    stubs = [f'void run_{target}(WorldState& s) {{ service(s, 0x{target}); }}' for target in sorted(targets)]
    fixtures = authoring()
    observed(raw, installed, entries, routes, code)
    if xbe:
        weapon_services(raw, installed, entries, routes, code, xbe)
        fixtures += service_inputs()
        services(xbe, entries, routes, code)
    (path / 'firing_bodies.inc').write_text('\n'.join(stubs + code))
    (path / 'firing_owners.inc').write_text('\n'.join(routes))
    (path / 'firing_fixtures.inc').write_text(fixtures)
    return entries


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', default=os.environ.get('CXX', 'g++'))
    parser.add_argument('--cases', default=128, type=int)
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--syntax', action='store_true')
    parser.add_argument('--xbe', type=Path, help='Verify the LiveSupport and MapWorld firing services too')
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    if args.cases < 64 or not os.getenv('HALO2_TEST_SCRATCH'):
        parser.error('Use tools/run_test.py with at least 64 cases')
    before = inputs(args.xbe)
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as tmp:
        entries = generate(Path(tmp), args.compiler, args.syntax, args.xbe)
        binary = Path(tmp) / 'firing'
        flags = ['-std=c++20', '-fno-fast-math', '-ffp-contract=off', '-frounding-math']
        if args.sanitize:
            flags += ['-O1', '-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
        else:
            flags += ['-O2']
        command = [args.compiler, *flags, '-Isrc', '-Iinclude', '-I' + tmp,
                   str(TEST.relative_to(ROOT)), str(SYMBOLS.relative_to(ROOT)), '-o', str(binary)]
        subprocess.run(command, check=True, cwd=ROOT)
        try:
            output = subprocess.check_output([str(binary), str(args.cases)], cwd=tmp, text=True)
        except subprocess.CalledProcessError as error:
            print(error.output, file=sys.stderr)
            raise
        rows = [json.loads(row) for row in output.splitlines()]
        if [row['entry'] for row in rows] != list(entries):
            raise ValueError('Missing firing owner')
        for row in rows:
            if row['resumed'] != len(entries[row['entry']]['continuations']) or not row['faults']:
                raise ValueError('Incomplete firing differential: ' + str(row))
            if row['entry'] == '18bbc0' and row['full_stack_refusals'] != (args.cases + 1) // 16:
                raise ValueError('Missing full x87 stack refusal: ' + str(row))
        print(output, end='')
    if inputs(args.xbe) != before:
        raise ValueError('Firing inputs changed during validation')
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(dict(passed=True, cases=args.cases, hashes=before, pins=entries,
            syntax=args.syntax, xbe_sha256=sse.IMAGE_SHA256 if args.xbe else None,
            command=[s.replace(tmp, '@SCRATCH@') for s in command], results=rows,
            compiler=subprocess.check_output([args.compiler, '--version'], text=True).splitlines()[0]), indent=2) + '\n')


if __name__ == '__main__':
    main()
