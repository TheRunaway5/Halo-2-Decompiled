#!/usr/bin/env python3
"""Exact LiveSupport differential. Run via tools/run_test.py, with -B."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

import native_object_motion_tail_replacements as binding

ROOT = Path(__file__).resolve().parents[1]
UNIT = ROOT / 'src/physics/physics_live_support_tu15_generated.cpp'
DEATH = ROOT / 'src/gameplay/units/death_cycle_runtime_tu15_generated.cpp'
MAP = ROOT / 'src/runtime/source_map_world_support_tu15_generated.cpp'
TEST = ROOT / 'tests/native_tu15_object_motion_tail_tests.cpp'
INPUTS = (UNIT, DEATH, MAP, TEST, Path(__file__), Path(binding.__file__),
          ROOT / 'src/physics/runtime/native_tu15_object_motion_tail.hpp',
          ROOT / 'src/physics/runtime/native_tu15_motion_call.hpp',
          ROOT / 'src/physics/runtime/native_tu15_unit_updates.hpp',
          ROOT / 'src/physics/runtime/native_tu15_object_state_updates.hpp',
          ROOT / 'src/physics/runtime/native_tu15_object_release.hpp',
          ROOT / 'src/physics/runtime/native_tu15_component_transform.hpp',
          ROOT / 'src/physics/runtime/native_tu15_sphere_cast.hpp',
          ROOT / 'src/physics/runtime/native_tu15_object_collision_pairs.hpp',
          ROOT / 'src/physics/runtime/native_tu15_child_agents.hpp',
          ROOT / 'src/physics/runtime/native_tu15_child_agents_systems.hpp',
          ROOT / 'src/physics/runtime/native_tu15_packed_sse.hpp',
          ROOT / 'src/gameplay/native_tu15_x87_helpers.hpp',
          ROOT / 'src/physics/runtime/native_tu15_cluster_contacts.hpp',
          ROOT / 'src/physics/runtime/native_tu15_object_tick.hpp',
          ROOT / 'tests/native_tu15_frame_misc_harness.hpp')


def hashes():
    return {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest() for p in INPUTS}


def fixtures(scratch):
    raw = UNIT.read_text()
    output, entries = binding.install(raw, raw)
    assert entries == list(binding.PINS) and binding.install(raw, output) == (output, [])
    for unit, name, address in [(DEATH, 'e24f0', '474d10'), (MAP, '2e5810', '46a0d0')]:
        source = unit.read_text()
        variant = binding.body(source, name)[0]
        primary = binding.body(raw, name)[0]
        pins = next(v for marker, v in binding.VARIANTS.items() if marker in source)
        assert binding.variant_body(source, variant, pins) == primary
        bridged, installed = binding.install(source, source)
        assert installed == [name] and binding.prefix(primary, name) in binding.body(bridged, name)[0]
        mutations = [(f'case 0x{address}u:return 0x{address}u;', f'case 0x{address}u:return 0u;'),
                     (variant, variant.replace('instruction(', 'instruction( ', 1))]
        if unit == DEATH:
            mutations.append((binding.body(source, '30bd0')[0], ''))
        for old, new in mutations:
            altered = source.replace(old, new, 1)
            assert altered != source and not binding.install(altered, altered)[1]
    direct, originals, references, checks = set(), [], [], []
    for name in entries:
        text = binding.body(raw, name)[0]
        assert binding.prefix(text, name) in binding.body(output, name)[0]
        modified = raw.replace(text, text.replace('instruction(', 'instruction( ', 1), 1)
        assert name not in binding.install(modified, modified)[1]
        direct.update(target for _, target in binding.DIRECT.findall(text))
        original = text.replace('static void run_', 'static void original_', 1)
        if name == '2f20f0':
            # Independent, ordered CPU instructions for the six commutative
            # intrinsics. Distinct simultaneous NaN payloads are intentional.
            for pc, op, dst, src in [(0x2f21ba, 'mul', 1, 2), (0x2f21c4, 'mul', 3, 2),
                                     (0x2f21d3, 'mul', 2, 0), (0x2f21dd, 'add', 1, 3),
                                     (0x2f21e0, 'add', 1, 2), (0x2f21e3, 'add', 0, 1)]:
                dest, source = f's.xmm[{dst}]', f's.xmm[{src}]'
                prefix = f'instruction(0x{pc:x}u);}} '
                old = f'{prefix}{dest}=_mm_{op}_ps({dest},{source});'
                assert original.count(old) == 1
                original = original.replace(old, f'{prefix}asm volatile("{op}ps %1,%0" : "+x"({dest}) : "x"({source}));')
        if name in ('1dc270', '306bc0', '2e5810'):
            # Preserve both distinct NaN payloads in the basis stress cases.
            # The unmodified generated expression identifies the XBE destination.
            def ordered(op):
                return (f'asm volatile("{op[2]}ss %1,%0" : "+x"({op[1]}) : "x"({op[3]}) : "memory");')
            original, count = re.subn(r'(s\.xmm\[\d\])=_mm_(mul|add)_ss\(\1,(.*)\);', ordered, original)
            assert count == {'1dc270': 20, '306bc0': 6, '2e5810': 2}[name]
        if name in ('306bc0', '2e5810'):
            original, count = re.subn(r'(s\.xmm\[\d\])=_mm_(mul|add)_ps\(\1,(s\.xmm\[\d\])\);',
                                      lambda m: ordered(m).replace('ss %1', 'ps %1'), original)
            assert count == (7 if name == '306bc0' else 8)
        originals.append(original)
        references.append(binding.reference(text, name))
        checks.append(f'case 0x{name}u: return check(n, c, totals, original_{name}, '
                      f'[](WorldState &s) {{{binding.prefix(text, name).replace("))return;", "))return true;")} return false;}});')
    # Recursive sites terminate at the same instrumented child boundary in
    # both executions. Also force a missing direct child in the binding.
    absent = raw.replace(binding.body(raw, '30bd0')[0], '', 1)
    assert {'bb200', 'e24f0'}.isdisjoint(binding.install(absent, absent)[1])
    stubs = [f'void run_{t}(WorldState &s) {{ child(s, 0x{t}u, 0); }}' for t in sorted(direct)]
    branch = next(line for line in raw.splitlines() if line.startswith('std::uint32_t canonical_branch('))
    trig = [raw[raw.index('long double native_' + name + '('):].split('\n}', 1)[0] + '\n}'
            for name in ('fcos', 'fsin')]
    (scratch / 'bodies.inc').write_text('\n'.join([branch] + trig + stubs + originals + references))
    (scratch / 'cases.inc').write_text('\n'.join(checks))
    return entries


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cases', type=int, default=1200, help='cases per entry')
    parser.add_argument('--report', type=Path)
    parser.add_argument('--sanitize', action='store_true')
    args = parser.parse_args()
    before = hashes()
    with tempfile.TemporaryDirectory(dir=os.environ['HALO2_TEST_SCRATCH']) as owned:
        scratch = Path(owned)
        entries = fixtures(scratch)
        binary = scratch / 'motion-test'
        flags = ['-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off']
        if args.sanitize:
            flags.extend(['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer'])
        subprocess.run(['c++', *flags, '-Iinclude', '-Isrc', '-I' + str(scratch), str(TEST),
                        '-o', str(binary)], cwd=ROOT, check=True)
        runs = []
        for mode in ('normal', 'verify', 'census'):
            run = subprocess.run([str(binary), str(args.cases), mode], text=True, stdout=subprocess.PIPE,
                                 check=True, cwd=scratch)
            main, contacts = run.stdout.splitlines()
            result = {**json.loads(main), **json.loads(contacts)}
            for group in ('pairs', 'agents', 'transform', 'sphere_cast'):
                if mode != 'normal' and result[group + '_coverage'] != (1 << result[group + '_branches']) - 1:
                    raise RuntimeError(f'Untested {mode} {group} branches: {result}')
            if mode != 'normal' and result['unit_coverage'] != (1 << result['unit_branches']) - 1:
                raise RuntimeError(f'Untested {mode} unit branches: {result}')
            if mode != 'normal' and result['state_coverage'] != (1 << result['state_branches']) - 1:
                raise RuntimeError(f'Untested {mode} object state branches: {result}')
            if mode != 'normal' and result['release_coverage'] != (1 << result['release_branches']) - 1:
                raise RuntimeError(f'Untested {mode} object release branches: {result}')
            if mode != 'normal' and result['contact_coverage'] != (1 << result['contact_branches']) - 1:
                raise RuntimeError(f'Untested {mode} contact branches: {result}')
            if result['compared'] != len(entries) * args.cases or not result['faults']:
                raise RuntimeError(f'Incomplete {mode} comparison: {result}')
            if mode != 'normal' and result['coverage'] != (1 << result['branches']) - 1:
                raise RuntimeError(f'Untested {mode} branches: {result}')
            print(result, flush=True)
            runs.append(result)
    if before != hashes():
        raise RuntimeError('The proof inputs changed while testing')
    if args.report:
        args.report.write_text(json.dumps(dict(inputs=before, flags=flags, entries=entries, results=runs),
                                          indent=2) + '\n')


if __name__ == '__main__':
    main()
