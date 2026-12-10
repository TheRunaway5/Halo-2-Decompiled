#!/usr/bin/env python3
"""Compare the installed LiveSupport damage tail with original Xbox TU1.5."""

import argparse
import json
import os
from pathlib import Path
import re
import struct

from native_live_object_damage_tail_replacements import BOUND, PHASES
from validate_native_projectile_response_selector_tu15 import (
    HEADERS, HIT, INITIAL_GP, INITIAL_XMM, NEW_DEFAULT, NEW_PIN, POOL, ROW, SEED, STACK,
    Xbe, create_hardware_probe, original_case, sha, verify_prepared,
)


START, RETURN, LOOP = 0xda538, 0xda828, 0xda1b2
FRAME, BODY, RESPONSE = STACK + 0x800, STACK + 0x1000, ROW + 0x200
INSTALLER = 'tools/native_live_object_damage_tail_replacements.py'
CANDIDATE = 'src/gameplay/units/native_tu15_damage_tail_observation.hpp'
HEADERS_FOR_TAIL = [f'gameplay/units/native_tu15_damage_{name}.hpp' for name, _ in PHASES.values()]
HEADERS_FOR_TAIL.extend(('physics/runtime/native_tu15_matrix_leaves.hpp', 'physics/runtime/physics_world_runtime_internal.hpp'))
BOUND_SPAN = re.compile(r'^Lda538:[\s\S]*?(?=^throw std::runtime_error\("Original solver fell outside authenticated CFG"\);)', re.M)
# Original call site, callee entry, address of the callee's authenticated
# return, and original argument stack discard past that return word.
EDGES = (
    (0xda54d, 0xde780, 0xde85f, 0), (0xda59e, 0xd8fc0, 0xd903b, 0),
    (0xda5c3, 0xd8d50, 0xd8faf, 16), (0xda62e, 0xdb660, 0xdb9cf, 16),
    (0xda67c, 0xdd760, 0xdda00, 8), (0xda6bc, 0xda830, 0xdad25, 16),
    (0xda6d4, 0xdb200, 0xdb563, 12), (0xda76d, 0xb9390, 0xb93db, 0),
    (0xda7a6, 0xde1d0, 0xde4f5, 12), (0xda7c1, 0xdb9e0, 0xdbb87, 4),
    (0xda7e2, 0xdbb90, 0xdc07e, 4), (0xda7fb, 0xba570, 0xba62a, 4),
)


def word(value):
    return struct.pack('<I', value & 0xffffffff)


def scalar(value):
    return struct.pack('<f', value)


def controls():
    fixtures = (
        ('direct_body', {}),
        ('projectile_report', {'shield_delta': .9, 'body_a': .3}),
        ('damage_already_reported', {'reported': 1}),
        ('impulse_without_body_or_vitality', {'definition': 0x240, 'request': 0x20}),
        ('shield_reset_and_death', {'instigator_flags': 1, 'shield_delta': 1.2}),
        ('ancestor_amount_and_next_receiver', {'count': 3, 'index': 1, 'report_index': 1, 'secondary': 1}),
        ('primary_region_damage', {'request': 1}),
        ('passenger_and_aftermath', {'header_type': 1, 'effect_link': 0x77430001, 'aftermath': 4}),
        ('death_report_afterbody', {'response_flags': 4}),
        ('mode_four_suppresses_delivery_flag_and_death', {'mode': 4, 'response_flags': 4}),
        ('negative_and_unordered_impulses', {'shield_vitality': float('nan'), 'body_a': -.75, 'body_b': float('nan')}),
    )
    for label, opts in fixtures:
        get = opts.get
        gp = list(INITIAL_GP)
        gp[3] = get('instigator_flags', 0)
        gp[4], gp[6], gp[7] = FRAME, RESPONSE, get('index', 0)
        body = bytearray(0x150)
        for offset, data in ((0xb4, word(get('effect_link', -1))), (0xe8, scalar(get('shield_vitality', .6))),
                             (0xec, scalar(.45)), (0xf0, scalar(.8))):
            body[offset:offset+4] = data
        frame = bytearray(0x124)
        frame[0x13] = get('secondary', 0)
        frame[0x15] = get('reported', 0)
        frame[0x16] = get('secondary', 0)
        for offset, data in (
            (0x18, word(BODY)), (0x1c, word(get('report_index', 0))), (0x20, word(ROW)),
            (0x24, word(RESPONSE)), (0x2c, word(get('count', 1))), (0x30, word(12)),
            (0x38, word(RESPONSE)), (0x50, scalar(.75)), (0x54, scalar(get('shield_delta', 0.))),
            (0x58, scalar(get('body_a', .5))), (0x5c, scalar(get('body_b', .7))),
            (0x60, word(get('aftermath', 0))), (0x64, word(get('response_flags', 0))),
            (0x70, word(0x23340001)), (0x74, word(0x22340002)), (0x78, word(0x12340003)),
            (0xb4, word(3)), (0x104, word(RETURN)), (0x10c, word(0x23340001)),
        ):
            frame[offset:offset+4] = data
        initial = [(FRAME, bytes(frame)), (BODY, bytes(body)), (HIT + 4, word(get('request', 0))),
                   (ROW + 4, word(get('definition', 0))), (RESPONSE, word(3)), (RESPONSE + 0xcc, word(91)),
                   (POOL + 0x44, word(HEADERS)), (HEADERS + 15, bytes((get('header_type', 0),))),
                   (SEED + 0xc, bytes((get('mode', 1),)))]
        yield label, initial, gp


def provider_epilogues(image):
    providers = []
    for site, target, epilogue, pop in EDGES:
        assert image.read(site, 5) == b'\xe8' + word(target - site - 5)
        code = b'\xc2' + struct.pack('<H', pop) if pop else b'\xc3'
        assert image.read(epilogue, len(code)) == code
        providers.append((target, code))
    return providers


def provider_driver():
    headers = '\n'.join(f'#include "{header}"' for header in HEADERS_FOR_TAIL)
    driver = r'''
template<class State>
void dispatch(State &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("Unexpected tail dispatch");
    const auto address = s.pop();
    switch (site) {
@SITES@
    default: throw std::runtime_error("Unexpected damage provider");
    }
}

template<class State>
void run_ba570(State &s) {
    dispatch(s, 0xba570u, 0xda7fbu, false);
}
'''
    sites = '\n'.join(f'    case {site:#x}u:\n'
                      f'        if (target != {target:#x}u || address != {site+5:#x}u) '
                      'throw std::runtime_error("Original damage provider frame changed");\n'
                      f'        s.gp[4] += {pop}u;\n        return;'
                      for site, target, _, pop in EDGES)
    return headers + '\n' + driver.replace('@SITES@', sites)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    image = Xbe(NEW_DEFAULT)
    assert sha(image.data) == NEW_PIN
    providers = provider_epilogues(image)
    constants = [(0x4ecbd0, word(POOL)), (0x4f3218, word(SEED)),
                 *((pc, image.read(pc, 4)) for pc in (0x46a0d0, 0x46a0e8, 0x46a0ec))]
    pins = {f'src/{path}': sha(Path('src', path).read_bytes()) for path in HEADERS_FOR_TAIL}
    exits = (RETURN, LOOP)
    commands = create_hardware_probe(image, scratch, START, RETURN, exits, constants, providers=providers)
    cases = []
    for label, initial, gp in controls():
        expected = original_case(image, scratch, initial, label, START, RETURN, exits, constants, gp, INITIAL_XMM,
                                 providers=providers, instruction_limit=300)
        cases.append(dict(name=label, initial=[(addr, list(raw)) for addr, raw in initial], gp=gp,
                          xmm=INITIAL_XMM, expected=expected))
    assert {case['expected']['route'] for case in cases} == set(exits)
    call_visits = {f'{site:x}': sum(case['expected']['trace'].count(site) for case in cases) for site, *_ in EDGES}
    assert all(call_visits.values()), call_visits
    probe = BOUND.replace('    return;\n', f'    return {RETURN:#x}u;\n')
    installed = verify_prepared(scratch, cases, constants, CANDIDATE, INSTALLER, 'da538', BOUND_SPAN,
                                '::DamageAncestorAmount{s,', exits, probe_branch=probe, preamble=provider_driver())
    assert installed['prepared_branch_sha256'] == sha(BOUND.encode())
    assert all(sha(Path(path).read_bytes()) == digest for path, digest in pins.items())
    installed['source_sha256'].update(pins)
    installed['commands'] = commands + installed['commands']
    report = dict(passed=True, original_xbe_sha256=NEW_PIN, original_range=[START, RETURN],
                  original_bytes_sha256=sha(image.read(START, RETURN-START)), cases=len(cases),
                  instructions=sum(len(case['expected']['trace']) for case in cases),
                  stores=sum(len(case['expected']['stores']) for case in cases), provider_call_visits=call_visits,
                  exact_abi_and_memory=True, no_local_instruction_patches=True,
                  scope='Original unmodified local damage tail. The twelve separate callees use their authentic return epilogues; production invokes their original providers.',
                  scratch=str(scratch), retained_large_artifacts=[], **installed)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(f'{report["cases"]} cases, {report["instructions"]} instructions, {report["stores"]} ordered stores')


if __name__ == '__main__':
    main()
