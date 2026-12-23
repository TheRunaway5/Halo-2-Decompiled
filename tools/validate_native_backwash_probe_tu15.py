#!/usr/bin/env python3
"""Compare TU1.5 sphere probes and original i386 execution under tools/run_test.py."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

import native_frame_backwash_probe as binding
import native_frame_backwash_update as features
import native_tu15_sse_test_oracle as oracle
import specialize_native_operands as specialize

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'src/gameplay/units/source_combat_action_tu15_generated.cpp'
TEST = ROOT / 'tests/native_tu15_backwash_probe_tests.cpp'
LIVE = ROOT / 'src/physics/physics_live_support_tu15_generated.cpp'
MAP = ROOT / 'src/runtime/source_map_world_support_tu15_generated.cpp'
AI = ROOT / 'src/campaign/ai/source_ai_frame_tu15_generated.cpp'
INPUTS = (SOURCE, TEST, LIVE, MAP, AI, Path(__file__), Path(binding.__file__), Path(binding.contact.__file__),
          Path(features.__file__),
          Path(binding.combat.__file__), Path(oracle.__file__), ROOT / 'src' / binding.HEADER,
          ROOT / 'tools/native_frame_effect_runtime.py', ROOT / 'tools/validate_native_tu15_prt_helpers.py',
          ROOT / 'tools/oracle_native_campaign_screen_lifecycle_tu15.py',
          ROOT / 'tools/observe_native_campaign_ai_vector_math_tu15.cpp',
          ROOT / 'src/gameplay/units/native_tu15_backwash_update.hpp',
          ROOT / 'src/gameplay/units/native_tu15_effect_runtime_call.hpp',
          ROOT / 'src/physics/runtime/native_tu15_move_contacts.hpp',
          ROOT / 'src/physics/runtime/native_tu15_move_unit.hpp',
          ROOT / 'src/physics/runtime/native_tu15_motion_call.hpp',
          ROOT / 'src/physics/runtime/native_tu15_object_tick.hpp',
          ROOT / 'src/physics/runtime/native_tu15_camera_instance_admission.hpp',
          ROOT / 'src/physics/runtime/native_tu15_camera_instance_bitmap.hpp',
          ROOT / 'src/physics/runtime/native_tu15_stack_probe_abi.hpp',
          ROOT / 'src/physics/runtime/native_tu15_affine_inverse.hpp',
          ROOT / 'src/physics/runtime/native_bsp_contact_tree.hpp',
          ROOT / 'src/physics/runtime/native_bsp_contact_branch.hpp',
          ROOT / 'src/physics/runtime/native_bsp_contact_visit.hpp',
          ROOT / 'src/physics/runtime/native_tu15_observed_segment_sphere.hpp',
          ROOT / 'include/halo2/detail/native_bsp_sphere_walk_layout.hpp',
          ROOT / 'tests/native_tu15_backwash_probe_replay.hpp',
          ROOT / 'tests/native_tu15_frame_misc_harness.hpp',
          ROOT / 'tests/native_tu15_movement_differential.hpp')


def hashes():
    return {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest() for p in INPUTS}


def ordered(image, entry, raw, sites):
    counts = {'16cf00': 26, '16d0e0': 7, '16d2a0': 0}
    code = oracle.original_arithmetic(raw, image, sites, counts[entry])
    # ADDSS stack sources must use the original destination when both
    # operands are NaNs. Verify the addressing form in the actual image.
    operands = {'16cf00': (('16d00f', 4, 68), ('16d041', 4, 72), ('16d081', 4, 80)),
                '16d0e0': (('16d14f', 0, 68), ('16d1cb', 4, 76), ('16d1e0', 3, 88))}
    for pc, reg, offset in operands.get(entry, ()):
        opcode = bytes([0xf3, 15, 0x58, 0x44 + 8 * reg, 0x24, offset])
        site = f'0x{pc}u);}} '
        address = f'selected(0x{offset:x}u,s.image)+s.gp[4]'
        src = site + f's.xmm[{reg}]=_mm_add_ss(s.xmm[{reg}],_mm_set_ss(f(r(s.memory,({address}),4))));'
        if code.count(src) != 1 or image.read(int(pc, 16), len(opcode)) != opcode:
            raise ValueError('Unknown sphere arithmetic operand ' + pc)
        sites[pc] = opcode.hex()
        code = code.replace(src, site + f'{{const auto v=r(s.memory,{address},4); '
                            f'asm volatile("addss %1,%0":"+x"(s.xmm[{reg}]):"m"(v));}}')
    return code


def fixtures(scratch, args, image):
    raw = SOURCE.read_text()
    helpers = [binding.combat.helper(raw, name) for name in ('selected', 'native_single_spill')]
    helpers.append(binding.branch(raw))
    if args.syntax:
        alias = scratch / SOURCE.name
        subprocess.run([sys.executable, '-B', str(Path(specialize.__file__)), '--source', str(SOURCE),
                        '--output', str(alias), '--bind-combat-native-entries'], check=True,
                       cwd=ROOT, stdout=subprocess.DEVNULL)
        prepared = alias.read_text()
        receipt = json.loads(alias.with_suffix('.operands.json').read_text())
        if not binding.OWNERS.keys() <= receipt.get('native_frame_owners', {}).keys():
            raise ValueError('Missing production sphere registration')
        subprocess.run([args.compiler, '-std=c++20', '-Iinclude', '-Isrc', '-fsyntax-only',
                        '-Wno-ignored-attributes', str(alias)], cwd=ROOT, check=True)
    else:
        parts = [binding.literal_operands(specialize.INSTRUCTION.sub(
            r's.instruction_literal(\1);', binding.body(raw, e))) for e in binding.OWNERS]
        prepared = binding.install(raw, '\n'.join(helpers + parts))[0]
    if binding.install(raw, prepared)[0] != prepared:
        raise ValueError('Non-idempotent sphere bindings')
    pins, sites, rejected, children, code = {}, {}, 0, set(), []
    for entry in binding.OWNERS:
        original = binding.authenticate(raw, entry, helpers[0])
        installed = binding.body(prepared, entry)
        hook = binding.prefix(entry, original)
        for source, current in (
                (raw.replace(original, original.replace('{\n', '{\n ', 1), 1), installed),
                (raw.replace(f'case 0x{entry}u:run_', 'case 0x1u:run_', 1), installed),
                (raw, installed.replace('switch(', 'switch (', 1)),
                (raw, installed.replace('return;', 'return ;')),
                (raw, installed.replace('s.instruction_literal(', 's.instruction_literal (', 1))):
            try:
                binding.bind(source, current, entry, True, helpers[0])
            except ValueError:
                rejected += 1
            else:
                raise ValueError('Changed probe accepted at ' + entry)
        direct, _, _, returns = binding.calls(original)
        children.update(direct)
        authority = ordered(image, entry, original, sites)
        reference = authority.replace('static void run_', 'void reference_', 1)
        candidate = installed.replace(hook, '', 1).replace('static void run_', 'bool candidate_', 1)
        candidate = candidate.replace('return;', 'return true;')
        hook = hook.replace('case 0u:return;', 'case 0u:return true;')
        hook = hook.replace('case 0xffffffffu:break;', 'case 0xffffffffu:return false;')
        code.extend((reference, candidate.replace('{\n', '{\n' + hook, 1)))
        pcs = re.findall(r's\.services\.instruction\((0x[a-f0-9]+u)\);', original)
        code.append('const std::set<Word> expected_' + entry + '{' + ','.join(pcs) + '};')
        pins[entry] = dict(original=binding.digest(original), installed=binding.digest(installed),
                           sites=len(pcs), continuations=returns)
    stubs = [f'void run_{e}(WorldState& s) {{child(s,0x{e}u);}}' for e in sorted(children)]
    table = image.read(0x16d27c, 24)
    if table.hex() != 'a0d11600ffd116002ad21600000102020202010101020201':
        raise ValueError('Changed object type table')
    code.append('constexpr unsigned char type_table[]{' + ','.join(map(str, table)) + '};')
    (scratch / 'probe.inc').write_text('\n'.join(helpers + stubs + code))
    return dict(owners=pins, arithmetic=sites, rejected_mutations=rejected,
                prepared_sha256=binding.digest(prepared))


EXTERN = {LIVE: ('16b810', '16b870', '186e30', '1e60c0', '1f7e00', 'bbe00', 'e1b40', '123210', '14ce30'),
          MAP: ('144090',), AI: ('32a660',)}


def leaves(scratch, image):
    # The independent i386 replay below validates every executed leaf as
    # part of the caller, with the native 3D/2D walks and feature collection.
    code = []
    routes = []
    combat = SOURCE.read_text()
    for name in features.OWNERS:
        raw = features.authenticate(combat, name)
        end = re.findall(r's.services.instruction\((0x[0-9a-f]+u)\);', raw)[-1]
        routes.append(f'case 0x{name}: if (!native_collision_features::bridge<0x{name}u, {end}>'
                      '(s, child_route, native_single_spill)) return; break;')
    constants = []
    for at, size in ((0x44ac8c, 36), (0x46a0e8, 8), (0x46a30c, 4)):
        data = image.read(at, size)
        if len(data) != size:
            raise ValueError('Missing projection constants')
        for offset in range(0, size, 4):
            bits = int.from_bytes(data[offset:offset + 4], 'little')
            constants.append(f'm.put(0x{at + offset:x}, 0x{bits:x}u);')
    (scratch / 'probe_constants.inc').write_text('\n'.join(constants))
    for file, entries in EXTERN.items():
        source = file.read_text()
        for name in entries:
            raw = binding.body(source, name)
            if name == 'bbe00':
                # Isolate the retained position CFG from its whole-engine
                # weapon dispatch wrapper in the standalone replay.
                first = 'if(s.services.instruction){s.services.instruction(0xbbe00u);}'
                raw = raw.split('\n', 1)[0] + '\n' + raw[raw.index(first):]
            selected = set(re.findall(r'selected\((0x[a-f0-9]+u),s.image\)', raw))
            if any(f'case {token}:return {token};' not in source for token in selected):
                raise ValueError('Changed external sphere image operand ' + name)
            code.append(binding.literal_operands(specialize.INSTRUCTION.sub(r's.instruction_literal(\1);', raw)))
            routes.append(f'case 0x{name}: return external::run_{name}(s);')
    (scratch / 'probe_external.inc').write_text('\n'.join(code))
    (scratch / 'probe_routes.inc').write_text('\n'.join(routes))


def physical(image, scratch, output):
    from validate_native_tu15_prt_helpers import physical_original

    rows = [json.loads(line) for line in output.splitlines()]
    candidates = [row.pop('result') for row in rows]
    entries = [int(name, 16) for name in (*binding.OWNERS, *features.OWNERS)]
    entries.extend((0x1e6150, 0x1e64d0, 0x1e6570, 0x120fa0))
    entries.extend(int(name, 16) for group in EXTERN.values() for name in group)
    regions = ((0x44a000, 4096), (0x46a000, 4096), (0x474000, 4096), (0x4ea000, 4096), (0x4ec000, 4096),
               (0x4f0000, 4096), (0x4f3000, 8192), (0x4f9000, 4096),
               (0x10100000, 0xb000), (0x20000000, 0x6000))
    report, stats = physical_original(image, rows, scratch, entries=tuple(entries), regions=regions)
    sites, calls = set(), {}
    paths = {(0x16cf00, 0x24edb0): 0, (0x16d2a0, 0x24edb0): 0,
             (0x16cf00, 0x1e6150): 0, (0x16d0e0, 0x16d25f): 0, (0x16d0e0, 0x24dfb0): 0,
             (0x16d2a0, 0x16cf00): 0, (0x16d2a0, 0x16d0e0): 0, (0x16d2a0, 0x24dfb0): 0}
    for row, original, candidate in zip(rows, report['cases'], candidates, strict=True):
        if (not original['completed'] or original['id'] != row['id'] or not original['live_x87_unchanged']
                or original['stopped_at'] != row['stop_pc']):
            raise ValueError('Incomplete physical sphere replay ' + row['name'])
        sites.update(original['executed_sites'])
        for path in paths:
            if row['entry'] == path[0] and path[1] in original['executed_sites']:
                paths[path] += 1
        for key in candidate:
            a, b = candidate[key], original[key]
            if a == b:
                continue
            if key in ('banks', 'writes'):
                a, b = next(((x, y) for x, y in zip(a, b) if x != y), (len(a), len(b)))
            raise ValueError(f"{row['name']} {key} native {str(a)[:225]} i386 {str(b)[:225]}")
        key = f"{row['entry']:x}"
        calls[key] = calls.get(key, 0) + 1
    if not set(entries) <= sites or calls != dict.fromkeys(binding.OWNERS, 24) or not all(paths.values()):
        raise ValueError(f'Incomplete sphere replay {calls} {set(entries) - sites}')
    stats.update(calls=calls, entries=sorted(f'{entry:x}' for entry in entries), sites=len(sites),
                 linked_cases={f'{entry:x}_through_{site:x}': count for (entry, site), count in paths.items()},
                 result_sha256=hashlib.sha256(output.encode()).hexdigest(),
                 ordered_writes=sum(len(r['writes']) for r in candidates))
    return stats


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe', type=Path, required=True, help='Owned English TU1.5 image')
    parser.add_argument('--compiler', default=os.environ.get('CXX', 'c++'))
    parser.add_argument('--cases', type=int, default=512)
    parser.add_argument('--syntax', action='store_true', help='Prepare and syntax-check the production alias')
    parser.add_argument('--physical', action='store_true', help='Replay linked original i386 calls')
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    if args.cases < 48 or not os.environ.get('HALO2_TEST_SCRATCH'):
        parser.error('Use tools/run_test.py with at least 48 cases')
    image = oracle.authenticated_image(args.xbe)
    before = hashes()
    env = os.environ.copy()
    for key in ('HALO2_CENSUS_NATIVE_BRIDGES', 'HALO2_CENSUS_COUNT_NATIVE_REPORTS'):
        env.pop(key, None)
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as path:
        scratch = Path(path)
        report = fixtures(scratch, args, image)
        binary = scratch / 'probe'
        command = [args.compiler, '-std=c++20', '-O1' if args.sanitize else '-O2',
                   '-fno-fast-math', '-ffp-contract=off', '-frounding-math', '-Wno-ignored-attributes',
                   '-Iinclude', '-Isrc', '-I' + path, str(TEST.relative_to(ROOT)), '-o', str(binary)]
        if args.sanitize:
            command.extend(['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer'])
        subprocess.run(command, check=True, cwd=ROOT)
        report.update(results={}, command=[s.replace(path, '@SCRATCH@') for s in command])
        for mode in ('normal', 'census'):
            output = subprocess.check_output([str(binary), str(args.cases), mode], text=True, cwd=scratch, env=env)
            rows = [json.loads(line) for line in output.splitlines()]
            if [row['entry'] for row in rows] != list(binding.OWNERS):
                raise ValueError('Incomplete sphere differential')
            for row in rows:
                pin = report['owners'][row['entry']]
                if mode == 'normal' and (row['resume_sites'] != len(pin['continuations']) or
                                         row['sites'] != pin['sites']):
                    raise ValueError('Incomplete sphere continuations or sites ' + row['entry'])
                if not row['direct_pages']:
                    raise ValueError('Sphere ordinary pages not exercised')
            report['results'][mode] = rows
            print(mode, sum(r['compared'] for r in rows), 'comparisons,',
                  sum(r['read_faults'] + r['write_faults'] + r['observer_faults'] + r['child_faults']
                      for r in rows), 'injected faults,', sum(r['resume_sites'] for r in rows),
                  'continuations,', sum(r['sites'] for r in rows), 'sites', flush=True)
        if args.physical:
            leaves(scratch, image)
            build = command + ['-DHALO2_SPHERE_PROBE_REPLAY']
            subprocess.run(build, cwd=ROOT, check=True)
            output = subprocess.check_output([str(binary)], text=True, cwd=scratch, env=env)
            proof = physical(image, scratch, output)
            proof['command'] = [s.replace(path, '@SCRATCH@') for s in build]
            report['i386'] = proof
            print('Physical i386', sum(proof['calls'].values()), 'complete sphere calls,',
                  proof['original_instructions'], 'instructions,', proof['ordered_writes'], 'ordered stores')
    if hashes() != before:
        raise RuntimeError('Sphere verification inputs changed during run')
    report.update(passed=True, source_sha256=before, cases=args.cases, production=args.syntax,
                  xbe_sha256=oracle.IMAGE_SHA256,
                  compiler=subprocess.check_output([args.compiler, '--version'], text=True).splitlines()[0])
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
