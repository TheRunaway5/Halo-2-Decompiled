#!/usr/bin/env python3
"""Differential checks for three TU1.5 command paths. Run via tools/run_test.py."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

import native_frame_world_command as binding

ROOT = Path(__file__).resolve().parents[1]
WORLD = ROOT / 'src/physics/runtime/physics_world_runtime_generated.cpp'
ENGINES = ROOT / 'src/gameplay/multiplayer/source_multiplayer_engines_tu15_generated.cpp'
TEST = ROOT / 'tests/native_tu15_world_command_tests.cpp'
SPECIALIZE = ROOT / 'tools/specialize_native_operands.py'
INPUTS = (WORLD, ENGINES, TEST, Path(__file__), Path(binding.__file__), SPECIALIZE,
          ROOT / 'tests/native_tu15_frame_misc_harness.hpp',
          ROOT / 'src/physics/runtime/native_tu15_world_command_frame.hpp',
          *(ROOT / 'src' / name for name in binding.HEADERS.values()))


def hashes():
    return {str(path.relative_to(ROOT)): hashlib.sha256(path.read_bytes()).hexdigest() for path in INPUTS}


def fixtures(root, syntax, compiler):
    original, installed = {}, {}
    verification = {}
    sites = set()
    rejections = 0
    for source, flags in [(WORLD, []), (ENGINES, ['--bind-stock-hostility-children', '--bind-file-seek'])]:
        canonical = source.read_text()
        output = root / source.name
        subprocess.run([sys.executable, '-B', str(SPECIALIZE), '--source', str(source),
                        '--output', str(output), *flags], check=True, cwd=ROOT, stdout=subprocess.DEVNULL)
        prepared = output.read_text()
        completed, names = binding.install(canonical, prepared)
        if completed != prepared or binding.install(canonical, completed)[0] != completed:
            raise RuntimeError('Preparation omitted or duplicated the command bridge')
        if syntax:
            subprocess.run([compiler, '-std=c++20', '-Isrc', '-Iinclude', '-Wno-ignored-attributes',
                            '-fsyntax-only', str(output)], check=True, cwd=ROOT)
        for symbol, owner in binding.OWNERS.items():
            if owner.entry not in names:
                continue
            original[symbol] = binding.body(canonical, symbol)
            installed[symbol] = binding.body(completed, symbol)
            if binding.hook(owner) not in installed[symbol]:
                raise RuntimeError('Installed command owner missing for ' + symbol)
            sites.update(binding.authenticate(canonical, symbol))
            verification[owner.entry] = dict(canonical=owner.source, prepared=binding.digest(installed[symbol]))
            for left, right in (
                    (canonical.replace(original[symbol], original[symbol].replace('{\n', '{\n ', 1), 1), prepared),
                    (canonical.replace('case 0x' + symbol + 'u:run_', 'case 0x1u:run_', 1), prepared),
                    (canonical, prepared.replace(installed[symbol], installed[symbol].replace('{\n', '{\n ', 1), 1))):
                try:
                    binding.install(left, right)
                except ValueError:
                    rejections += 1
                else:
                    raise RuntimeError('Accepted a changed command body or route for ' + symbol)
    if set(original) != set(binding.OWNERS):
        raise RuntimeError('Missing a World or multiplayer command route')

    # Use the actual relocated addresses required by precisely these
    # authenticated bodies. Omit unrelated cases of the generated selector.
    world = WORLD.read_text()
    route = re.search(r'^std::uint32_t selected\([^\n]+', world, re.M)[0]
    table = dict(re.findall(r'case 0x([0-9a-f]+)u:return 0x([0-9a-f]+)u;', route))
    wanted = sorted(set(re.findall(r'selected\(0x([0-9a-f]+)u,s.image\)', '\n'.join(original.values()))))
    obs = re.search(r'^std::uint32_t world_observation_pc\(.*?^\}', world, re.M | re.S)[0]
    code = [obs, 'Word selected(Word p,SourcePhysicsContactImage image) {',
            'if(image==SourcePhysicsContactImage::MapPack11)return p;',
            'switch(p){']
    code.extend(f'case 0x{key}u:return 0x{table[key]}u;' for key in wanted)
    code.append('default:throw std::runtime_error("Unknown command relocation");}}')
    for label, bodies in [('original', original), ('candidate', installed)]:
        code.append('namespace ' + label + ' {')
        code.extend(bodies.values())
        code.append('void run(Word entry,ObservedWorldState& s){switch(entry){')
        for key, owner in binding.OWNERS.items():
            code.append(f'case 0x{owner.entry}u:return run_{key}(s);')
        code.append('default:throw std::runtime_error("Unknown command entry");}}}')
    code.append('constexpr Word expected_sites[]{' + ','.join(hex(x) for x in sorted(sites)) + '};')
    (root / 'world_command_bodies.inc').write_text('\n'.join(code))
    return verification, rejections, len(sites)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', default='g++')
    parser.add_argument('--cases', type=int, default=600)
    parser.add_argument('--syntax', action='store_true')
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    if args.cases < 32:
        parser.error('--cases must be at least 32')
    before = hashes()
    with tempfile.TemporaryDirectory(dir=os.environ.get('HALO2_TEST_SCRATCH'), prefix='world-command-') as folder:
        path = Path(folder)
        verified, refusals, sites = fixtures(path, args.syntax, args.compiler)
        output = path / 'command'
        cmd = [args.compiler, '-std=c++20', '-O1' if args.sanitize else '-O2',
               '-Wall', '-Wextra', '-Wno-missing-field-initializers', '-Wno-unused-label', '-Isrc', '-Iinclude',
               '-I' + str(path), '-fno-fast-math', '-ffp-contract=off', '-pthread']
        if args.sanitize:
            cmd.extend(['-fno-pie', '-no-pie', '-fno-omit-frame-pointer', '-fsanitize=address,undefined',
                        '-fno-sanitize-recover=all'])
        cmd.extend([str(TEST), '-o', str(output)])
        subprocess.run(cmd, check=True, cwd=ROOT)
        results = {}
        for label, count, extra in [
                ('ordinary', args.cases, {}),
                ('reference', 48, {'HALO2_REFERENCE_WORLD_COMMAND': '1'}),
                ('census', 48, {'HALO2_CENSUS_NATIVE_BRIDGES': '1'}),
                ('reporting', 48, {'HALO2_CENSUS_NATIVE_BRIDGES': '1', 'HALO2_CENSUS_COUNT_NATIVE_REPORTS': '1'})]:
            env = dict(os.environ)
            for flag in ('HALO2_REFERENCE_WORLD_COMMAND', 'HALO2_CENSUS_NATIVE_BRIDGES', 'HALO2_CENSUS_COUNT_NATIVE_REPORTS'):
                env.pop(flag, None)
            env.update(extra)
            proc = subprocess.run([str(output), str(count)], text=True, stdout=subprocess.PIPE, cwd=ROOT, env=env)
            print(label, proc.stdout.strip(), flush=True)
            if proc.returncode or 'PASS ' not in proc.stdout:
                raise SystemExit(proc.returncode or 1)
            results[label] = proc.stdout.splitlines()
        if before != hashes():
            raise RuntimeError('Command inputs changed while running the differential')
        if args.report:
            report = dict(inputs=before, verified=verified, changed_sources_refused=refusals, sites=sites,
                          syntax=args.syntax, sanitized=args.sanitize, cases_per_owner=args.cases, results=results,
                          compile=' '.join(cmd).replace(str(path), '@SCRATCH@').replace(str(ROOT), '@SOURCE@'))
            args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
