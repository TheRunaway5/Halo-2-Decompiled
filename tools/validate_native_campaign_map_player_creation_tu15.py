#!/usr/bin/env python3
"""Compare native player datum creation at the unchanged active roster call."""

import argparse
import copy
import hashlib
import json
import os
import struct
from pathlib import Path

from capstone import CS_AC_READ, CS_AC_WRITE
from capstone.x86_const import X86_OP_MEM

import validate_native_campaign_map_participants_tu15 as participants
from validate_native_campaign_map_participants_tu15 import (
    CREATE, GAME, INPUTS, NEW_DEFAULT, NEW_PIN, OBSERVER, PLAYERS, POOL, ROOT, SP, Xbe,
    _Code, abi, complete_body, digest, physical, run, words,
)

CALL, RETURN, INITIALIZE = 0x13a975, 0x13a97a, 0x14ebe0
RECORDS, BITMAP, STRIDE = INPUTS + 0x8000, INPUTS + 0xb000, 0x21c
PINS = {
    CREATE: '9c584394dc24100a8859b2dbbee7a3714927e03dac08aa21bb143216d4eb7ba0',
    0x16e7f0: 'e78398fe6a118246a61234ce85770d8d2e68d312607e1ecec4f38e6a8c0fdd6e',
    0x16e860: '67c625588bdc31e94946ecdc4443926a6cfd31448ed55d595059f9a12dcf62ab',
}


def reference(image, scratch):
    participants.reference(image, scratch)
    code = _Code(image, '.text')
    metadata = scratch / 'metadata.json'
    layout = json.loads(metadata.read_text())
    registers = {name: index for index, name in enumerate(('eax', 'ecx', 'edx', 'ebx', 'esp', 'ebp', 'esi', 'edi'))}
    for owner, expected in PINS.items():
        sites = sorted(complete_body(code, owner).code)
        assert hashlib.sha256(b''.join(bytes(code.at(pc).bytes) for pc in sites)).hexdigest() == expected
        for pc in sites:
            ins = code.at(pc)
            operands = []
            for op in ins.operands:
                if op.type == X86_OP_MEM and ins.mnemonic != 'lea':
                    compare = ins.mnemonic in ('cmp', 'test')
                    operands.append(dict(base=registers.get(ins.reg_name(op.mem.base), -1),
                        index=registers.get(ins.reg_name(op.mem.index), -1), scale=op.mem.scale,
                        displacement=op.mem.disp & 0xffffffff, bytes=op.size,
                        read=bool(op.access & CS_AC_READ) or compare,
                        write=bool(op.access & CS_AC_WRITE) and not compare))
            if ins.mnemonic in ('push', 'call', 'pop', 'ret'):
                pushes = ins.mnemonic in ('push', 'call')
                operands.append(dict(base=4, index=-1, scale=1, displacement=0xfffffffc if pushes else 0,
                    bytes=4, read=not pushes, write=pushes))
            item = dict(instruction=pc, bytes=ins.bytes.hex(), operands=operands)
            if ins.mnemonic.startswith(('repe ', 'rep ')):
                item['repeat_count_register'] = registers['ecx']
            layout['sites'].append(item)
    metadata.write_text(json.dumps(layout))
    linker, assembly = scratch / 'link.ld', scratch / 'original.s'
    link = linker.read_text().rstrip()[:-1]
    linker.write_text(link + f' .roster_storage 0x{RECORDS:x}:{{*(.roster_storage)}}' + '}\n')
    with assembly.open('a') as output:
        output.write('.section .roster_storage,"aw"\n.space 0x4000\n')
    run(['as', '--32', assembly, '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', linker, scratch / 'original.o', '-o', scratch / 'reference'])


def inputs(scratch):
    bases = [row for row in participants.cases() if row['return_pc'] == CREATE]
    callers = physical(scratch, [dict(row, return_pc=CALL) for row in bases], 'authored-active-slot-call')
    rows = []
    for seed in callers:
        slot = seed['slots'][0]
        assert seed['completed'] and seed['boundary_gp'][7] == slot and seed['boundary_gp'][3] == GAME + 0x2dc + slot * 0xe4
        assert participants.REMAP in seed['executed_sites'] and participants.SELECT in seed['executed_sites']
        for name, salt, occupied, capacity, previous in (
            ('cold_first_generation', 0x8000, False, 16, False),
            ('cold_last_generation_before_wrap', 0xfffe, False, 16, False),
            ('free_below_existing_extent', 0xa12e, False, 16, slot < 15),
            ('occupied', 0x93f1, True, 16, False),
            ('limited_capacity', 0x92ff, False, slot, False),
        ):
            row = copy.deepcopy(seed)
            banks = {bank['address']: bytearray.fromhex(bank['after']) for bank in seed['banks']}
            records = bytearray([(0x41 + slot * 3) & 0xff]) * (16 * STRIDE)
            for index in range(16):
                struct.pack_into('<H', records, index * STRIDE, 0)
            used = 1 << (slot if occupied else 15) if occupied or previous else 0
            if used:
                index = slot if occupied else 15
                struct.pack_into('<H', records, index * STRIDE, 0x9f16)
                struct.pack_into('<h', records, index * STRIDE + 0x1a, -1)
            pool = banks[POOL]
            struct.pack_into('<II', pool, 0x20, capacity, STRIDE)
            struct.pack_into('<IIH', pool, 0x38, used.bit_length(), int(bool(used)), salt)
            struct.pack_into('<II', pool, 0x44, RECORDS, BITMAP)
            struct.pack_into('<I', banks[PLAYERS], 0, int(bool(used)))
            banks.update({RECORDS: records, BITMAP: words(used)})
            success = not occupied and slot < capacity
            pos = seed['boundary_gp'][4]
            gp, fp = seed['boundary_gp'], seed['after_fp']
            # This starts at the exact CALL after the authentic 13A920 prefix.
            # Populated fixtures declare valid live rows, extent, and bitmap.
            rows.append(dict(id=len(rows), name=f'{name}_slot_{slot}', slot=slot, initial=used,
                salt=salt, entry=CALL, gameplay_entry=CREATE, return_pc=INITIALIZE if success else RETURN,
                gp=gp, eflags=seed['returned_eflags'], before_fp=fp, live_x87=[],
                banks=[dict(address=address, before=data.hex()) for address, data in sorted(banks.items())]))
            assert pos == SP - 12
    return rows


def comparison_rows(scratch):
    fixtures = inputs(scratch)
    starts = {row['id']: row for row in physical(scratch, [dict(row, return_pc=CREATE)
        for row in copy.deepcopy(fixtures)], 'source-creation-entry')}
    results = []
    for row in physical(scratch, fixtures, 'stock-creation-and-claim'):
        initial = starts[row['id']]
        assert initial['completed'] and row['completed'] and CREATE in row['executed_sites'] and 0x16e7f0 in row['executed_sites']
        slot, salt, bitmap = row['slot'], row['salt'], row['initial']
        banks = {bank['address']: bytes.fromhex(bank['after']) for bank in row['banks']}
        if row['return_pc'] == INITIALIZE:
            assert 0x16e860 in row['executed_sites']
            assert row['boundary_gp'][6] == (salt << 16) | slot
            assert banks[BITMAP] == words(bitmap | (1 << slot))
            assert struct.unpack_from('<IIH', banks[POOL], 0x38) == (
                max(bitmap.bit_length(), slot + 1), int(bool(bitmap)) + 1, 0x8000 if salt == 0xfffe else salt + 1)
            assert banks[RECORDS][slot * STRIDE:(slot + 1) * STRIDE] == struct.pack('<H', salt) + bytes(STRIDE - 2)
            stack = banks[SP - 0x420]
            at = row['boundary_gp'][4] - (SP - 0x420)
            assert struct.unpack_from('<IIII', stack, at) == (0x14e74c, (salt << 16) | slot, 1, GAME + 0x2dc + slot * 0xe4)
        else:
            assert row['boundary_gp'][0] == 0xffffffff and 0x16e860 not in row['executed_sites']
            assert banks[BITMAP] == words(bitmap)
        starts_by_address = {bank['address']: bank['after'] for bank in initial['banks']}
        results.append(dict(name=row['name'], start=abi(initial), end=abi(row),
            boundary=0 if row['return_pc'] == RETURN else row['return_pc'],
            stores=row['writes'][len(initial['writes']):],
            banks=[dict(bank, before=starts_by_address[bank['address']]) for bank in row['banks']]))
    return results


DRIVER = participants.DRIVER.replace(
    'campaign/native_campaign_map_participants_tu15.hpp',
    'campaign/native_campaign_map_player_creation_tu15.hpp',
).replace(
    'native_campaign_map_participants_tu15::run',
    'native_campaign_map_player_creation_tu15::run',
).replace(
    'const std::map<std::uint32_t,std::uint32_t> sites{{0x14f180u,0x13a945u},{0x14e730u,0x13a975u},\n'
    '            {0x87140u,0x13a99fu},{0x1ef660u,0x13a9a5u}};',
    'const std::map<std::uint32_t,std::uint32_t> sites{{0x14ebe0u,0x14e747u}};',
).replace(
    'SourcePhysicsWorldRuntimeServices services;',
    '''SourcePhysicsWorldRuntimeServices services;
        std::uint32_t cursor{};
        const bool trace = false;
        const std::array<std::uint32_t,3> service_sites{0x38846eu,0x21f590u,0x33b595u};
        const auto instruction = [&](auto pc) { cursor = pc; };
        services.instruction = instruction;
        services.instruction_cursor = {&cursor, &trace, &trace, service_sites,
            std::this_thread::get_id(), &typeid(instruction), true, true};''',
).replace(
    '"participant boundary"',
    '"player creation boundary " + std::to_string(boundary) + " expected " + row.at("boundary").dump() + '
    '" GP " + Json(state.gp).dump() + " stores " + std::to_string(stores.size())',
).replace('participant startup comparisons', 'player creation comparisons')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    proof = (Path(__file__).resolve(), OBSERVER, Path(participants.__file__).resolve(), *(
        ROOT / path for path in (
            'src/campaign/native_campaign_map_player_creation_tu15.hpp',
            'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
            'src/gameplay/native_tu15_datum_claim.hpp', 'src/gameplay/native_tu15_datum_claim_systems.hpp',
            'src/physics/runtime/native_tu15_object_tick.hpp', 'src/physics/runtime/native_tu15_datum_specific.hpp',
            'include/halo2/native_tu15_datum_initialize_kernel.hpp',
            'tools/validate_native_campaign_ai_save_timer_tu15.py',
            'tools/validate_native_campaign_save_pending_tu15.py')))
    pins = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    assert digest(NEW_DEFAULT) == NEW_PIN
    reference(Xbe(NEW_DEFAULT), scratch)
    rows = comparison_rows(scratch)
    data, driver = scratch / 'player-creation.json', scratch / 'player-creation.cpp'
    data.write_text(json.dumps(rows))
    driver.write_text(DRIVER)
    results = {}
    for label, compiler, options in (('gcc', 'g++', ['-O2']), ('clang', 'clang++', ['-O2']),
            ('sanitizers', 'g++', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie'])):
        executable = scratch / f'player-creation-{label}'
        run([compiler, '-std=c++20', *options, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, '-o', executable])
        results[label] = run([executable, data])
        print(results[label], flush=True)
    assert pins == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN,
        original_owners={hex(k): v for k, v in PINS.items()}, original_caller=hex(CALL),
        complete_refusals=[row['name'] for row in rows if not row['boundary']],
        real_player_initialization_calls=[row['name'] for row in rows if row['boundary'] == INITIALIZE],
        ordered_stores=sum(len(row['stores']) for row in rows), source_hashes=pins, native_results=results,
        owned_scratch=str(scratch), retained_large_artifacts=[], production_binding=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
