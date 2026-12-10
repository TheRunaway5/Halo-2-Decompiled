#!/usr/bin/env python3
"""Compare release-call setup with pinned TU1.5 and original physical i386."""

import argparse
from collections import Counter
from hashlib import sha256
import json
import os
from pathlib import Path
import re

from instrument_native_execution import instrument_translation
import native_vehicle_contact_output_20f6e0_replacements as previous
import native_vehicle_contact_release_call_20f8f4_replacements as binding
from specialize_native_operands import specialize
from validate_native_vehicle_wheel_offset_20e414 import COMPOSITION, ROOT, SOURCE, run


HEADER = 'src/physics/vehicles/native_tu15_vehicle_contact_release_call_20f8f4.hpp'
CHILD = 'src/physics/vehicles/physics_vehicle_contact_state_tu15_generated.cpp'
FIXTURE = 'tests/native_tu15_vehicle_contact_release_call_20f8f4_tests.cpp'
FLAG = 'HALO2_REFERENCE_VEHICLE_CONTACT_RELEASE_CALL_20F8F4'
ENTRY, CALL, RETURN, NEXT, TARGET, DELTA = 0x20f8f4, 0x20f8f9, 0x20f8fe, 0x20f900, 0x20fcb0, 0x4900
ORIGINAL_PIN = 'b9d16725ffb728b4b7b26dee469bbbc158b5305122df15c267d39667b3fbe906'


def compare_original(binary, scratch, xbe, actual, env):
    from capstone.x86_const import X86_OP_IMM
    from validate_native_vehicle_motion_prologue_tu15 import NEW_PIN, Xbe, _Code, compare, complete_body, original_execution

    image = Xbe(xbe)
    assert sha256(xbe.read_bytes()).hexdigest() == NEW_PIN
    assert sha256(image.read(ENTRY, NEXT-ENTRY)).hexdigest() == ORIGINAL_PIN
    code = _Code(image, '.text')
    for pc, following in zip(actual, [*actual[1:], NEXT], strict=True):
        insn = code.at(pc)
        assert insn.address == pc and pc + insn.size == following
    call = code.at(CALL)
    assert call.mnemonic == 'call' and call.operands[0].imm == TARGET and call.address + call.size == RETURN
    exits = (0x20eab2, 0x20f8f2)
    for pc, branch, destination in zip(exits, ('jne', 'jmp'), (ENTRY, NEXT), strict=True):
        insn = code.at(pc)
        assert insn.mnemonic == branch and insn.operands[0].type == X86_OP_IMM and insn.operands[0].imm == destination
    assert code.at(exits[1]).address + code.at(exits[1]).size == ENTRY
    outer = (code.at(pc) for pc in complete_body(code, 0x20e350).code if pc not in actual)
    assert [(insn.address, insn.operands[0].imm) for insn in outer if insn.mnemonic.startswith('j') and
            insn.operands[0].type == X86_OP_IMM and insn.operands[0].imm in actual] == [(exits[0], ENTRY)]

    args = [binary, '112', 'hardware']
    native = json.loads(run(args, scratch, env))
    rollback = json.loads(run(args, scratch, dict(env, **{FLAG: '1'})))
    if native != rollback:
        raise ValueError('Vehicle contact release physical cases differ under rollback')
    child = complete_body(code, TARGET)
    assert child.exits and [pc for pc in child.code if code.at(pc).mnemonic == 'ret'] == [0x20fd6b]
    assert code.at(0x20fd6b).op_str == '8'
    original = original_execution(native, (ENTRY,), set(actual) | set(child.code), scratch, xbe)
    result = compare(native, original, set(actual), set())
    mode_counts = Counter(row['mode'] for row in native)
    child_covered = set()
    for before, observed in zip(native, original['cases'], strict=True):
        pcs = observed['instructions']
        if not before['mode']:
            assert pcs.count(TARGET) == pcs.count(RETURN) == 1 and pcs[-1] == RETURN
            child_covered.update(set(pcs) & set(child.code))
        else:
            assert TARGET not in pcs
    result.update(parent_sites=len(actual), real_child_returns=mode_counts[0],
                  child_observed_sites=len(child_covered), pre_commit_prefixes=sum(mode_counts[i] for i in (1, 2, 3)),
                  post_commit_prefixes=sum(mode_counts[i] for i in (4, 5, 6)), matched_rollback=True,
                  original_pc_pairs={'incoming':[hex(exits[0]), hex(ENTRY)], 'call':[hex(CALL), hex(TARGET)],
                                     'child_return':[hex(0x20fd6b), hex(RETURN)], 'advance':hex(NEXT)},
                  original_scope_sha256=ORIGINAL_PIN)
    return result


def qualify(compiler, scratch, xbe, report):
    canonical = (ROOT / SOURCE).read_text()
    active, metadata = specialize(canonical)
    registered = '20f8f4' in metadata.get('native_spatial_owners', [])
    alias, owners = binding.install(canonical, active)
    if not registered or owners != ['20f8f4'] or binding.install(canonical, alias) != (alias, owners) or active != alias:
        raise ValueError('Vehicle contact release did not bind exactly once')
    if previous.install(canonical, alias)[0] != alias:
        raise ValueError('Vehicle contact release affected preceding contact output')
    _, manifest, _ = instrument_translation(alias, canonical, SOURCE, ROOT)
    owner, = (row for row in manifest['functions'] if row['symbol'] == '209a50')
    if owner['literal_sites'] != 1452 or owner['dynamic_instruction_forwarders']:
        raise ValueError('Vehicle contact release changed owner accounting identity')

    retained = binding.reference(canonical)
    sites = binding.SITES.findall(retained)
    actual = [int(pc, 16)+DELTA for pc in sites]
    header = (ROOT / HEADER).read_text()
    declared = re.findall(r'0x([0-9a-f]+)u', header.split('sites[]{', 1)[1].split('};', 1)[0])
    remap = (ROOT / COMPOSITION).read_text().split('vehicle_sites={{\n', 1)[1].split('}};', 1)[0]
    mappings = re.findall(r'\{0x([0-9a-f]+)u,0x([0-9a-f]+)u\}', remap)
    expected = list(zip(sites, (f'{pc:x}' for pc in actual), strict=True))
    start = mappings.index(expected[0])
    if sites != declared or mappings[start:start+len(sites)] != expected:
        raise ValueError('Vehicle contact release original remap changed')
    body, selected = binding.stage_of(alias)
    suffix = f'\nL{binding.END}: return 0x{binding.END}u;\n}}\n'
    (scratch / 'vehicle_contact_release_owner.inc').write_text(
        'static std::uint32_t retained(MotionState &s) {\n' + retained + suffix +
        'static std::uint32_t selected(MotionState &s) {\n' + selected[0] + suffix)

    flags = ['-std=c++20', '-O2', '-g0', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
             *(f'-I{path}' for path in (ROOT / 'include', ROOT / 'src', ROOT / 'tests', scratch))]
    env = dict(os.environ, **{FLAG: ''})
    report.update(registered=registered, header_sha256=binding.digest(header),
                  binder_sha256=binding.digest(Path(binding.__file__).read_text()), alias_sha256=binding.digest(alias),
                  bound_owner_sha256=binding.digest(body[0]), child_source_sha256=binding.digest((ROOT / CHILD).read_text()),
                  fixture_sha256=binding.digest((ROOT / FIXTURE).read_text()), remapped_sites=actual, profiles={})
    for profile, count, extra in (
        ('release', 64, []),
        ('sanitized', 32, ['-O1', '-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-no-pie']),
    ):
        binary = scratch / profile
        run([compiler, *flags, *extra, ROOT / FIXTURE, ROOT / CHILD, '-o', binary], scratch)
        report['profiles'][profile] = {mode: json.loads(run([binary, str(count), mode], scratch, env))
                                       for mode in ('native', 'reference')}
    if xbe:
        report['hardware'] = compare_original(scratch / 'release', scratch, xbe, actual, env)
    report['passed'] = True


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', default='c++')
    parser.add_argument('--xbe', type=Path)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    report = dict(passed=False, scratch=str(scratch), retained_large_artifacts=[])
    try:
        qualify(args.compiler, scratch, args.xbe, report)
    except Exception as error:
        report['error'] = str(error)
        raise
    finally:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
