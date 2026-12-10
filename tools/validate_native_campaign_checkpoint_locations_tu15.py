#!/usr/bin/env python3
"""Compare the native checkpoint camera locations and real BSP-query handoffs."""

import argparse
import copy
import json
import os
import struct
from pathlib import Path

from capstone import CS_AC_READ, CS_AC_WRITE
from capstone.x86_const import X86_OP_MEM

from generate_physics_live_support_tu15 import complete_body
from validate_native_campaign_ai_save_timer_tu15 import INPUTS, NEW_DEFAULT, NEW_PIN, OBSERVER, ROOT, SP, STOP, Xbe, _Code, digest, physical, run
from validate_native_campaign_checkpoint_file_publish_tu15 import add_sites
from validate_native_campaign_save_biped_motion_tu15 import reference as base_reference

ENTRY, CALLER, RETURN, POINT = 0x171E50, 0x126942, 0x126944, 0x11E600
TABLE, SELECTED, LOCAL_OWNER, OUTPUT = 0x47A8E8, 0x474C24, 0x4F54F0, 0x51DF70
LOCAL, LOCATIONS = INPUTS + 0x700, INPUTS + 0x800
COLLISION, STRUCTURE, CAMERA = 0x4ECC0C, 0x4ECC18, 0x4F655C
TREE, NODES, PLANES, BSP, LEAVES = (INPUTS + at for at in (0x900, 0x940, 0x980, 0xA00, 0xA60))


def reference(image, scratch, composed=False):
    base_reference(image, scratch)
    layout_path = scratch / 'metadata.json'
    layout = json.loads(layout_path.read_text())
    layout['required_owners'] = {str(POINT): 'original BSP point location'}
    code = _Code(image, '.text')
    registers = {name: index for index, name in enumerate(('eax', 'ecx', 'edx', 'ebx', 'esp', 'ebp', 'esi', 'edi'))}
    sites = sorted(complete_body(code, ENTRY).code)
    for pc in [CALLER, *sites]:
        ins = code.at(pc)
        operands = []
        for operand in ins.operands:
            if operand.type != X86_OP_MEM or ins.mnemonic == 'lea':
                continue
            operands.append(dict(base=registers.get(ins.reg_name(operand.mem.base), -1),
                index=registers.get(ins.reg_name(operand.mem.index), -1), scale=operand.mem.scale,
                displacement=operand.mem.disp & 0xffffffff, bytes=operand.size,
                read=bool(operand.access & CS_AC_READ) or ins.mnemonic in ('cmp', 'test'),
                write=bool(operand.access & CS_AC_WRITE) and ins.mnemonic not in ('cmp', 'test')))
        if ins.mnemonic in ('push', 'call', 'pop', 'ret'):
            pushes = ins.mnemonic in ('push', 'call')
            operands.append(dict(base=4, index=-1, scale=1, displacement=0xfffffffc if pushes else 0,
                bytes=4, read=not pushes, write=pushes))
        layout['sites'].append(dict(instruction=pc, bytes=ins.bytes.hex(), operands=operands))
    maps = [('.checkpoint_bsp', SELECTED & ~4095), ('.checkpoint_table', TABLE & ~4095)]
    if composed:
        layout['required_owners'] = {}
        add_sites(layout, code, complete_body(code, POINT).code.keys() | complete_body(code, 0x14CDB0).code.keys())
        maps.extend([('.checkpoint_camera', CAMERA & ~4095), ('.checkpoint_collision', COLLISION & ~4095)])
    layout_path.write_text(json.dumps(layout))

    linker, assembly = scratch / 'link.ld', scratch / 'original.s'
    for name, address in maps:
        text = linker.read_text()
        if f'0x{address:x}:' in text:
            assert composed
            continue
        linker.write_text(text.rstrip()[:-1] + f' {name} 0x{address:x}:{{*({name})}} }}\n')
        with assembly.open('a') as output:
            output.write(f'.section {name},"aw"\n.space 4096\n')
    run(['as', '--32', assembly, '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', linker, scratch / 'original.o', '-o', scratch / 'reference'])
    assert struct.unpack('<I', image.read(TABLE, 4))[0] == ENTRY
    return set(sites)


def inputs(composed=False):
    profiles = (
        (-1, 0, ()), (0, 0, ()), (4, 0, ()), (-32768, 2, ()),
        (-1, 0x10, (0, 1, 2, 3)), (7, 0x90, (0,)),
        (1, 0, (0,)), (2, 0, (1,)), (3, 0, (2,)), (4, 0, (3,)),
        (-1, 0, (1, 3)), (6, 0, (2, 3)),
    )
    rows = []
    for index, (bsp, flags, seats) in enumerate(profiles):
        stack = bytearray((n * 19 + index * 37) & 255 for n in range(144))
        struct.pack_into('<II', stack, 128, flags, STOP)
        handles = [0x8d420000 + i if i in seats else 0xffffffff for i in range(4)]
        banks = {SP - 128: stack, TABLE: struct.pack('<I', ENTRY), SELECTED: struct.pack('<h', bsp),
            LOCAL_OWNER: struct.pack('<I', LOCAL), LOCAL: struct.pack('<7I', 0, 0, 0, *handles),
            OUTPUT: struct.pack('<I', LOCATIONS), LOCATIONS: bytes([0x77] * 20)}
        if composed:
            def packed_node(plane, left, right):
                return struct.pack('<h', plane) + left.to_bytes(3, 'little') + right.to_bytes(3, 'little')

            banks.update({
                COLLISION: struct.pack('<I', TREE),
                STRUCTURE: struct.pack('<I', BSP),
                TREE: struct.pack('<4I', 2, NODES, 2, PLANES),
                NODES: packed_node(0, 1, 0x800000) + packed_node(1, 0xffffff, 0x800001),
                PLANES: struct.pack('<8f', 1., 0., 0., 0., 0., 1., 0., 0.),
                BSP: bytes(0x30) + struct.pack('<I', LEAVES),
                LEAVES: struct.pack('<h6xh6x', 41, -4),
            })
            for seat, (x, y) in enumerate(((2., 0.), (-1., 3.), (-2., -1.), (0., -1.))):
                banks[CAMERA + seat*0x358] = struct.pack('<3f', x, y, 0.5)
        rows.append(dict(id=index, name=f'bsp_{bsp}_flags_{flags}_seats_{seats}', entry=CALLER,
            gameplay_entry=ENTRY, return_pc=RETURN, lookup=bool(seats and not (flags & 0x10)),
            gp=[0x7714dc00 + index + 17 * i for i in range(4)] + [SP, 0x163d5c83, TABLE, 2], eflags=0x202,
            before_fp=[0x027f, 0, 0x1f80], live_x87=[],
            banks=[dict(address=address, before=raw.hex()) for address, raw in sorted(banks.items())]))
    return rows


def native_rows(complete, entry, composed):
    result = []
    for row, prefix in zip(complete, entry):
        assert prefix['completed'] and CALLER in prefix['executed_sites']
        assert row['completed'] == (composed or not row['lookup'])
        if row['lookup'] and not composed:
            assert row['boundary']['instruction'] == POINT
        first = {bank['address']: bank['after'] for bank in prefix['banks']}
        result.append(dict(name=row['name'], lookup=row['lookup'],
            before=dict(gp=prefix['boundary_gp'], eflags=prefix['returned_eflags'], fp=prefix['after_fp'],
                xmm=prefix['returned_xmm'], live_x87=row['live_x87']),
            expected_gp=row['boundary_gp'], expected_eflags=row['returned_eflags'], expected_fp=row['after_fp'],
            expected_xmm=row['returned_xmm'], stores=row['writes'][len(prefix['writes']):],
            banks=[dict(address=bank['address'], before=first[bank['address']], after=bank['after']) for bank in row['banks']]))
    return result


def comparator(checker, scratch, composed):
    code = checker.read_text().replace('native_campaign_save_projectile_tu15.hpp',
        'native_campaign_checkpoint_locations_tu15.hpp')
    start = code.index('        const bool direct =')
    end = code.index('        check(abi.gp', start)
    code = code[:start] + '''        struct ActualPoint {};
        SourcePhysicsWorldRuntimeServices services;
        bool lookup = false;
        services.required_owner = [&](auto &child, const auto &call, auto &state, const auto &observer) {
            check(call.instruction == 0x171eb2u && call.target == 0x11e600u && !call.tail,
                "actual BSP point owner reached");
            throw ActualPoint{};
        };
        try {
            native_campaign_checkpoint_locations_tu15(memory, abi, controls, services, observe);
        } catch (const ActualPoint &) {
            lookup = true;
        }
        check(lookup == row.at("lookup").get<bool>(), "point lookup reached");
''' + code[end:]
    if composed:
        code = code.replace('throw ActualPoint{};', '''lookup = true;
            native_campaign_checkpoint_point_location_tu15(child, state, controls, services, observer);''')
    else:
        code = code.replace('const auto flags = direct ? ~0u : ~0x10u;',
            'const auto flags = lookup ? ~0x10u : ~0u;')
    if composed:
        code = code.replace('const auto flags = direct ? ~0u : ~0x10u;', 'const auto flags = ~0u;')
    code = code.replace('projectile provider/parent comparisons', 'checkpoint camera location comparisons')
    driver = scratch / 'checkpoint-locations-comparator.cpp'
    driver.write_text(code)
    return driver


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--composed', action='store_true')
    args = parser.parse_args()
    assert digest(NEW_DEFAULT) == NEW_PIN
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    sites = reference(Xbe(NEW_DEFAULT), scratch, args.composed)
    cases = inputs(args.composed)
    enter = [dict(copy.deepcopy(row), return_pc=ENTRY) for row in cases]
    observed = physical(scratch, cases, 'original-checkpoint-location')
    prefixes = physical(scratch, enter, 'actual-location-prepare-entry')
    fixture = scratch / 'checkpoint-locations.json'
    compared = native_rows(observed, prefixes, args.composed)
    fixture.write_text(json.dumps(compared))
    checker = ROOT / 'tests/native_campaign_save_projectile_tu15_tests.cpp'
    source = ROOT / 'src/campaign/ai/native_campaign_checkpoint_locations_tu15.cpp'
    proof = (source, checker, OBSERVER, Path(__file__).resolve(),
        ROOT / 'include/halo2/native_campaign_checkpoint_locations_tu15.hpp',
        ROOT / 'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
        ROOT / 'src/physics/runtime/native_tu15_bsp_leaves.hpp',
        ROOT / 'src/physics/runtime/native_tu15_point_location.hpp',
        ROOT / 'src/physics/runtime/native_tu15_point_location_systems.hpp',
        ROOT / 'src/physics/runtime/native_tu15_matrix_leaves.hpp',
        ROOT / 'tools/validate_native_campaign_checkpoint_file_publish_tu15.py',
        ROOT / 'tools/validate_native_campaign_save_biped_motion_tu15.py')
    hashes = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    driver = comparator(checker, scratch, args.composed)
    results = {}
    for compiler in ('g++', 'clang++'):
        binary = scratch / compiler
        run([compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, source, '-o', binary])
        results[compiler] = run([binary, fixture])
        print(results[compiler], flush=True)
    assert hashes == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    reached = set().union(*(row['executed_sites'] for row in observed))
    report = dict(passed=True, original_image_sha256=NEW_PIN, comparisons=len(compared),
        original_returns=sum(row['completed'] for row in observed), point_handoffs=sum(row['lookup'] for row in observed),
        composed=args.composed, located=sum(0x11e643 in row['executed_sites'] for row in observed),
        outside=sum(0x11e650 in row['executed_sites'] for row in observed),
        empty=sum(0x11e616 in row['executed_sites'] for row in observed),
        location_sites=[len(reached & sites), len(sites)], ordered_stores=sum(len(row['stores']) for row in compared),
        native_results=results, source_hashes=hashes, owned_scratch=str(scratch), retained_large_artifacts=[],
        production_binding=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
