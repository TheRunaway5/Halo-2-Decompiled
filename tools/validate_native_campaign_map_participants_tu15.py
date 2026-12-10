#!/usr/bin/env python3
"""Compare original local roster startup and cold machine identity publication."""

import argparse
import copy
import hashlib
import json
import os
import struct
from pathlib import Path

from capstone import CS_AC_READ, CS_AC_WRITE
from capstone.x86_const import X86_OP_MEM

from generate_physics_live_support_tu15 import complete_body
from validate_native_campaign_ai_save_timer_tu15 import (
    INPUTS, NEW_DEFAULT, NEW_PIN, OBSERVER, ROOT, SP, STOP, Xbe, _Code,
    build_reference, digest, physical, run,
)
from validate_native_campaign_save_pending_tu15 import CPP, abi

CALLER, ENTRY, RETURN = 0x191e10, 0x13a920, 0x191e15
REMAP, SELECT, CREATE, SESSION, TAIL = 0x14f180, 0x14f3d0, 0x14e730, 0x87140, 0x1ef660
GAME, PLAYERS, POOL = INPUTS + 0x4000, INPUTS + 0x200, INPUTS + 0x400
PINS = {
    ENTRY: 'd9a7b9106abf57c31097153c88eed2e7fd6e7596c156190a89ef7a1ad7cadafc',
    REMAP: '495819212458828fd053695a7eaa67ac3fa360dc4fffd13d60f83674d20e8900',
    SELECT: 'b320b2deaceaad9fe558b3d8e9e5fcee104ce3edda0cd56b1469d31f65bb9a84',
}


def words(*values):
    return struct.pack('<' + 'I' * len(values), *values)


def reference(image, scratch):
    code = _Code(image, '.text')
    caller = code.at(CALLER)
    assert caller.mnemonic == 'call' and caller.operands[0].imm == ENTRY and caller.size == 5
    layout = dict(sites=[], stop=STOP, required_owners={})
    registers = {name: index for index, name in enumerate(('eax', 'ecx', 'edx', 'ebx', 'esp', 'ebp', 'esi', 'edi'))}
    for owner, expected in PINS.items():
        sites = sorted(complete_body(code, owner).code)
        assert hashlib.sha256(b''.join(bytes(code.at(pc).bytes) for pc in sites)).hexdigest() == expected
        for pc in sites:
            ins = code.at(pc)
            operands = []
            for op in ins.operands:
                if op.type != X86_OP_MEM or ins.mnemonic == 'lea':
                    continue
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
    layout['sites'].append(dict(instruction=CALLER, bytes=caller.bytes.hex(), operands=[dict(
        base=4, index=-1, scale=1, displacement=0xfffffffc, bytes=4, read=False, write=True)]))
    build_reference(image, layout, scratch)
    sections = {'.map_options': (GAME, 0x2000), '.game_cell': (0x4f3000, 0x1000),
        '.player_cells': (0x4f5000, 0x1000), '.session_cells': (0x4dc000, 0x1000),
        '.participant_gate': (0x4f9000, 0x1000)}
    linker, assembly = scratch / 'link.ld', scratch / 'original.s'
    link = linker.read_text().rstrip()[:-1]
    with assembly.open('a') as output:
        for section, (address, length) in sections.items():
            assert f'0x{address:x}:' not in link
            link += f' {section} 0x{address:x}:{{*({section})}}'
            output.write(f'.section {section},"aw"\n.space {length}\n')
    linker.write_text(link + '}\n')
    run(['as', '--32', assembly, '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', linker, scratch / 'original.o', '-o', scratch / 'reference'])


def cases():
    # Six-byte identities are declared source options. Matching keys share
    # all three words, and the deliberate near-match shares its first two.
    local = bytes.fromhex('50d160f1b829')
    other = bytes.fromhex('bcfa988fd560')
    near = bytes.fromhex('50d160f1b929')
    profiles = (
        dict(name='gated', gate=0x80, target=RETURN),
        dict(name='empty_machine_table', target=TAIL, local_slot=-1),
        dict(name='remembered_machine_moves', old={1: local, 3: other}, new={0: near, 8: local, 15: other},
            remember=local, old_slot=1, selected=local, target=TAIL, local_slot=8, rewrite_remembered=True),
        dict(name='remembered_missing_replaced', old={1: local}, new={3: other}, remember=local,
            old_slot=1, selected=other, target=TAIL, local_slot=3),
        dict(name='remembered_machine_found', old={0: near}, new={15: local}, remember=local, old_slot=-1,
            selected=local, target=TAIL, local_slot=15, nested_select=True),
        dict(name='null_local_key_clears', old={0: local}, new={3: local}, remember=local, old_slot=0,
            target=TAIL, local_slot=-1, rewrite_remembered=True),
        dict(name='present_local_key_unlisted', old={0: other}, new={3: near}, selected=local,
            target=TAIL, local_slot=-1),
        dict(name='duplicate_matches_last_selected', old={0: local}, new={2: local, 5: local},
            remember=local, old_slot=0, selected=local, target=TAIL, local_slot=5, rewrite_remembered=True),
        dict(name='active_local_zero', new={0: local}, selected=local, slots=(0, 3),
            target=CREATE, local_slot=0),
        dict(name='active_participant_after_empty_slots', new={0: local}, selected=local, slots=(9, 15),
            target=CREATE, local_slot=0),
        dict(name='last_participant_slot', new={15: local}, selected=local, slots=(15,),
            target=CREATE, local_slot=15),
        dict(name='session_local_owner', new={2: local}, selected=local, session=1, target=SESSION, local_slot=2),
        dict(name='session_remote_flag', session=1, remote=0x80, target=TAIL, local_slot=-1),
        dict(name='populated_existing_roster', upper=3, new={0: local}, selected=local, target=REMAP),
    )
    rows = []
    for serial, case in enumerate(profiles):
        settings = dict(old={}, new={}, gate=0, remember=None, old_slot=-1, selected=None,
            session=0, remote=0, upper=0, slots=(), rewrite_remembered=False, nested_select=False)
        settings.update(case)
        stack = bytes((n * 73 + serial * 29) & 255 for n in range(0x44c))
        banks = {0x4f9c6c: bytes([settings['gate']]), SP - 0x420: stack}
        def pack_keys(destination, start, keys):
            struct.pack_into('<I', destination, start, sum(1 << n for n in keys))
            for slot, identity in keys.items():
                destination[start + 4 + slot * 6:start + 10 + slot * 6] = identity

        if not settings['gate']:
            game = bytearray(0x1124)
            pack_keys(game, 0x270, settings['new'])
            selected = settings['selected']
            if selected:
                game[0x2d4] = 1
                game[0x2d5:0x2db] = selected
            for ordinal in settings['slots']:
                game[0x2dc + ordinal * 0xe4] = 0x81
            assert game[0x1120] == 0
            players = bytearray((index * 17 + serial * 7) & 255 for index in range(0xa0))
            pack_keys(players, 0x2c, settings['old'])
            players[0x90] = int(bool(settings['remember']))
            if settings['remember']:
                players[0x91:0x97] = settings['remember']
            struct.pack_into('<i', players, 0x98, settings['old_slot'])
            pool = bytearray(0x4c)
            struct.pack_into('<I', pool, 0x38, settings['upper'])
            banks.update({0x4f3218: words(GAME), 0x4f54f0: words(PLAYERS, POOL),
                0x4dc040: bytes([settings['session']]), 0x4dc04b: bytes([settings['remote']]),
                0x4dc050: words(INPUTS + 0x780), GAME: game, PLAYERS: players, POOL: pool})
        fields = {key: settings[key] for key in ('name', 'gate', 'target', 'local_slot', 'rewrite_remembered',
            'nested_select', 'slots') if key in settings}
        rows.append(dict(id=serial, entry=CALLER, gameplay_entry=ENTRY, return_pc=settings['target'], **fields,
            gp=[0x5100ca23 + serial * 0x100 + n * 0x10 for n in range(4)] + [SP, 0xaad85223, 0x885b0b24, 0xff15322f],
            eflags=0x202, before_fp=[0x027f | ((serial % 4) << 10), serial % 64, 0x1f80 | serial % 64], live_x87=[],
            banks=[dict(address=address, before=data.hex()) for address, data in sorted(banks.items())]))
    return rows


def comparison_rows(scratch, inputs):
    entries = {row['id']: row for row in physical(scratch, [dict(row, return_pc=ENTRY)
        for row in copy.deepcopy(inputs)], 'actual-participant-caller-frame')}
    observed = physical(scratch, copy.deepcopy(inputs), 'actual-participant-startup-dependencies')
    results = []
    for row in observed:
        initial = entries[row['id']]
        assert initial['completed'] and row['completed'] and CALLER in initial['executed_sites']
        banks = {bank['address']: bytes.fromhex(bank['after']) for bank in row['banks']}
        actions = row['return_pc'] not in (RETURN, REMAP)
        if actions:
            assert all(pc in row['executed_sites'] for pc in (REMAP, SELECT, 0x14f274, 0x14f27f))
            assert struct.unpack_from('<i', banks[PLAYERS], 0x98)[0] == row['local_slot']
            assert banks[GAME][0x1120] == 0
            assert (0x14f3bc in row['executed_sites']) == row['rewrite_remembered']
            assert (0x14f3aa in row['executed_sites']) == row['nested_select']
        if row['return_pc'] == CREATE:
            assert row['boundary_gp'][7] == row['slots'][0]
            assert row['boundary_gp'][3] == GAME + 0x2dc + row['slots'][0] * 0xe4
        if row['return_pc'] == TAIL:
            assert row['boundary_gp'][4] == initial['boundary_gp'][4] and 0x13a9a5 in row['executed_sites']
        if row['return_pc'] == RETURN:
            assert 0x13a9aa in row['executed_sites']
        starts = {bank['address']: bank['after'] for bank in initial['banks']}
        results.append(dict(name=row['name'], start=abi(initial), end=abi(row),
            boundary=0 if row['return_pc'] == RETURN else row['return_pc'],
            stores=row['writes'][len(initial['writes']):],
            banks=[dict(bank, before=starts[bank['address']]) for bank in row['banks']]))
    return results


DRIVER = CPP[:CPP.index('int main(')].replace('halo2/native_campaign_save_pending_tu15.hpp',
    'campaign/native_campaign_map_participants_tu15.hpp') + r'''
int main(int argc, char **argv) try {
    if (argc != 2) return 2;
    std::ifstream stream(argv[1]);
    const auto rows = Json::parse(stream);
    for (const auto &row : rows) try {
        Memory memory;
        for (const auto &bank : row.at("banks"))
            memory.banks.emplace(bank.at("address"), bytes(bank.at("before")));
        SourcePhysicsWorldRuntimeAbi state{};
        load(state, row.at("start"));
        std::vector<SourcePhysicsContactRecordStore> stores;
        const SourcePhysicsContactRecordObserver observe = [&](const auto &store) { stores.push_back(store); };
        const std::map<std::uint32_t,std::uint32_t> sites{{0x14f180u,0x13a945u},{0x14e730u,0x13a975u},
            {0x87140u,0x13a99fu},{0x1ef660u,0x13a9a5u}};
        struct Child { std::uint32_t target; };
        SourcePhysicsWorldRuntimeServices services;
        services.required_owner = [&](auto &owner, auto call, auto &, const auto &) {
            check(&owner == &memory && call.instruction == sites.at(call.target) &&
                call.tail == (call.target == 0x1ef660u), "original participant child call");
            throw Child{call.target};
        };
        std::uint32_t boundary = 0;
        try { native_campaign_map_participants_tu15::run(memory, state, *state.floating_point, services, observe); }
        catch (const Child &child) { boundary = child.target; }
        check(boundary == row.at("boundary"), "participant boundary");
        compare(state, row.at("end"));
        const auto &expected = row.at("stores");
        check(stores.size() == expected.size(), "store count " + std::to_string(stores.size()) +
            " expected " + std::to_string(expected.size()));
        for (std::size_t i = 0; i < stores.size(); ++i)
            check(equal(stores[i], decode(expected[i])), "ordered store " + std::to_string(i) +
                " wanted " + expected[i].dump() + " got PC " + std::to_string(stores[i].instruction));
        for (const auto &bank : row.at("banks"))
            check(memory.banks.at(bank.at("address")) == bytes(bank.at("after")), "retained bank");
    } catch (const std::exception &error) {
        throw std::runtime_error(row.at("name").get<std::string>() + ": " + error.what());
    }
    std::cout << rows.size() << " native participant startup comparisons passed\n";
    return 0;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    proof = (Path(__file__).resolve(), OBSERVER,
        ROOT / 'src/campaign/native_campaign_map_participants_tu15.hpp',
        ROOT / 'src/campaign/native_campaign_map_participant_identities_tu15.hpp',
        ROOT / 'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
        ROOT / 'tools/validate_native_campaign_ai_save_timer_tu15.py',
        ROOT / 'tools/validate_native_campaign_save_pending_tu15.py')
    pins = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    assert digest(NEW_DEFAULT) == NEW_PIN
    reference(Xbe(NEW_DEFAULT), scratch)
    rows = comparison_rows(scratch, cases())
    fixture, driver = scratch / 'participants.json', scratch / 'participants.cpp'
    fixture.write_text(json.dumps(rows))
    driver.write_text(DRIVER)
    results = {}
    for label, compiler, options in (('gcc', 'g++', ['-O2']), ('clang', 'clang++', ['-O2']),
            ('sanitizers', 'g++', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie'])):
        executable = scratch / f'participants-{label}'
        run([compiler, '-std=c++20', *options, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, '-o', executable])
        results[label] = run([executable, fixture])
        print(results[label], flush=True)
    assert pins == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN, original_owners={hex(k): v for k, v in PINS.items()},
        original_caller=hex(CALLER), matched_cold_identity_routes=sum(row['boundary'] not in (0, REMAP) for row in rows),
        full_returns=[row['name'] for row in rows if not row['boundary']],
        boundaries=[dict(case=row['name'], target=hex(row['boundary'])) for row in rows if row['boundary']],
        ordered_stores=sum(len(row['stores']) for row in rows), source_hashes=pins, native_results=results,
        owned_scratch=str(scratch), retained_large_artifacts=[], production_binding=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
