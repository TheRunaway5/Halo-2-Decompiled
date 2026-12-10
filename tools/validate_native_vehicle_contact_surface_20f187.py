#!/usr/bin/env python3
"""Compare the active vehicle surface stage and its pinned translated path."""

import argparse
import json
import os
from pathlib import Path
import re

import native_vehicle_contact_surface_20f187_replacements as surface_binding
import native_vehicle_contact_weight_20f209_replacements as weight_binding
import native_vehicle_motion_return_20fb5b_replacements as return_binding
import native_vehicle_slip_impulse_20f2d7_replacements as impulse_binding
from instrument_native_execution import instrument_translation
from specialize_native_operands import specialize
from validate_native_vehicle_wheel_offset_20e414 import COMPOSITION, FIXTURE, ROOT, SOURCE, run


def qualify(compiler, scratch, xbe, stage):
    weight = stage=='weight'
    epilogue = stage=='epilogue'
    impulse = stage=='impulse'
    binding, scope, header_stem, original_end = {
        'surface': (surface_binding,'20f187','contact_surface',0x20f209),
        'weight': (weight_binding,'20f209','contact_weight',0x20f2d7),
        'epilogue': (return_binding,'20fb5b','motion_return',0x20fbae),
        'impulse': (impulse_binding,'20f2d7','slip_impulse',0x20f3a8),
    }[stage]
    header_path = f'src/physics/vehicles/native_tu15_vehicle_{header_stem}_{scope}.hpp'
    hook = binding.DISPATCH if weight else binding.HOOK
    canonical = (ROOT / SOURCE).read_text()
    alias, metadata = specialize(canonical)
    if hook not in alias:
        alias, owners = binding.install(canonical, alias)
        if owners != [scope]:
            raise ValueError(f'Vehicle contact {scope} did not bind')
    elif metadata.get('native_spatial_owners', []).count(scope) != 1:
        raise ValueError(f'Vehicle contact {scope} is not registered exactly once')
    if binding.install(canonical, alias) != (alias, [scope]):
        raise ValueError(f'Vehicle contact {scope} binder is not idempotent')

    _, manifest, _ = instrument_translation(alias, canonical, SOURCE, ROOT)
    owner, = (row for row in manifest['functions'] if row['symbol'] == '209a50')
    if owner['literal_sites'] != 1452 or owner['dynamic_instruction_forwarders']:
        raise ValueError('Vehicle owner accounting changed')

    raw_body = binding.OWNER.search(canonical)[0]
    if weight:
        _, _, raw = binding.interval(raw_body,binding.RAW_START,binding.RAW_END)
    elif epilogue:
        _, _, raw = binding.interval(raw_body)
    elif impulse:
        _, _, raw = binding.interval(raw_body,binding.RAW_START)
    else:
        _, _, raw = binding.interval(raw_body,binding.RAW_END)
    translated = re.sub(r'if\(s\.services\.instruction\)\{s\.services\.instruction\((0x[0-9a-f]+u)\);\}',
                        r's.instruction_literal(\1);', raw)
    if impulse:
        for canonical, remapped in (('4650f4', '46a194'), ('46504c', '46a0ec')):
            translated = translated.replace(f'selected(0x{canonical}u,s.image)',
                f'(s.image==SourcePhysicsContactImage::MapPack11?0x{canonical}u:0x{remapped}u)')
    reference = translated if epilogue else binding.reference(translated)
    sites = binding.SITES.findall(reference)
    header = (ROOT / header_path).read_text()
    declared = re.findall(r'0x([0-9a-f]+)u', header.split('sites[]{', 1)[1].split('};', 1)[0])
    mapped = (ROOT / COMPOSITION).read_text().split('vehicle_sites={{\n', 1)[1].split('}};', 1)[0]
    mappings = re.findall(r'\{0x([0-9a-f]+)u,0x([0-9a-f]+)u\}', mapped)
    expected = [(pc, f'{int(pc,16)+0x4900:x}') for pc in sites]
    start = mappings.index(expected[0])
    if sites != declared or mappings[start:start+len(sites)] != expected:
        raise ValueError('Vehicle contact surface instruction map changed')

    body = binding.OWNER.search(alias)[0]
    if epilogue:
        start = body.index(hook)
        selected = body[start:body.index(binding.END,start)]
        text = ''.join(f'static std::uint32_t {name}(MotionState &s) {{\n' +
                       code.replace('return;','return 1u;') +
                       'throw std::logic_error("Missing vehicle RET 12");\n}\n'
                       for name,code in (('retained',reference),('selected',selected)))
    elif impulse:
        start = body.index(hook)
        selected = body[start:body.index(binding.END,start)]
        text = ''.join(f'static std::uint32_t {name}(MotionState &s) {{\n'+code+
                       'L20aafc: return 0x20aafcu;\n}\n'
                       for name,code in (('retained',reference),('selected',selected)))
    elif weight:
        start = body.index('    std::uint32_t contact_weight_entry;\n' + binding.START)
        selected = body[start:body.index(binding.END,start)]
        if impulse_binding.HOOK in selected:
            selected = selected.split(impulse_binding.HOOK,1)[0]+impulse_binding.START
        text = ('static std::uint32_t retained(MotionState &s,std::uint32_t entry) {\n'
                'if (entry==0x20a94cu) goto L20a94c;\n' + reference +
                'return 0x20a9d7u;\nL20aaa8: return 0x20aaa8u;\n}\n'
                'static std::uint32_t selected(MotionState &s,std::uint32_t entry) {\n'
                'if (entry==0x20a94cu) goto L20a94c;\n' + selected +
                'return 0x20a9d7u;\nL20aaa8: return 0x20aaa8u;\n}\n')
    else:
        start = body.index(hook)
        stop = body.index(binding.END,start)
        if weight_binding.DISPATCH in body[start:stop]:
            stop = body.index('    std::uint32_t contact_weight_entry;\n' + weight_binding.START,start)
            final_label = 'L_contact_surface_20a909: '
        else:
            final_label = ''
        selected = body[start:stop]+final_label
        text = ('static std::uint32_t retained(MotionState &s) {\n' + reference +
                '\nreturn 0x20a909u;\nL20a94c: return 0x20a94cu;\n}\n'
                'static std::uint32_t selected(MotionState &s) {\n' + selected +
                'return 0x20a909u;\nL20a94c: return 0x20a94cu;\n}\n')
    (scratch / 'vehicle_wheel_offset_owner.inc').write_text(text)
    flags = ['-std=c++20', '-O2', '-g0', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
             '-DHALO2_TEST_VEHICLE_CONTACT_SURFACE',
             *(f'-I{path}' for path in (ROOT / 'include', ROOT / 'src', ROOT / 'tests', scratch))]
    if weight:
        flags += ['-DHALO2_TEST_VEHICLE_CONTACT_WEIGHT']
    if epilogue:
        flags += ['-DHALO2_TEST_VEHICLE_MOTION_RETURN']
    if impulse:
        flags += ['-DHALO2_TEST_VEHICLE_SLIP_IMPULSE']
    profiles = {}
    env = dict(os.environ, HALO2_REFERENCE_VEHICLE_CONTACT_SURFACE_20F187='',
               HALO2_REFERENCE_VEHICLE_CONTACT_WEIGHT_20F209='', HALO2_REFERENCE_VEHICLE_MOTION_RETURN_20FB5B='',
               HALO2_REFERENCE_VEHICLE_SLIP_IMPULSE_20F2D7='')
    for name, count, extra in (
        ('release', 128, []),
        ('sanitized', 48, ['-O1', '-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-no-pie']),
    ):
        binary = scratch / name
        run([compiler, *flags, *extra, ROOT / FIXTURE, '-o', binary], scratch)
        profiles[name] = {mode: json.loads(run([binary, str(count), mode], scratch, env))
                          for mode in ('native', 'reference')}
    hardware = None
    if xbe:
        from validate_native_vehicle_motion_prologue_tu15 import Xbe, _Code, NEW_PIN, compare, original_execution, sha256

        if sha256(xbe.read_bytes()).hexdigest() != NEW_PIN:
            raise ValueError('Original vehicle contact surface image changed')
        actual = [int(pc, 16)+0x4900 for pc in sites]
        code = _Code(Xbe(xbe), '.text')
        for pc, next_pc in zip(actual, [*actual[1:], original_end], strict=True):
            instruction = code.at(pc)
            if instruction.address != pc or instruction.size + pc != next_pc:
                raise ValueError(f'Original vehicle contact surface instruction {pc:x} changed')
        rows = json.loads(run([scratch / 'release', '48', 'hardware'], scratch, env))
        entries = sorted({row['entry'] for row in rows})
        reference = original_execution(rows, entries, set(actual), scratch, xbe)
        hardware = compare(rows, reference, set(actual), set())
    return dict(passed=True, scratch=str(scratch), profiles=profiles, remapped_sites=len(sites),
                bound_body_sha256=binding.digest(body), native_header_sha256=binding.digest(header),
                hardware=hardware, retained_large_artifacts=[])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--xbe', type=Path)
    modes = parser.add_mutually_exclusive_group()
    modes.add_argument('--weight', dest='stage', action='store_const', const='weight')
    modes.add_argument('--epilogue', dest='stage', action='store_const', const='epilogue')
    modes.add_argument('--impulse', dest='stage', action='store_const', const='impulse')
    parser.set_defaults(stage='surface')
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    result = qualify(args.compiler, Path(os.environ['HALO2_TEST_SCRATCH']), args.xbe, args.stage)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(result, indent=2) + '\n')


if __name__ == '__main__':
    main()
