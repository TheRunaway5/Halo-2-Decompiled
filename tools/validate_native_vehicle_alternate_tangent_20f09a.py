#!/usr/bin/env python3
"""Check the alternate tangent stage against retained TU1.5 and original i386."""

import argparse
from collections import Counter
import json
import os
from pathlib import Path
import re

import native_vehicle_alternate_tangent_20f09a_replacements as binding
from instrument_native_execution import instrument_translation
from specialize_native_operands import specialize
from validate_native_vehicle_wheel_offset_20e414 import COMPOSITION, FIXTURE, ROOT, SOURCE, run


HEADER = 'src/physics/vehicles/native_tu15_vehicle_alternate_tangent_20f09a.hpp'
FLAG = 'HALO2_REFERENCE_VEHICLE_ALTERNATE_TANGENT_20F09A'
ENTRY, END, DELTA = 0x20f09a, 0x20f187, 0x4900
ORIGINAL = '4051a3b497836e85377f377e40fe679a2ec751ebe4082a65d8838974aac6bf44'


def fixture_for_alternate_tangent(source):
    """Use the wheel provider harness with inputs specific to this interval."""
    start = source.index('    const auto material = 0x69100000u + i * 0x40u;')
    end = source.index('\n#endif', start)
    inputs = '''    for (const auto offset : {0x38u, 0x60u, 0x64u, 0x68u, 0x7cu, 0x80u, 0x9cu, 0xa0u, 0xa4u})
        input.memory.put(sp + offset, next());
    input.memory.put(wheel + 0x8cu, next());
    for (auto address : {0x465030u, 0x46a0d0u}) input.memory.put(address, 0x3f800000u);
    for (auto address : {0x46503cu, 0x46a0dcu}) input.memory.put(address, 0xbf800000u);
    for (auto address : {0x465048u, 0x46a0e8u}) input.memory.put(address, 0u);
    for (auto reg : {3u, 4u, 5u, 6u, 7u}) input.abi.xmm[reg][0] = next();
    if (i % 8u < 4u) {
        const auto sign = (i & 1u) ? 0x80000000u : 0u;
        input.abi.xmm[3][0] = (i & 2u) ? 0u : (0x3f900001u | sign);
        input.abi.xmm[4][0] = (i & 2u) ? 0u : (0x3fc00001u | sign);
        input.abi.xmm[5][0] = (i == 3u) ? 0x7fc12345u : (i & 2u) ? 0u : (0x3f400001u | sign);
        input.abi.xmm[6][0] = 0x3f000001u;
        input.abi.xmm[7][0] = 0x3f000001u;
        input.memory.put(sp + 0x7cu, 0x3f000001u);
        input.memory.put(sp + 0x80u, 0x3f000001u);
    }
    if (hardware) {
        const auto precision = std::array{0u, 2u, 3u}[(i / 8u) % 3u];
        const auto rounding = (i / 24u) % 4u;
        input.abi.x87_depth = 0;
        input.abi.x87_status = 0;
        input.abi.floating_point = SourcePhysicsFactoryFloatingPoint{
            std::uint16_t(0x7fu | (precision << 8u) | (rounding << 10u)),
            0x1f80u | (rounding << 13u) | ((i & 4u) ? 0x8040u : 0u)};
    }'''
    source = source[:start] + inputs + source[end:]
    replacements = (
        ('"physics/vehicles/native_tu15_vehicle_contact_surface_20f187.hpp"', f'"{HEADER.removeprefix("src/")}"'),
        ('halo2::native_vehicle_contact_surface_20f187_detail', binding.DETAIL),
        ('HALO2_REFERENCE_VEHICLE_CONTACT_SURFACE_20F187', FLAG),
        ('(i & 3u ? wheel_stage::with_contact : wheel_stage::without_contact)', 'wheel_stage::continuation'),
        ('const auto exit = bridge(state);\n        const auto expected_exit = i & 3u ? with_contact : without_contact;',
         'const auto exit = original::selected(state);\n        const auto expected_exit = continuation;'),
    )
    for old, new in replacements:
        if source.count(old) != 1:
            raise ValueError(f'Vehicle wheel fixture template changed near {old}')
        source = source.replace(old, new)
    return source


def authenticated_original(sites, xbe):
    from capstone.x86_const import X86_OP_IMM
    from validate_native_vehicle_motion_prologue_tu15 import NEW_PIN, Xbe, _Code, complete_body, sha256

    image = Xbe(xbe)
    if sha256(xbe.read_bytes()).hexdigest() != NEW_PIN or sha256(image.read(ENTRY, END-ENTRY)).hexdigest() != ORIGINAL:
        raise ValueError('Vehicle alternate tangent i386 image changed')
    code = _Code(image, '.text')
    for pc, successor in zip(sites, [*sites[1:], END], strict=True):
        insn = code.at(pc)
        if insn.address != pc or pc + insn.size != successor or insn.mnemonic.startswith('call'):
            raise ValueError(f'Vehicle alternate tangent original instruction changed at {pc:x}')
    outside_instructions = (code.at(pc) for pc in complete_body(code, 0x20e350).code if pc not in sites)
    outside = [(insn.address, insn.operands[0].imm) for insn in outside_instructions
               if insn.mnemonic.startswith('j') and insn.operands[0].type == X86_OP_IMM
               and insn.operands[0].imm in sites]
    bypass = code.at(0x20f095)
    if (outside != [(0x20f04b, ENTRY)] or bypass.mnemonic != 'jmp' or bypass.operands[0].imm != END
            or bypass.address + bypass.size != ENTRY):
        raise ValueError(f'Vehicle alternate tangent outside entries changed: {outside}')
    for site, operation, target in ((0x20f135, 'jbe', 0x20f13f), (0x20f13d, 'jmp', 0x20f14d)):
        insn = code.at(site)
        if insn.mnemonic != operation or insn.operands[0].imm != target:
            raise ValueError(f'Vehicle alternate tangent original branch changed at {site:x}')
    for address, value in ((0x46a0d0, 0x3f800000), (0x46a0dc, 0xbf800000), (0x46a0e8, 0)):
        if int.from_bytes(image.read(address, 4), 'little') != value:
            raise ValueError(f'Vehicle alternate tangent original constant changed at {address:x}')
    return {'range_sha256': ORIGINAL, 'external_pairs': outside, 'direct_exit': END,
            'calls': 0, 'sites': [hex(pc) for pc in sites]}


def qualify(compiler, scratch, xbe):
    canonical = (ROOT / SOURCE).read_text()
    alias, metadata = specialize(canonical)
    if binding.HOOK not in alias or metadata.get('native_spatial_owners', []).count('20f09a') != 1:
        raise ValueError('Vehicle alternate tangent is not registered exactly once')
    if binding.install(canonical, alias) != (alias, ['20f09a']):
        raise ValueError('Vehicle alternate tangent binder is not idempotent')

    _, manifest, _ = instrument_translation(alias, canonical, SOURCE, ROOT)
    owner, = (item for item in manifest['functions'] if item['symbol'] == '209a50')
    if owner['literal_sites'] != 1452 or owner['dynamic_instruction_forwarders']:
        raise ValueError('Vehicle motion owner accounting changed')

    reference = binding.prepared_reference(canonical)
    header = (ROOT / HEADER).read_text()
    sites = binding.SITES.findall(reference)
    declared = re.findall(r'0x([0-9a-f]+)u', header.split('sites[]{', 1)[1].split('};', 1)[0])
    mapped = (ROOT / COMPOSITION).read_text().split('vehicle_sites={{\n', 1)[1].split('}};', 1)[0]
    mappings = re.findall(r'\{0x([0-9a-f]+)u,0x([0-9a-f]+)u\}', mapped)
    actual = [int(pc, 16)+DELTA for pc in sites]
    expected = list(zip(sites, (f'{pc:x}' for pc in actual), strict=True))
    start = mappings.index(expected[0])
    if sites != declared or mappings[start:start+len(sites)] != expected:
        raise ValueError('Vehicle alternate tangent actual instruction map changed')
    original = authenticated_original(actual, xbe) if xbe else None

    body, selected = binding.stage_of(alias)
    suffix = f'\nL{binding.END}: return 0x{binding.END}u;\n}}\n'
    (scratch / 'vehicle_wheel_offset_owner.inc').write_text(
        'static std::uint32_t retained(MotionState &s) {\n' + reference + suffix +
        'static std::uint32_t selected(MotionState &s) {\n' + selected[0] + suffix)
    fixture = (ROOT / FIXTURE).read_text()
    test = scratch / 'alternate-tangent-fixture.cpp'
    test.write_text(fixture_for_alternate_tangent(fixture))
    flags = ['-std=c++20', '-O2', '-g0', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
             '-DHALO2_TEST_VEHICLE_CONTACT_SURFACE',
             *(f'-I{path}' for path in (ROOT / 'include', ROOT / 'src', ROOT / 'tests', scratch))]
    profiles = {}
    env = dict(os.environ, **{FLAG: ''})
    for name, count, extra in (
        ('release', 256, []),
        ('sanitized', 64, ['-O1', '-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-no-pie']),
    ):
        binary = scratch / name
        run([compiler, *flags, *extra, test, '-o', binary], scratch)
        profiles[name] = {mode: json.loads(run([binary, str(count), mode], scratch, env))
                          for mode in ('native', 'reference')}
    hardware = None
    if xbe:
        from validate_native_vehicle_motion_prologue_tu15 import compare, original_execution

        args = [scratch / 'release', '96', 'hardware']
        rows = json.loads(run(args, scratch, env))
        rollback = json.loads(run(args, scratch, dict(env, **{FLAG: '1'})))
        if rows != rollback:
            raise ValueError('Vehicle alternate tangent rollback hardware fixtures differ from native')
        reference_rows = original_execution(rows, (ENTRY,), set(actual), scratch, xbe)
        hardware = compare(rows, reference_rows, set(actual), set())
        hardware['sign_branches'] = dict(Counter('negative_or_unordered' if 0x20f13f in row['instructions'] else
                                                 'positive' for row in reference_rows['cases']))
        hardware['matched_reference_rollback'] = True
    return dict(passed=True, scratch=str(scratch), profiles=profiles, original=original, hardware=hardware,
                specialization_sha256=binding.digest(alias), bound_owner_sha256=binding.digest(body[0]),
                native_header_sha256=binding.digest(header), wheel_fixture_sha256=binding.digest(fixture),
                alternate_fixture_sha256=binding.digest(test.read_text()), retained_large_artifacts=[])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--xbe', type=Path)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    result = qualify(args.compiler, Path(os.environ['HALO2_TEST_SCRATCH']), args.xbe)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(result, indent=2) + '\n')


if __name__ == '__main__':
    main()
