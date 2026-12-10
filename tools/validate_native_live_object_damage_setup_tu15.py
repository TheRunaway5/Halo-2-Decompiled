#!/usr/bin/env python3
"""Compare installed LiveSupport damage target setup with original Xbox TU1.5."""

import argparse
import json
import os
from pathlib import Path
import struct

from native_frame_misc_replacements import (
    OBJECT_DAMAGE_LANE_CALL, OBJECT_DAMAGE_LANE_END, OBJECT_DAMAGE_LANE_ENTRY, OBJECT_DAMAGE_LANE_SPAN,
    OBJECT_DAMAGE_LIVE_SETUP, OBJECT_DAMAGE_POST_LANE_PHASES, OBJECT_DAMAGE_SETUP_PHASES,
    object_damage_post_lane_span, object_damage_setup_span,
)
from validate_native_projectile_response_selector_tu15 import (
    HEADERS, HIT, INITIAL_GP, INITIAL_XMM, NEW_DEFAULT, NEW_PIN, POOL, ROW, SEED, STACK,
    Xbe, create_hardware_probe, original_case, sha, verify_prepared,
)


FRAME, BODY, TAGS = STACK + 0x800, STACK + 0x1000, SEED + 0x800
CANDIDATE = 'src/gameplay/units/native_tu15_damage_vitality_setup.hpp'
LANE = 'src/gameplay/units/native_tu15_damage_lane.hpp'
INSTALLER = 'tools/native_frame_misc_replacements.py'
LIVE_STATE = '#include "physics/runtime/physics_world_runtime_internal.hpp"'
COUNTER = 0x15f7d0
COUNTER_RETURN = 0x15f8ac
TEAM_POLICY, TEAM_RETURN = 0x1e7810, 0x1e787c
DIRECTION, DIRECTION_RETURN = 0xce4f0, 0xce599
PROVIDERS_ABI = r'''
template<class State>
void dispatch(State &s, std::uint32_t target, std::uint32_t site, bool tail) {
    const auto address = s.pop();
    const bool counter = target == 0x15f7d0u && site == 0xda2a4u && address == 0xda2a9u;
    const bool direction = target == 0xce4f0u && site == 0xda4d7u && address == 0xda4dcu;
    if (tail || (!counter && !direction)) throw std::runtime_error("Unexpected damage callback");
    s.gp[4] += 8u;
}

template<class State>
void run_1e7810(State &s) {
    const auto address = s.pop();
    if (address != 0xda499u && address != 0xda520u) throw std::runtime_error("Unexpected team callback");
}
'''


def word(value):
    return struct.pack('<I', value & 0xffffffff)


def controls(entry):
    if entry == 'da180':
        for flags, count, model in ((0, 0, False), (0, 1, False), (0, 0, True), (0x10, 1, True),
                                    (0x40, 4, True), (0x50, 12, True), (0x85000050, -1, True)):
            gp = list(INITIAL_GP)
            gp[0], gp[4], gp[7] = ROW if model else 0, FRAME, count & 0xffffffff
            yield f'model_{flags}_{count}_{model}', [(ROW, word(flags))], gp
    elif entry == 'da1b2':
        for amount in (0., -0., .45, float('nan')):
            gp = list(INITIAL_GP)
            gp[4] = FRAME
            yield f'amount_{amount}', [(FRAME + 0x68, struct.pack('<f', amount))], gp
    else:
        for response, target, index, model_rows in ((-1, -1, 0, 0), (-1, 0x22220001, 0, 0),
                                                     (2, 0x22220001, 0, 1), (2, 0x22220001, 1, -1),
                                                     (2, 0x22220001, 2, 0), (2, 0x22220001, 3, 23)):
            gp = list(INITIAL_GP)
            gp[4] = FRAME
            initial = [(POOL + 0x44, word(HEADERS)), (HEADERS + 12 + 8, word(BODY)), (BODY, word(0x23330001)),
                       (TAGS + 16 + 8, word(ROW)), (TAGS + 32 + 8, word(SEED)), (ROW + 0x38, word(response)),
                       (SEED + 0x60, word(model_rows)), (SEED + 0x64, word(0x2222000d)),
                       (FRAME + 0x1c, word(index)), (FRAME + 0x28, struct.pack('<f', -.625)),
                       (FRAME + 0x70 + index*4, word(target)), (FRAME + 0x64, word(0x84))]
            yield f'target_{response}_{target}_{index}_{model_rows}', initial, gp


def lane_controls():
    model, response, parts, material, section = SEED, ROW, SEED + 0x300, SEED + 0x480, SEED + 0x600
    for index, (event, owner, target_type, instigator) in enumerate((
        (-1, 0x22220001, 0, 0x33330002), (7, -1, 0, 0x33330002),
        (7, 0x22220001, 11, 0x33330002), (7, 0x22220001, 1, -1),
        (7, 0x22220001, 0, 0x33330002), (7, 0x22220001, 1, 0x33330002),
    )):
        gp = list(INITIAL_GP)
        gp[2], gp[4], gp[6] = BODY, FRAME, TAGS
        initial = [(HIT + 0x7e, word(event)), (HIT + 8, word(owner)),
                   (BODY + 0xaa, bytes((target_type,))), (BODY + 0x13c, word(instigator))]
        yield f'player_counter_{index}', initial, gp

    # Combined controls distinguish the selected part, hit material, shield
    # material, and the three original vitality-admission criteria.
    for index, (record_index, raw_model, part, hit_mat, matching, section_flags, shield, amount, force, impulse) in enumerate((
        (0, 1, -1, 0, True, 0, 0., 0., 0, 0.),
        (0, -1, 1, 0, True, 0, 0., .5, 0, 0.),
        (0, 1, 1, 1, True, 0, 1., .5, 0, 0.),
        (0, 1, 1, -1, True, 0x100, 1., .5, 0, 0.),
        (0, 1, 1, 1, True, 0x100, 1., -.5, 0, .2),
        (1, 1, 1, 1, False, 0, 1., .5, 0, 0.),
        (1, 1, 9, 1, False, 0, 1., 0., 1, 0.),
        (1, 1, 9, 1, False, 0, 1., -0., 0, 0.),
        (0, 1, -1, 1, False, 0, 0., float('nan'), 0, .8),
        (0, 1, -1, 1, False, 0, 0., -.5, 0, float('nan')),
    )):
        gp = list(INITIAL_GP)
        gp[2], gp[4], gp[6] = BODY, FRAME, TAGS
        initial = [(HIT + 0x7e, word(-1)), (FRAME + 0x24, word(response)), (FRAME + 0x6c, word(ROW + 0x200)),
                   (ROW + 0x238, word(raw_model)), (TAGS + 16 + 8, word(model)), (model + 0x5c, word(material)),
                   (response + 8, word(0)), (response + 0xbc, word(2)), (response + 0xc0, word(section)),
                   (response + 0xc4, word(2)), (response + 0xc8, word(parts)),
                   (response + 0xcc, struct.pack('<HH', 105, 152)), (parts + 16, word(7)),
                   (material + 0x10, word(89)), (material + 20 + 0x10, word(109)),
                   (section + 4, word(section_flags)), (HIT + 4, word(index % 2)),
                   (FRAME + 0x1c, word(record_index)), (FRAME + 0x70 + record_index * 4, word(0x22220001)),
                   (FRAME + 0x10c, word(0x22220001 if matching else 0x12340001)),
                   (FRAME + 0x110, word(part)), (FRAME + 0x114, word(-3)), (FRAME + 0x118, word(hit_mat)),
                   (FRAME + 0x11c, word(0xabcdef10)), (FRAME + 0x18, word(BODY)),
                   (BODY + 0xf0, struct.pack('<f', shield)), (FRAME + 0x28, struct.pack('<f', amount)),
                   (HIT + 0x68, bytes((force,))), (HIT + 0x58, struct.pack('<f', impulse))]
        yield f'material_vitality_{index}', initial, gp


def attribution_controls():
    for index, (team, subtype, body_low, amount_flag) in enumerate((
        (-1, 0, 0, 0), (-1, 1, 0, 1), (0, 5, 0, 0),
        (1, 0, 0, 0), (1, 0, 1, 1), (7, 1, 0, 1),
    )):
        gp = list(INITIAL_GP)
        gp[4] = FRAME
        body = BODY + body_low
        initial = [(POOL + 0x44, word(HEADERS)), (HEADERS + 20, word(body)), (FRAME + 0x30, word(12)),
                   (FRAME + 0x18, word(body)), (FRAME + 0x14, bytes((amount_flag,))),
                   (FRAME + 0x64, word(0x3200)), (HIT + 4, word(index * 4)),
                   (HIT + 8, word(0x12340012)), (HIT + 0xc, word(0x43110024)), (HIT + 0x10, word(team)),
                   (body + 0xaa, bytes((subtype,))), (body + 0x138, word(1))]
        yield f'publish_{index}', initial, gp


def expansion_controls():
    for index, (record, parent, flags, kind, accepted, body_flags, header_type, team_allows) in enumerate((
        (1, -1, 0, 2, True, 0, 0, True), (0, 0x11340001, 0, 2, True, 0, 0, True),
        (0, -1, 0x200, 2, True, 0, 0, True), (0, -1, 0, 1, True, 0, 0, True),
        (0, -1, 0, 2, False, 0, 0, True), (0, -1, 0, 2, True, 0x80, 0, True),
        (0, -1, 0, 2, True, 0, 5, True), (0, -1, 0, 2, True, 0, 0, False),
        (0, -1, 0, 2, True, 0, 1, True),
    )):
        gp = list(INITIAL_GP)
        gp[4] = FRAME
        body = BODY + int(team_allows)
        initial = [(POOL + 0x44, word(HEADERS)), (HEADERS + 15, bytes((header_type,))),
                   (HEADERS + 20, word(body)), (FRAME + 0x1c, word(record)), (FRAME + 0x30, word(12)),
                   (FRAME + 0x18, word(body)), (FRAME + 0x20, word(ROW)), (ROW, word(kind)),
                   (FRAME + 0x70, word(0x11340000 | int(accepted))), (body + 0x14, word(parent)),
                   (body + 0x10a, bytes((body_flags,))), (body + 0x138, word(1)), (HIT + 0x10, word(2)),
                   (HIT + 4, word(flags)), (HIT + 0x84, bytes((0x5a,)))]
        yield f'expand_{index}', initial, gp


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    image = Xbe(NEW_DEFAULT)
    assert sha(image.data) == NEW_PIN
    constants = ((0x4ecbd0, word(POOL)), (0x4f0414, word(TAGS)), (HEADERS + 0xffff*12 + 8, word(BODY)))
    results = {}
    setup_phases = [(entry, end_pc, CANDIDATE, object_damage_setup_span(entry, end_pc, name),
                     f'{OBJECT_DAMAGE_LIVE_SETUP}.{name}()', controls(entry), ())
                    for entry, (end_pc, name, _) in OBJECT_DAMAGE_SETUP_PHASES.items()]
    ret8 = image.read(COUNTER_RETURN, 3)
    assert ret8 == b'\xc2\x08\x00'
    team_return, direction_return = image.read(TEAM_RETURN, 1), image.read(DIRECTION_RETURN, 3)
    assert team_return == b'\xc3' and direction_return == ret8
    phases = [*setup_phases, (OBJECT_DAMAGE_LANE_ENTRY, OBJECT_DAMAGE_LANE_END, LANE, OBJECT_DAMAGE_LANE_SPAN,
                              OBJECT_DAMAGE_LANE_CALL, lane_controls(), ((COUNTER, ret8),))]
    for entry, (end, header, call, _) in OBJECT_DAMAGE_POST_LANE_PHASES.items():
        providers = ((TEAM_POLICY, team_return),)
        if entry == 'da427':
            entries = attribution_controls()
        else:
            providers += ((DIRECTION, direction_return),)
            entries = expansion_controls()
        phases.append((entry, end, f'src/gameplay/units/{header}.hpp', object_damage_post_lane_span(entry, end),
                       call.split('(', 1)[0] + '(s,', entries, providers))
    for entry, end_pc, header, span, call, entries, providers in phases:
        work = scratch / entry
        work.mkdir()
        start, end = int(entry, 16), int(end_pc, 16)
        exits = {'da180': (0xda1c0, 0xda81c), OBJECT_DAMAGE_LANE_ENTRY: (end, 0xda777)}.get(entry, (end,))
        commands = create_hardware_probe(image, work, start, end, exits, constants, providers=providers)
        cases = []
        for label, initial, gp in entries:
            expected = original_case(image, work, initial, label, start, end, exits, constants, gp, INITIAL_XMM,
                                     providers=providers)
            cases.append(dict(name=label, initial=[(addr, list(raw)) for addr, raw in initial], gp=gp,
                              xmm=INITIAL_XMM, expected=expected))
        preamble = LIVE_STATE + ('\n' + PROVIDERS_ABI if providers else '')
        prepared = verify_prepared(work, cases, constants, header, INSTALLER, entry, span, call,
                                   exits, prepared_dir=scratch, preamble=preamble)
        prepared['commands'] = commands + prepared['commands']
        results[entry] = dict(original_range=[start, end], original_bytes_sha256=sha(image.read(start, end-start)),
                              cases=len(cases), instructions=sum(len(case['expected']['trace']) for case in cases),
                              stores=sum(len(case['expected']['stores']) for case in cases),
                              counter_calls=sum(0xda2a4 in case['expected']['trace'] for case in cases),
                              team_calls=sum(sum(pc in (0xda494, 0xda51b) for pc in case['expected']['trace']) for case in cases),
                              direction_calls=sum(0xda4d7 in case['expected']['trace'] for case in cases),
                              exits=sorted({hex(case['expected']['route']) for case in cases}), **prepared)
    report = dict(passed=True, phases=results, original_xbe_sha256=NEW_PIN, exact_abi_and_memory=True,
                  scope=('Original instructions with controlled entry state. The isolated player counter, team, and expansion '
                         'direction callbacks use their authentic return epilogues; production invokes their original providers.'),
                  no_instruction_patches=True, scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()
