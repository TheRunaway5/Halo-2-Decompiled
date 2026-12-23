#!/usr/bin/env python3
"""Exercise the TU1.5 sound calls made under the live birth-color collector."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess

import native_frame_misc_replacements as misc
import native_frame_move_contacts as contacts
from validate_native_update_queries_tu15 import literal

ROOT = Path(__file__).resolve().parents[1]
TEST = ROOT / 'tests/native_tu15_firing_audio_tests.cpp'
UNITS = {
    'physics/physics_live_support': ('224740', '18fe80', '18ff60', '1902a0'),
    'runtime/source_map_world_support': ('228220',),
    'audio/source_sound_properties': ('18fe80', '18ff60'),
    'audio/source_sound_scalar': ('228220',),
    'audio/source_sound_gain': ('228220',),
    'audio/source_loop_combined_publication': ('228220',),
}
AUTHORS = {'18fe80': 'source_extra_info', '18ff60': 'tag_extra_info', '228220': 'class_lookup'}


def digest(s):
    return hashlib.sha256(s.encode()).hexdigest()


def source(unit):
    return ROOT / f'src/{unit}_tu15_generated.cpp'


def author(name):
    return ROOT / f'tests/native_tu15_sound_{name}_tests.cpp'


def fingerprints():
    paths = [Path(__file__), Path(misc.__file__), Path(contacts.__file__), TEST,
             ROOT/'tools/native_frame_update_actions.py', ROOT/'tools/validate_native_update_queries_tu15.py',
             *map(source, UNITS), *map(author, AUTHORS.values())]
    hashes = {}
    while paths:
        p = paths.pop().resolve()
        key = str(p.relative_to(ROOT))
        if key in hashes:
            continue
        text = p.read_text()
        hashes[key] = digest(text)
        if p.suffix == '.hpp' or p == TEST:
            for name in re.findall(r'^#include "(.+)"', text, re.M):
                for base in (p.parent, ROOT/'src', ROOT/'include'):
                    if (base/name).is_file():
                        paths.append(base/name)
                        break
    return hashes


def fixtures():
    # Reuse the existing authored input banks without any reference code.
    result = []
    for entry, name in AUTHORS.items():
        text = author(name).read_text()
        constants = text[text.index('namespace {'):text.index('void tail_def_child')] + '}\n' if entry == '18fe80' else ''
        body = text.split('} // namespace original', 1)[1]
        body = body[body.index('namespace {'):body.index('bool native(')]
        result.append('namespace input_' + entry + ' {\n' + constants + body + '\n}}\n')
    return ''.join(result)


def extract(work, report):
    code, rows = [], []
    for unit, names in UNITS.items():
        raw = source(unit).read_text()
        for name in names:
            helpers = []
            if name == '224740':
                original = contacts.authenticate(raw, name)
                active = contacts.body(contacts.install(raw, raw)[0], name)
                prefix = contacts.prefix(name, original)
                children, _, _, resumes = contacts.calls(original)
            else:
                if not misc.admitted(raw, name):
                    raise ValueError('Unrecognized sound binding ' + name)
                owned = misc.body(raw, name)
                original = owned[0]
                installed, seen = misc.install(raw, raw, [name])
                if seen != [name]:
                    raise ValueError('Missing installed sound binding ' + name)
                active = misc.body(installed, name)[0]
                prefix = misc.prefix(name, owned)
                children = misc.children(name, owned, 'direct')
                resumes = misc.OWNERS[name].get('continuations', ())
                helpers.append(misc.reference(name, owned))
            altered = raw.replace(original, original.replace('0x'+name+'u', '0x101u', 1), 1)
            if name == '224740':
                try:
                    contacts.authenticate(altered, name)
                except ValueError:
                    pass
                else:
                    raise ValueError('Changed linked sound query admitted')
            elif misc.admitted(altered, name):
                raise ValueError('Changed sound query admitted ' + name)
            if original not in raw or active.count(prefix) != 1:
                raise ValueError('Installed sound prefix drift ' + name)
            if 'selected(' in original:
                selector = re.search(r'^std::uint32_t selected\([^\n]+', raw, re.M)
                literals = re.findall(r'selected\((0x[a-f0-9]+u),s\.image\)', original)
                if (not selector or len(literals) != original.count('selected(') or
                        any(selector[0].count(f'case {v}:return {v};') != 1 for v in literals)):
                    raise ValueError('Sound operand does not resolve to itself ' + name)
            # Expose initial refusal to the harness. A refused admission must
            # not count as a successful native result through a matching fallback.
            if 'case 0xffffffffu:break;' in prefix:
                bridge = prefix.replace('case 0u:return;', 'case 0u:return true;')
                bridge = bridge.replace('case 0xffffffffu:break;', 'case 0xffffffffu:return false;')
                candidate = active.replace(prefix, '', 1).replace('static void run_', 'bool candidate_', 1)
                candidate = candidate.replace('return;', 'return true;').replace('{\n', '{\n' + bridge, 1)
                candidate = literal(candidate)
            else:
                if prefix.count(')return;') != 1:
                    raise ValueError('Changed sound bridge guard ' + name)
                candidate = 'bool candidate_' + name + '(WorldState &s) {' + prefix.replace(
                    ')return;', ')return true;') + '\nreturn false;\n}'
            key = f'sound{len(rows)}'
            wrappers = [f'void run_{child}(WorldState &s) {{ child(s,0x{child}); }}' for child in children]
            code.append('\n'.join(['namespace '+key+' {', *wrappers, *helpers,
                                  original.replace('static void run_', 'void original_', 1), candidate, '}']))
            rows.append(f'Owner{{0x{name},"{unit}",{key}::original_{name},{key}::candidate_{name}}}')
            report.setdefault('owners', {})[unit+'/'+name] = dict(
                canonical=digest(original), installed=digest(active), resumes=resumes)
    code.append('constexpr std::array owners{\n' + ',\n'.join(rows) + '\n};')
    material = fixtures() + '\n'.join(code)
    (work/'firing_audio.inc').write_text(material)
    report['fixture_sha256'] = digest(material)
    report['mutations_refused'] = len(rows)


def validate(args, scratch, report):
    report['inputs'] = fingerprints()
    extract(scratch, report)
    binary = scratch/'firing-audio'
    command = [args.compiler, '-std=c++20', '-O2', '-ffp-contract=off', '-fno-fast-math', '-frounding-math',
               '-Wno-ignored-attributes', '-pthread', '-Iinclude', '-Isrc', '-Itests', '-I'+str(scratch),
               str(TEST), '-o', str(binary)]
    if args.sanitizers:
        command[1:1] = ['-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
    report['command'] = command
    build = subprocess.run(command, cwd=ROOT, capture_output=True, text=True, timeout=300)
    if build.returncode:
        raise ValueError(build.stderr[:3500])
    for mode in ('observed', 'control', 'owner_controls'):
        env = os.environ.copy()
        if mode == 'control':
            env['HALO2_REFERENCE_PARTICLE_BIRTH_OBSERVER'] = '1'
        if mode == 'owner_controls':
            for key in ('MOVE_CONTACTS', 'UPDATE_COMMON', 'SOUND_SOURCE_EXTRA_INFO',
                        'SOUND_TAG_EXTRA_INFO', 'SOUND_CLASS_LOOKUP'):
                env['HALO2_REFERENCE_'+key] = '1'
        run = subprocess.run([binary, str(args.samples)], capture_output=True, text=True, timeout=180, env=env)
        report[mode] = [json.loads(line) for line in run.stdout.splitlines()]
        if run.returncode:
            raise ValueError(run.stderr[-2500:])
        if {r['owner'] for r in report[mode]} != set(report['owners']):
            raise ValueError('Missing audio coverage')
    if report['inputs'] != fingerprints():
        raise ValueError('Input changed while validating observed sound paths')
    report['passed'] = True


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--samples', type=int, default=128)
    parser.add_argument('--sanitizers', action='store_true')
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    if not os.environ.get('HALO2_TEST_SCRATCH') or args.samples < 32:
        parser.error('Use tools/run_test.py and at least 32 samples')
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    report = dict(passed=False, scratch_owner=str(scratch), retained_large_artifacts=[])
    try:
        validate(args, scratch, report)
    except Exception as error:
        report['error'] = repr(error)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2)+'\n')
    print(json.dumps({k: v for k, v in report.items() if k in ('passed', 'error', 'observed')}))
    return 0 if report['passed'] else 1


if __name__ == '__main__':
    raise SystemExit(main())
