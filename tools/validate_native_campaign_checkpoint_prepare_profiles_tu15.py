#!/usr/bin/env python3
"""Compare the fourth checkpoint prepare callback through controller refresh."""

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
from validate_native_campaign_checkpoint_copy_tu15 import (
    CALLBACKS, INPUTS, NEW_DEFAULT, NEW_PIN, OBSERVER, PREPARE_RETURN, ROOT, SP, TABLE,
    Xbe, _Code, abi, digest, physical, reference as checkpoint_reference, run, words,
)
from validate_native_campaign_save_pending_tu15 import CPP

ENTRY, PROFILE, REMAP, REFRESH = CALLBACKS[3], 0x1ef880, 0x193a4c, 0x193cd1
FILE_WRITE, MARK_MEMBER, MARK_CONFIGURATION, LOC_NAME, FORMAT_NAME = (
    0x21bded, 0x54b60, 0x55e30, 0x23cbf2, 0x142650)
NONE = 0xffffffff
USERS, POOL, ROWS, SETTINGS, GAME = (INPUTS + offset for offset in (0, 0x40, 0x200, 0x4000, 0x2000))
DEVICES, STRIDE = 0x55d770, 0xc74
MAPPINGS, MAPPING_SIZE = 0x52d4a8, 0x1c
DEFAULTS, SENSITIVITY = 0x455a90, 0x44ecd4
MEMBERS, MEMBER_SIZE = 0x4da128, 0xd0
MARKS_ENABLED, MARKS_READY, PRESENCE = 0x4d61d8, 0x48377c, 0x51d2c8
EXPECTED = {
    PROFILE: '4ed212d5003b8e4eaf74ecee50c6755e361239cc81f6a963a3ab12b3a8f4f218',
    0x192ac1: '4c72fece534af195ea7442c5c2370ba20fcb9ee1c798f4c2f381399b7d2881cd',
    0x192b1d: 'd9f181accd55520f3bdf4811471433d37265e1477248bc88d2c2458ccb860ec9',
    0x192931: '638d27722f6ecebb3109d01ff88504c014942956cf9823a17e44c10d41c43a64',
    0x13b2e0: '4165be501a8d05f1a80dfe54c6af8d62ae5a8c2293a87e826953bb2679431288',
    REMAP: '7c4281cec97fc1788e5df6bab54e7f74204cb81a65fec06b6c8c60e3dd9a0943',
    0x21ee30: '67a7ae608d3863f23534ee59b318fae2786387f9271e9d843d7f8f2fd0203aac',
    REFRESH: 'bb5efde26a2e281b97857ddf9bcbc268cc426c95c794f26eb784647e73ca5812',
    0x1425a0: 'c453e15e87d399adcf070627a4ab4812245b21ee3392708b9a018fb8efdd78ab',
    0x32a8ed: '35235fb5a6f350890633579106299eb2564e42c7f667b4a02839fbba3e31cb39',
    0x192cb7: '767edb459621e6eaa861bb5e18444406c366ce559ee76e70ecb9a560bc4fe133',
    0x192baa: '7174db7482af6b1fdfeeee764da8717039e78afdb42070e7697b3e85fc975d33',
    0x156320: '63e7cbc1aea6a227387aecaa57e395b73946185a729d34a9cad0e17c5a3fcb0b',
    0x65850: 'a5699c1304c97d96042f37d2f4a61370cf97956bc1449fe85514cd8cd0fae1cf',
    0x192b91: 'a8f375f481f3316b304e256040e61b38be10b161228e6ff5afae258ebd729a07',
    0x54f30: '199ba205dd7d4a55f51ca94ffd68898f0f2ffaa19562a6ab3763f06ac48f3c15',
    0x658c0: 'a2fb31ab57058253743d8b7b182661d8d38562f30a65fc901a1a2694f87a1030',
    0x53840: '1f59a6cc3a847709e71fc284ba530ca59aaa531666e54d10b1bb5b45d65e26cb',
    0x54fb0: '46a54b4b3112a3ad13715aa9f36ca913d0080667094b2a20c0a1d71b3c903f71',
    FILE_WRITE: 'd5b3ad94575f95a2f1665518f27159df6b7df90b996b7dc8a3c25fcc58be0f15',
    MARK_MEMBER: '20369db2844cf2ca5c615457805f39df1f1c0eb849f245df0c4fbdd5ffabba3e',
    MARK_CONFIGURATION: '91e21bcf4a1d7fd6a1756c33f8364af20cd9c1277d28cf2097378719a23ea1f1',
    LOC_NAME: 'd7f222a788c3f6f2ff4e18a24801f40ac3f083be27beea9091b668dbf3c280e5',
    FORMAT_NAME: '5a83294cc39da1c6cbe70b4d985f05058d9a59d91a8d7d6bb09310e0f0c2837b',
}


def reference(image, scratch):
    pins = checkpoint_reference(image, scratch)
    metadata = scratch / 'metadata.json'
    layout = json.loads(metadata.read_text())
    layout['required_owners'] = {}
    code = _Code(image, '.text')
    registers = {name: i for i, name in enumerate(('eax', 'ecx', 'edx', 'ebx', 'esp', 'ebp', 'esi', 'edi'))}
    for entry, pin in EXPECTED.items():
        sites = sorted(complete_body(code, entry).code)
        assert hashlib.sha256(b''.join(bytes(code.at(pc).bytes) for pc in sites)).hexdigest() == pin
        pins[hex(entry)] = pin
        for pc in sites:
            ins = code.at(pc)
            operands = []
            for op in ins.operands:
                if op.type != X86_OP_MEM or ins.mnemonic == 'lea':
                    continue
                comparison = ins.mnemonic in ('cmp', 'test') or ins.mnemonic.startswith('repe cmps')
                operands.append(dict(base=registers.get(ins.reg_name(op.mem.base), -1),
                    index=registers.get(ins.reg_name(op.mem.index), -1), scale=op.mem.scale,
                    displacement=op.mem.disp & 0xffffffff, bytes=op.size,
                    read=bool(op.access & CS_AC_READ) or comparison,
                    write=bool(op.access & CS_AC_WRITE) and not comparison))
            if ins.mnemonic in ('push', 'call', 'pop', 'ret', 'leave'):
                pushes = ins.mnemonic in ('push', 'call')
                operands.append(dict(base=5 if ins.mnemonic == 'leave' else 4, index=-1, scale=1,
                    displacement=0xfffffffc if pushes else 0, bytes=4, read=not pushes, write=pushes))
            site = dict(instruction=pc, bytes=ins.bytes.hex(), operands=operands)
            if ins.mnemonic.startswith(('rep ', 'repe ')):
                site['repeat_count_register'] = registers['ecx']
            layout['sites'].append(site)
    metadata.write_text(json.dumps(layout))
    linker, assembly = scratch / 'link.ld', scratch / 'original.s'
    for section, address, length in (('.local_users', 0x4f5000, 0x1000), ('.current_game', 0x4f3000, 0x1000),
            ('.controller_profiles', 0x55d000, 0x4000), ('.game_record', GAME, 0x2000),
            ('.view_settings', SETTINGS, 0x1000), ('.preset_rows', 0x52d000, 0x1000),
            ('.members', MEMBERS & ~0xfff, 0x1000), ('.online_marks', MARKS_ENABLED & ~0xfff, 0x1000),
            ('.marks_ready', MARKS_READY & ~0xfff, 0x1000)):
        if f'0x{address:x}:' in linker.read_text():
            continue
        linker.write_text(linker.read_text().rstrip()[:-1] + f' {section} 0x{address:x}:{{*({section})}} }}\n')
        with assembly.open('a') as output:
            output.write(f'.section {section},"aw"\n.space {length}\n')
    for section, address, length in (('.mapping_defaults', DEFAULTS, 8), ('.sensitivity', SENSITIVITY, 80)):
        linker.write_text(linker.read_text().rstrip()[:-1] + f' {section} 0x{address:x}:{{*({section})}} }}\n')
        with assembly.open('a') as output:
            output.write(f'.section {section},"a"\n.byte ' + ','.join(str(v) for v in image.read(address, length)) + '\n')
    run(['as', '--32', assembly, '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', linker, scratch / 'original.o', '-o', scratch / 'reference'])
    observer = OBSERVER.read_text()
    source = scratch / 'checkpoint-profile-observer.cpp'
    stop = 'if(pc==c.at("return_pc"))'
    assert observer.count(stop) == 1
    observer = observer.replace(stop, 'if(steps&&pc==c.at("return_pc"))')
    source.write_text(observer)
    run(['c++', '-std=c++20', '-O2', source, '-o', scratch / 'observer'])
    return pins


def cases():
    # Each seat independently controls controller residency and source/view
    # profile identity. The byte fixtures declare valid resident ownership.
    profiles = [
        ('empty', (), 1, True, False),
        ('no_controller', ((0, 'missing'),), 1, True, False),
        ('inactive', ((1, 'inactive'),), 1, True, False),
        ('no_profile_identity', ((2, 'anonymous'),), 1, True, False),
        ('view_identity_mismatch', ((3, 'mismatch'),), 1, True, False),
        ('matching_settings', ((0, 'equal'),), 1, True, False),
        ('three_sparse_seats', ((0, 'missing'), (2, 'equal'), (3, 'inactive')), 1, True, False),
        ('ordinary_active_changed', ((0, 'changed'),), 1, True, True),
        ('last_local_active_changed', ((3, 'changed'),), 1, True, True),
        ('unready_active_changed', ((2, 'changed'),), 1, False, True),
        ('kind_three_active_changed', ((1, 'changed'),), 3, True, True),
        ('unready_dirty_changed', ((0, 'dirty'),), 1, False, True),
        ('native_changed_unallocated', ((1, 'changed'),), 1, True, True),
        ('native_missing_member_slot', ((3, 'changed'),), 1, True, True),
        ('native_changed_mark_owner_unready', ((2, 'changed'),), 1, True, True),
        ('active_member_marks', ((0, 'changed'),), 1, True, True),
        ('active_optional_marks', ((3, 'changed'),), 1, True, True),
        ('formatted_online_profile', ((1, 'changed'),), 1, True, True),
        ('localized_online_profile', ((2, 'changed'),), 1, True, True),
    ]
    input_values = {}
    for ordinal, sensitivity in enumerate((*range(12), 255)):
        name = f'profile_mapping_sensitivity_{sensitivity}'
        seat = (ordinal + 1) % 4
        input_values[name] = sensitivity, ordinal % 6, (ordinal + 1) % 5, 0x8a | (ordinal & 5)
        profiles.append((name, ((seat, 'changed'),), 1, True, True))
    rows = []
    for serial, (name, seats, kind, ready, change) in enumerate(profiles):
        context = bytearray(0x1c)
        context[0xc:] = words(*([NONE] * 4))
        pool = bytearray(0x4c)
        struct.pack_into('<I', pool, 0x44, ROWS)
        user_rows = bytearray(4 * 0x21c)
        settings = bytearray(4 * 0x1b0)
        game = bytearray(0x1124)
        struct.pack_into('<I', game, 8, kind)
        game[0x1120] = ready
        member_records = bytearray((n * 7 + serial * 47) & 0xff for n in range(4 * MEMBER_SIZE))
        for row in range(4):
            member_records[row * MEMBER_SIZE] = 1
        marks_enabled = int(name in ('native_changed_mark_owner_unready', 'active_member_marks', 'active_optional_marks'))
        marks_ready = int(name in ('active_member_marks', 'active_optional_marks'))
        bank = {0x4f54f0: words(USERS, POOL), 0x52be64: words(SETTINGS), 0x4f3218: words(GAME),
            USERS: context, POOL: pool, ROWS: user_rows, SETTINGS: settings, GAME: game,
            MEMBERS: member_records, MARKS_ENABLED: bytes((marks_enabled,)), MARKS_READY: bytes((marks_ready,)),
            PRESENCE: bytes((serial % 2,)),
            MAPPINGS: bytes((n * 31 + serial) & 0xff for n in range(4 * MAPPING_SIZE)),
            SP - 0x800: bytearray((i * 13 + serial * 7) & 255 for i in range(0x830))}
        mapping = None
        refresh = None
        target = PREPARE_RETURN
        for seat, state in seats:
            struct.pack_into('<I', context, 0xc + seat * 4, 0xe0310000 | seat)
            device = (seat + serial) % 4
            struct.pack_into('<I', user_rows, seat * 0x21c + 0x24, NONE if state == 'missing' else device)
            controller = bytearray((n * 91 + serial * 17 + seat) & 255 for n in range(STRIDE))
            mode = 0 if state == 'inactive' else 0x50 if state == 'dirty' else 0x10
            struct.pack_into('<I', controller, 0, mode)
            identity = 0x812a0020 + seat
            struct.pack_into('<I', controller, 0x1f8, NONE if state == 'anonymous' else identity)
            slot = seat * 0x1b0
            settings[slot + 0x170:slot + 0x190] = controller[0x140:0x160]
            struct.pack_into('<I', settings, slot + 0x190, identity + (state == 'mismatch'))
            settings[slot + 0x19d] = 0
            if state in ('changed', 'dirty'):
                settings[slot + 0x170 + (serial % 32)] ^= 0x51
                sensitivity, sticks, buttons, flags = input_values.get(name,
                    (serial + 1, serial % 5, (serial + 2) % 5, 0x3c | (serial & 5)))
                controller[0x114] = flags
                controller[0x118:0x11b] = bytes((buttons, sticks, sensitivity))
                mapping = dict(device=device, sensitivity=sensitivity, sticks=sticks, buttons=buttons, flags=flags)
                local_name = ('', 'é', 'Controller', 'n' * 30, 'ê' * 31, 'a' * 32)[serial % 6]
                raw_name = (local_name.encode('utf-16le') + bytes(64))[:64]
                controller[0x20:0x60] = raw_name
                expected_name = raw_name[:62] + bytes(2)
                member = NONE if name in ('native_changed_unallocated', 'active_optional_marks') else (device + 1) % 4
                struct.pack_into('<I', controller, 4, member)
                if name == 'native_missing_member_slot':
                    member_records[member * MEMBER_SIZE] = 0
                team = (NONE, 0xfffffff0, 0, 1, 16, 17, 0x7fffffff)[serial % 7]
                struct.pack_into('<I', controller, 0x1fc, team)
                full_name = name not in ('formatted_online_profile', 'localized_online_profile')
                if not full_name:
                    struct.pack_into('<I', controller, 0, mode | 0x20)
                    controller[0x478] = 2 if name == 'localized_online_profile' else 0
                    target = LOC_NAME if controller[0x478] else FORMAT_NAME
                elif marks_enabled and marks_ready:
                    target = MARK_CONFIGURATION if member == NONE else MARK_MEMBER
                elif not ready or kind == 3:
                    target = FILE_WRITE
                if serial % 2 == 0:
                    controller[0x4e0:0x4e8] = bytes(8)
                refresh = dict(device=device, member=member, expected_name=expected_name.hex(), team=team,
                    full_name=full_name, publishes_member=full_name and member != NONE and target != MARK_MEMBER)
            bank[DEVICES + STRIDE * device] = controller
        rows.append(dict(id=serial, name=name, entry=PREPARE_RETURN, gameplay_entry=ENTRY,
            return_pc=target,
            gp=[0x32df911f, 0x51cf1602, 0x12453219, 0x56bcc433, SP + (serial % 2) * 4,
                0x8c943403, TABLE + 8, 2],
            eflags=0x202, before_fp=[0x027f, 0, 0x1f80], live_x87=[], change=change, ready=ready, kind=kind,
            mapping=mapping, refresh=refresh,
            banks=[dict(address=address, before=bytes(contents).hex()) for address, contents in sorted(bank.items())]))
    return rows


def expected_mapping(image, entry):
    index = min(max(entry['sensitivity'], 1), 10) - 1
    expected = bytearray(image.read(SENSITIVITY + 40 + index * 4, 4) + image.read(SENSITIVITY + index * 4, 4))
    expected.extend((0, 4, 2, 3, 1, 5, 6, 7, 12, 13, 14, 15, 10, 11, 0, 1))
    buttons = entry['buttons']
    if buttons == 1:
        expected[14:16] = b'\x07\x06'
    elif buttons == 2:
        expected[12], expected[14] = 6, 1
    elif buttons == 3:
        expected[12], expected[19] = 15, 1
    expected.extend(struct.pack('<HBB', min(entry['sticks'], 3), entry['flags'] & 1, (entry['flags'] >> 2) & 1))
    return expected.hex()


def comparison_rows(image, scratch, inputs):
    # The fourth call starts after the preceding callback's original RET.
    entries = {row['id']: row for row in physical(scratch,
        [dict(row, return_pc=ENTRY) for row in copy.deepcopy(inputs)], 'actual-fourth-prepare-frame')}
    # The observer ignores the initial caller PC, so its second arrival at
    # 126944 comes from the callback's original RET.
    observed = physical(scratch, copy.deepcopy(inputs), 'original-checkpoint-profile-returns')
    results = []
    for row in observed:
        entry = entries[row['id']]
        assert row['completed'] and entry['completed']
        assert entry['boundary_gp'][6:8] == [TABLE + 12, 1]
        writes = row['writes'][len(entry['writes']):]
        assert writes[0]['instruction'] == ENTRY and writes[0]['written'] == '00000000'
        initial = {bank['address']: bank['after'] for bank in entry['banks']}
        if row['change']:
            assert 0x192ac1 in row['executed_sites'] and 0x192931 in row['executed_sites']
            assert (0x192b1d in row['executed_sites']) == (not row['ready'] or row['kind'] == 3)
            assert len([store for store in writes if store['instruction'] == 0x1929a4]) == 120
            assert len([store for store in writes if store['instruction'] == 0x1ef99f]) == 1
            assert REMAP in row['executed_sites'] and 0x21ee30 in row['executed_sites']
            mapping = row['mapping']
            published = [store for store in writes if store['instruction'] == 0x193b1b]
            assert len(published) == 7 and published[0]['address'] == MAPPINGS + mapping['device'] * MAPPING_SIZE
            assert ''.join(store['written'] for store in published) == expected_mapping(image, mapping)
            refresh = row['refresh']
            if refresh['full_name']:
                device = DEVICES + STRIDE * refresh['device']
                controller = bytes.fromhex(next(bank['after'] for bank in row['banks'] if bank['address'] == device))
                assert controller[0xc1c:0xc5c].hex() == refresh['expected_name']
                assert 0x193db6 in row['executed_sites'] or row['return_pc'] == MARK_MEMBER
            if refresh['publishes_member']:
                base = refresh['member'] * MEMBER_SIZE
                members = bytes.fromhex(next(bank['after'] for bank in row['banks'] if bank['address'] == MEMBERS))
                assert members[base + 0x14:base + 0x54].hex() == refresh['expected_name']
                assert struct.unpack_from('<I', members, base + 0x10)[0] == refresh['device']
                team = int.from_bytes(struct.pack('<I', refresh['team']), 'little', signed=True)
                assert members[base + 0x90] == (255 if team == -1 else max(0, min(16, team)))
                assert len([store for store in writes if store['instruction'] == 0x658dd]) == 36
        if row['return_pc'] == PREPARE_RETURN:
            assert 0x1efa65 in row['executed_sites']
        banks = [dict(bank, before=initial[bank['address']]) for bank in row['banks']]
        for address, length in ((DEFAULTS, 8), (SENSITIVITY, 80)):
            value = image.read(address, length).hex()
            banks.append(dict(address=address, before=value, after=value))
        results.append(dict(name=row['name'], start=abi(entry), end=abi(row),
            boundary=None if row['return_pc'] == PREPARE_RETURN else row['return_pc'],
            mapping=row['change'], refresh=row['refresh'], writes=writes, banks=banks))
    return results


DRIVER = CPP[:CPP.index('int main(')].replace(
    'native_campaign_save_pending_tu15.hpp', 'native_campaign_checkpoint_prepare_profiles_tu15.hpp') + r'''
int main(int argc,char **argv) try {
    if (argc!=2) return 2;
    std::ifstream input(argv[1]);
    const auto rows=Json::parse(input);
    for (const auto &row:rows) try {
        Memory memory;
        for(const auto &bank:row.at("banks"))
            memory.banks.emplace(bank.at("address"),bytes(bank.at("before")));
        SourcePhysicsWorldRuntimeAbi state{};
        load(state,row.at("start"));
        std::vector<SourcePhysicsContactRecordStore> stores;
        const SourcePhysicsContactRecordObserver observe=[&](const auto &store){stores.push_back(store);};
        struct Child {};
        SourcePhysicsWorldRuntimeServices services;
        services.required_owner=[&](auto &,auto call,auto &,const auto &){
            const auto boundary=row.at("boundary").get<std::uint32_t>();
            const std::map<std::uint32_t,std::uint32_t> sites{{0x21bdedu,0x192b6cu},
                {0x54b60u,0x54f4bu},{0x55e30u,0x53868u},{0x23cbf2u,0x193d33u},{0x142650u,0x193d7fu}};
            check(!call.tail && call.target==boundary && call.instruction==sites.at(boundary),"actual controller refresh dependency");
            throw Child{};
        };
        bool stopped=false;
        try {
            native_campaign_checkpoint_prepare_profiles_tu15(memory,state,*state.floating_point,services,observe);
        } catch (const Child &) { stopped=true; }
        check(stopped==!row.at("boundary").is_null(),"authored profile boundary");
        compare(state,row.at("end"));
        const auto &written=row.at("writes");
        check(stores.size()==written.size(),"store count " + std::to_string(stores.size()) +
            " expected " + std::to_string(written.size()));
        for(std::size_t i=0;i<stores.size();++i)
            check(equal(stores[i],decode(written[i])),"ordered store " + std::to_string(i) + " wanted " +
                written[i].dump() + " got PC "+std::to_string(stores[i].instruction));
        for(const auto &bank:row.at("banks"))
            check(memory.banks.at(bank.at("address"))==bytes(bank.at("after")),"retained bank");
    } catch(const std::exception &error) {
        throw std::runtime_error(row.at("name").get<std::string>()+": "+error.what());
    }
    std::cout << rows.size() << " native checkpoint profile prepare routes matched.\n";
    return 0;
} catch(const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    source = ROOT / 'src/campaign/ai/native_campaign_checkpoint_prepare_profiles_tu15.cpp'
    proof = (source, OBSERVER, Path(__file__).resolve(),
        ROOT / 'include/halo2/native_campaign_checkpoint_prepare_profiles_tu15.hpp',
        ROOT / 'src/campaign/ai/native_campaign_checkpoint_controller_refresh_tu15.hpp',
        ROOT / 'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
        ROOT / 'tools/validate_native_campaign_checkpoint_copy_tu15.py',
        ROOT / 'tools/validate_native_campaign_save_pending_tu15.py',
        ROOT / 'tools/validate_native_campaign_ai_save_timer_tu15.py')
    pins = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    assert digest(NEW_DEFAULT) == NEW_PIN
    image = Xbe(NEW_DEFAULT)
    owners = reference(image, scratch)
    inputs = cases()
    rows = comparison_rows(image, scratch, inputs)
    fixture, driver = scratch / 'checkpoint-profile.json', scratch / 'checkpoint-profile.cpp'
    fixture.write_text(json.dumps(rows))
    driver.write_text(DRIVER)
    results = {}
    for label, compiler, options in (('gcc', 'g++', ['-O2']), ('clang', 'clang++', ['-O2']),
            ('sanitizers', 'g++', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie'])):
        executable = scratch / f'profile-{label}'
        run([compiler, '-std=c++20', *options, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, source, '-o', executable])
        results[label] = run([executable, fixture])
        print(results[label], flush=True)
    assert pins == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN, original_owners=owners,
        actual_caller=dict(table_slot=3, call_site='0x126942', owner='0x1eeda0', continuation='0x126944'),
        matched_full_returns=[row['name'] for row in rows if not row['boundary']],
        matched_settings_publication_handoffs=[dict(case=row['name'], target=hex(row['boundary'])) for row in rows if row['boundary']],
        matched_member_publications=sum(bool(row['refresh'] and row['refresh']['publishes_member']) for row in rows),
        matched_changed_returns=sum(row['mapping'] and row['boundary'] is None for row in rows),
        input_mapping_cases=[dict(case=row['name'], **row['mapping']) for row in inputs if row['mapping']],
        input_mapping_outputs=sum(row['mapping'] for row in rows),
        authored_operand_sha256={hex(at): hashlib.sha256(image.read(at, length)).hexdigest()
            for at, length in ((DEFAULTS, 8), (SENSITIVITY, 80))},
        ordered_stores=sum(len(row['writes']) for row in rows),
        native_results=results, source_hashes=pins, owned_scratch=str(scratch),
        full_changed_profile=False, production_binding=False, retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
