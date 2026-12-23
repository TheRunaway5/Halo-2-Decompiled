#!/usr/bin/env python3
"""Qualify LiveSupport map callbacks and their production bindings via tools/run_test.py."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

import native_frame_backwash_live as live
import native_frame_backwash_live_original as physical
import native_frame_scene_callbacks as scene
import native_tu15_sse_test_oracle as oracle
import specialize_native_operands as specialize
from validate_native_frame_callbacks_tu15 import ROOT, LIVE_SUPPORT, accounting, command

TEST = ROOT / 'tests/native_tu15_backwash_live_tests.cpp'
INPUTS = (Path(__file__), Path(live.__file__), Path(scene.__file__), Path(oracle.__file__), LIVE_SUPPORT, TEST,
          Path(physical.__file__), physical.OBSERVER,
          ROOT / 'tools/oracle_native_campaign_screen_lifecycle_tu15.py',
          ROOT / 'tests/native_tu15_backwash_live_replay.hpp',
          ROOT / 'tests/native_tu15_movement_differential.hpp',
          ROOT / 'tests/native_tu15_frame_misc_harness.hpp',
          ROOT / 'src/physics/runtime/native_tu15_frame_callbacks.hpp',
          ROOT / 'src/physics/runtime/native_tu15_frame_world_queries_boundary.hpp',
          ROOT / 'src/physics/runtime/native_tu15_frame_update_sphere.hpp',
          ROOT / 'src/physics/runtime/native_tu15_packed_sse.hpp',
          ROOT / 'src/physics/runtime/native_tu15_solver_hull_basis_schedule.hpp',
          ROOT / 'src/physics/runtime/native_tu15_node_descriptor_lookup.hpp',
          ROOT / 'src/physics/runtime/native_tu15_node_resource_lifecycle.hpp',
          ROOT / 'include/halo2/native_tu15_solver_hull_basis_kernel.hpp',
          ROOT / 'src/gameplay/units/native_tu15_frame_emitters.hpp',
          ROOT / 'src/physics/runtime/native_tu15_backwash_live.hpp',
          *(ROOT / 'src' / rel for rel in live.INCLUDES))


def hashes():
    return {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest() for p in INPUTS}


def prepare(scratch, source, supplied):
    alias = scratch / LIVE_SUPPORT.name
    if supplied is None:
        command(sys.executable, '-B', 'tools/specialize_native_operands.py', '--bind-live-support-native-entries',
                '--bind-bsp-contact-visit', '--bind-tu15-crc32-external-parent',
                '--source', LIVE_SUPPORT, '--output', alias)
    src = supplied or alias
    prepared = src.read_text()
    receipt = json.loads(src.with_suffix('.operands.json').read_text())
    if receipt['canonical_sha256'] != live.digest(source) or receipt['specialized_sha256'] != live.digest(prepared):
        raise ValueError('Changed LiveSupport preparation receipt')
    owners = receipt.get('native_frame_owners', {})
    # A private pre-integration preparation can be supplied for quick
    # iterations. Never change the supplied source or its receipt.
    if supplied and not (owners.keys() & live.PINS.keys()):
        prepared, entries = live.install(source, prepared)
        owners.update(entries)
    if not live.PINS.keys() <= owners.keys():
        raise ValueError('Incomplete LiveSupport production registration')
    if src != alias:
        alias.write_text(prepared)
    return alias, prepared


def arithmetic(image, original, name, sites):
    # Compilers exchange the operands of commutative SSE intrinsics. With
    # paired NaNs that can select a different sign or payload. Run the
    # reference operations in the actual TU1.5 instruction order.
    register_counts = {'17eed0': 1, 'bfc70': 3, '17f990': 8, '313790': 18, '102560': 1}
    text = oracle.original_arithmetic(original, image, sites, register_counts.get(name, 0))
    memory = {
        '17ea60': (('17eabb', 'add', 0, '0xcu+s.gp[4]', 'f30f5844240c'),),
        'bfc70': (
            ('bfc87', 'mul', 3, '0x8u+s.gp[0]', 'f30f595808'),
            ('bfc8c', 'mul', 2, '0x8u+s.gp[1]', 'f30f595108'),
            ('bfc95', 'mul', 4, '0x8u+s.gp[1]', 'f30f596108'),
            ('bfca1', 'mul', 5, '0x4u+s.gp[0]', 'f30f596804'),
            ('bfcdf', 'mul', 3, '0x8u+s.gp[0]', 'f30f595808'),
            ('bfcf7', 'mul', 4, '0x0u+s.gp[0]', 'f30f5920')),
        '111e00': (('111e9b', 'mul', 0, '0x46a17cu', 'f30f59057ca14600'),
                   ('111ea3', 'mul', 0, '0x46a20cu', 'f30f59050ca24600')),
    }
    for pc, op, reg, address, encoded in memory.get(name, ()):
        site = f'0x{pc}u);}} '
        expression = site + f's.xmm[{reg}]=_mm_{op}_ss(s.xmm[{reg}],_mm_set_ss(f(r(s.memory,({address}),4))));'
        if text.count(expression) != 1 or image.read(int(pc, 16), len(encoded) // 2).hex() != encoded:
            raise ValueError('Unexpected TU1.5 operand at ' + pc)
        sites[pc] = encoded
        text = text.replace(expression, site + f'{{const auto v=r(s.memory,{address},4); '
                            f'asm volatile("{op}ss %1,%0":"+x"(s.xmm[{reg}]):"m"(v));}}')
    return text


def fixtures(scratch, source, prepared, image, arithmetic_sites):
    targets, cases, bodies, pins = set(), [], [], {}
    estimate, = re.findall(r'^std::uint32_t source_estimate\(.*?\n\}', source, re.M | re.S)
    for name, pin in live.PINS.items():
        signature = f'static void run_{name}(WorldState &s) {{'
        original = live.body(source, name)
        installed = live.body(prepared, name)
        suffix = installed.index('\n    }\n') + len('\n    }\n')
        tail = installed[suffix:]
        current = signature + '\n' + tail
        children = [pc for _, pc, _ in scene.routes(current) if pc is not None]
        services = list(live.service_returns(current))
        for pc in children + services:
            if f'L{pc}:' not in original:
                current = re.sub(rf'^L{pc}: ', '', current, count=1, flags=re.M)
        if live.bind(original, current, name, pin) != installed:
            raise ValueError('Changed callback binding ' + name)
        for changed, clean in ((original + ' ', current), (original, current + ' ')):
            try:
                live.bind(changed, clean, name, pin)
            except ValueError:
                continue
            raise ValueError('Accepted mutated owner ' + name)

        # Keep the original instruction observer, and return admission
        # separately from the actual installed native prefix.
        ordered = arithmetic(image, original, name, arithmetic_sites)
        authority = ordered.replace(signature, f'void authority_{name}(WorldState &s) {{', 1)
        prefix = installed[:suffix].replace(signature, f'bool candidate_{name}(WorldState &s) {{', 1)
        prefix = prefix.replace('case 0: return;', 'case 0: return true;')
        prefix = prefix.replace('case 0xffffffffu: break;', 'case 0xffffffffu: return false;')
        candidate = prefix + tail.replace('return;', 'return true;')
        targets.update(re.findall(r'run_(\w+)\(s\)', original))
        bodies.extend((authority, candidate))
        sites = scene.SITE.findall(current)
        cases.append(f'case 0x{name}u: return qualify(entry, count, 0x{sites[-1][1]}u, '
                     f'authority_{name}, candidate_{name});')
        pins[name] = dict(method=pin[1], sites=len(sites), children=children, services=services,
                          original_sha256=pin[2], prepared_sha256=pin[3])
    stubs = [f'void run_{target}(WorldState& s) {{ child(s, 0x{target}u); }}' for target in sorted(targets)]
    (scratch / 'callbacks.inc').write_text('\n'.join([estimate, *stubs, *bodies]))
    (scratch / 'callback_cases.inc').write_text('\n'.join(cases))
    (scratch / 'callback_entries.inc').write_text(','.join('0x' + name for name in pins))
    (scratch / 'callback_links.inc').write_text(
        ''.join(f'case 0x{name}u: return candidate_{name}(state);\n' for name in pins))
    leaves = [specialize.INSTRUCTION.sub(r's.instruction_literal(\1);', live.body(source, f'{entry:x}'))
              for entry in physical.ANIMATION]
    (scratch / 'callback_leaves.inc').write_text(
        '\n'.join(f'static void run_{entry}(WorldState&) {{throw std::logic_error("Unexpected resource branch");}}'
                  for entry in ('1e3270', '1e5af0', '126200')) + '\n' + '\n'.join(leaves))
    return pins


def validate(rows, pins):
    if [row['entry'] for row in rows] != list(pins):
        raise ValueError('Incomplete LiveSupport comparison')
    for row in rows:
        name = row['entry']
        pin = pins[name]
        if row['faults'] != sum(row[k] for k in ('reads', 'writes', 'observers', 'children', 'providers')):
            raise ValueError(f'Unexpected fault in {name}')
        if set(pin['children']) != set(row['resumed']) or set(pin['services']) != set(row['provider_resumed']):
            raise ValueError(f'Incomplete continuations in {name}: {row}')
        if row['traces'] != 24 or not row['reads']:
            raise ValueError(f'Incomplete observation checks in {name}')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe', type=Path, required=True, help='Owned English TU1.5 executable')
    parser.add_argument('--prepared', type=Path, help='Optional private prepared unit with operands receipt')
    parser.add_argument('--cases', type=int, default=96)
    parser.add_argument('--compiler', default=os.environ.get('CXX', 'c++'))
    parser.add_argument('--syntax', action='store_true')
    parser.add_argument('--physical', action='store_true', help='Also execute the unchanged image on i386')
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    if not os.environ.get('HALO2_TEST_SCRATCH') or args.cases < 24:
        parser.error('Use tools/run_test.py and at least 24 cases for the branch fixtures')
    before = hashes()
    image = oracle.authenticated_image(args.xbe)
    arithmetic_sites = {}
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as path:
        scratch = Path(path)
        source = LIVE_SUPPORT.read_text()
        alias, prepared = prepare(scratch, source, args.prepared)
        pins = fixtures(scratch, source, prepared, image, arithmetic_sites)
        flags = ['-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math']
        if args.sanitize:
            flags += ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
        binary = scratch / 'live'
        build = [args.compiler, *flags, '-Iinclude', '-Isrc', '-I' + path, str(TEST.relative_to(ROOT)), '-o', binary]
        command(*build)
        env = os.environ.copy()
        for key in ('HALO2_REFERENCE_FRAME_CALLBACKS', 'HALO2_CENSUS_NATIVE_BRIDGES'):
            env.pop(key, None)
        result = subprocess.check_output([binary, str(args.cases)], cwd=scratch, env=env, text=True)
        rows = [json.loads(line) for line in result.splitlines()]
        validate(rows, pins)
        proof = None
        if args.physical:
            from oracle_smg_firing_1_1 import Xbe
            replay = scratch / 'replay'
            replay_build = [*build[:-2], '-DHALO2_LIVE_SUPPORT_REPLAY', '-o', replay]
            command(*replay_build)
            data = subprocess.check_output([replay], cwd=scratch, env=env, text=True)
            proof = physical.compare(scratch, Xbe(args.xbe), pins, data)
            proof['command'] = [str(s).replace(path, '@SCRATCH@') for s in replay_build]
            print('Physical i386', proof['cases'], 'cases,', proof['original_instructions'], 'instructions,',
                  proof['writes'], 'ordered stores,', proof['undefined_shift_af']['count'],
                  'undefined shift AF differences', flush=True)
        counts = accounting(LIVE_SUPPORT, alias, scratch, args.compiler, pins) if args.syntax else None
    if hashes() != before:
        raise RuntimeError('Inputs changed during LiveSupport verification')
    print(len(rows), 'owners,', sum(r['compared'] for r in rows), 'comparisons,',
          sum(r['faults'] for r in rows), 'faults,', sum(len(r['resumed']) for r in rows), 'child returns,',
          sum(len(r['provider_resumed']) for r in rows), 'provider returns')
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(dict(
            passed=True, cases=args.cases, source_sha256=before, owners=pins,
            xbe_sha256=oracle.IMAGE_SHA256, arithmetic=arithmetic_sites, i386=proof,
            prepared_sha256=live.digest(prepared), production=args.prepared is None, accounting=counts,
            compiler=command(args.compiler, '--version').splitlines()[0],
            command=[str(s).replace(path, '@SCRATCH@') for s in build], results=rows), indent=2) + '\n')


if __name__ == '__main__':
    main()
