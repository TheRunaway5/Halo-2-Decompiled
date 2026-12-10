#!/usr/bin/env python3
"""Compare native checkpoint copying and scope completion on physical TU1.5."""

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
    CLOCK_BINDING, INPUTS, NEW_DEFAULT, NEW_PIN, OBSERVER, ROOT, SP, Xbe, _Code,
    build_reference, digest, metadata, physical, run,
)
from validate_native_campaign_save_pending_tu15 import CPP, abi

BODY, ENTRY, RETURN = 0x126930, 0x126991, 0x12e64f
WRITER_CALLER, FILE_OWNER = 0x12e64a, 0x21bc00
RESTORE_CALLER, RESTORE_RETURN = 0x126c87, 0x126c8c
ACTIVITY, PREPARE_RETURN = 0x69480, 0x126944
OBJECT_BOUNDARY, ISLAND_BOUNDARY = 0x1496f0, 0x1cdc60
CLOCK, POOL, HEADERS, OBJECT, ISLANDS, ACTIVITY_DATA = (INPUTS + n * 0x100 for n in range(6))
ARENA, SLOTS, SLOT_BYTES, TABLE = 0x80061000, 0x4f0438, 0x1288, 0x47a8e0
CALLBACKS = (0x1cc0e0, ACTIVITY, 0x171e50, 0x1eeda0, 0x1cc130)
OWNER_PINS = {
    BODY: 'd7ca8c90e6990515047ebe6c1003456134ad277a3030ceee696f2884724cc69a',
    ACTIVITY: '3da79b16c1a49763686507c2c93d21267c8862d6450b3d984440478e1c0ba077',
    0x1cc130: 'baa348c15c00f62a252c715ad98c562e70d1cf1f906f53852f702b34aaf0e8ee',
    0x1cb5b0: 'a7d4ae7b51b31438038f29fa82fe06dd9e030ce0fbc31a9ff98acec373aa3d41',
    ISLAND_BOUNDARY: 'f998bac0e0231a7054af21af17ae50e49b251a70126d9d4741b73c5561d869e1',
    0x1cc0e0: '5ea4eef041335c5b070d281e9317a10c6b4c32ce16d2256cbf7e11c2763119a8',
    0x171e50: 'bae63a3aaf0e8371bb4daaab5c6acdf2a1714c8b68faa63dcff646f7ea7e8ff6',
    0x1eeda0: '619050fd055dc93418348e48e633ff91470f4a05cbe5cf6cffe3e1251ee2db3e',
    0x21bc00: '48701251a8c6eb7efa2933aa48ba462a0f58b7314d34b6ce4204e807be9df6a7',
}


def words(*values):
    return struct.pack('<' + 'I' * len(values), *values)


def reference(image, scratch):
    assert image.read(TABLE, 20) == words(*CALLBACKS)
    layout = metadata(image)
    layout['required_owners'] = {str(OBJECT_BOUNDARY): 'actual physics object rebuild'}
    code = _Code(image, '.text')
    registers = {name: index for index, name in enumerate(('eax', 'ecx', 'edx', 'ebx', 'esp', 'ebp', 'esi', 'edi'))}
    entries = sorted(OWNER_PINS.keys() | {0xbcee0})
    pins = {}
    for entry in entries:
        sites = sorted(complete_body(code, entry).code)
        pins[entry] = hashlib.sha256(b''.join(bytes(code.at(pc).bytes) for pc in sites)).hexdigest()
        assert entry not in OWNER_PINS or pins[entry] == OWNER_PINS[entry]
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
            layout['sites'].append(dict(instruction=pc, bytes=ins.bytes.hex(), operands=operands))
    for site, continuation in ((WRITER_CALLER, RETURN), (RESTORE_CALLER, RESTORE_RETURN)):
        caller = code.at(site)
        assert caller.mnemonic == 'call' and caller.operands[0].imm == BODY
        assert site + caller.size == continuation
        layout['sites'].append(dict(instruction=site, bytes=caller.bytes.hex(), operands=[
            dict(base=4, index=-1, scale=1, displacement=0xfffffffc, bytes=4, read=False, write=True)]))
    assert code.at(RESTORE_RETURN).bytes.hex() == 'c60568294f0001'
    build_reference(image, layout, scratch)
    linker, assembly = scratch / 'link.ld', scratch / 'original.s'
    for name, address, size in (('.slot', 0x4f0000, 0x3000), ('.policy', 0x48b000, 0x1000),
            ('.object_pool_link', 0x4ec000, 0x1000), ('.islands_link', 0x52b000, 0x1000),
            ('.source_arena', ARENA, 0x4000), ('.activity', 0x4dc000, 0x1000),
            ('.stamp_inputs', 0x492000, 0x1000)):
        source = linker.read_text()
        assert f'0x{address:x}:' not in source
        linker.write_text(source.rstrip()[:-1] + f' {name} 0x{address:x}:{{*({name})}} }}\n')
        with assembly.open('a') as output:
            output.write(f'.section {name},"aw"\n.space {size}\n')
    linker.write_text(linker.read_text().rstrip()[:-1] + f' .callback_table 0x{TABLE:x}:{{*(.callback_table)}} }}\n')
    with assembly.open('a') as output:
        output.write('.section .callback_table,"a"\n.long ' + ','.join(str(value) for value in CALLBACKS) + '\n')
    run(['as', '--32', assembly, '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', linker, scratch / 'original.o', '-o', scratch / 'reference'])
    return {hex(key): value for key, value in pins.items()}


def cases():
    rows = []
    for slot in (0, 1):
        for selected in ('empty', 'sparse_miss', 'objects', 'islands'):
            serial = len(rows)
            active = selected == 'objects'
            island = selected == 'islands'
            source = bytes((index * 79 + serial * 97) & 255 for index in range(SLOT_BYTES))
            pool = bytearray(0x4c)
            struct.pack_into('<I', pool, 0x38, 0 if selected == 'empty' else 1)
            struct.pack_into('<I', pool, 0x44, HEADERS)
            object_data = bytearray(0xc0)
            struct.pack_into('<I', object_data, 0xb4, 0x97541209)
            headers = struct.pack('<HBBII', 0xe81b if active else 0, 0, 1, 0, OBJECT)
            stack = bytes((index * 13 + serial * 7) & 255 for index in range(540))
            stack = stack[:512] + words(0x71525900 + serial, 0x183d7f00 + serial, RETURN) + stack[524:]
            banks = {ARENA: source, 0x4f0432: b'\x82\x39', 0x4f0434: struct.pack('<hH', slot, 0xa5c8),
                SLOTS: bytes([0x7a + serial]) * (2 * SLOT_BYTES), 0x4f2964: words(ARENA),
                0x4f2c68: words(0xaaaaee01, 0xdddd7802), 0x4922d0: words(0x81223621 + serial, 0x9110f100 + serial),
                0x48b864: words(serial, 0x24014326, 0x31928146), 0x48b870: b'\0',
                0x4ecbd0: words(POOL), POOL: pool, HEADERS: headers, OBJECT: object_data,
                0x52be48: words(ISLANDS), ISLANDS: words(0, 0, 0, int(island)),
                CLOCK_BINDING: words(CLOCK), CLOCK: words(0, 0x3d088889, 642 + serial), SP - 512: stack}
            boundary = OBJECT_BOUNDARY if active else ISLAND_BOUNDARY if island else None
            rows.append(make_row(serial, f'slot_{slot}_{selected}', ENTRY, ISLAND_BOUNDARY if island else RETURN, banks,
                slot=slot, boundary_target=boundary, prepare=False))
    for row in copy.deepcopy(rows):
        if row['boundary_target']:
            continue
        stack = next(bank for bank in row['banks'] if bank['address'] == SP - 512)
        raw = bytes.fromhex(stack['before'])
        stack['before'] = (raw[:520] + words(RESTORE_RETURN) + raw[524:]).hex()
        row.update(id=len(rows), name=f"restore_{row['name']}", return_pc=RESTORE_RETURN)
        rows.append(row)
    for activity, mode, active_value in ((0, 1, 4), (1, 3, 7), (0x80, 5, 0xf1), (1, 1, 0), (1, 2, 1), (1, 6, 8)):
        serial = len(rows)
        data = bytearray(0x40)
        struct.pack_into('<I', data, 8, mode)
        data[0x2e] = active_value
        banks = {0x4dc040: bytes([activity]), 0x4dc04c: words(ACTIVITY_DATA), ACTIVITY_DATA: data,
            SP - 512: bytes((index * 7 + serial * 13) & 255 for index in range(540))}
        rows.append(make_row(serial, f'prepare_{activity}_{mode}', 0x126940, PREPARE_RETURN, banks,
            prepare=True, active=activity != 0 and mode not in (3, 5), boundary_target=None))
    return rows


def make_row(serial, name, entry, join, banks, **state):
    return dict(id=serial, name=name, entry=entry, gameplay_entry=ACTIVITY if state['prepare'] else ENTRY,
        return_pc=join, gp=[0x9b514380, 0xb8843320, 0x53129033, 0x1d9b4774, SP, 0xfba081f0,
            TABLE + 4 if state['prepare'] else 0x52080961, 0x3b51913b],
        eflags=0x202, before_fp=[0x027f, 0, 0x1f80], live_x87=[],
        banks=[dict(address=address, before=bytes(data).hex()) for address, data in sorted(banks.items())], **state)


def observed_call_frames(scratch, seed):
    inputs = []
    for index, target in enumerate(CALLBACKS[:4]):
        row = copy.deepcopy(seed)
        row['entry'] = WRITER_CALLER if not index else PREPARE_RETURN
        row['gp'][6] = TABLE + (index - 1) * 4
        row['gp'][7] = 5 - index
        row.update(id=index, name=f'prepare_table_{index}', return_pc=target)
        inputs.append(row)
    for index, (start, target) in enumerate(((0x12694a, FILE_OWNER), (ENTRY, CALLBACKS[4])), 4):
        row = copy.deepcopy(seed)
        row.update(id=index, name=f'writer_call_{target:x}', entry=start, return_pc=target)
        inputs.append(row)
    row = copy.deepcopy(seed)
    row.update(id=len(inputs), name='restore_writer_caller', entry=RESTORE_CALLER, return_pc=BODY)
    inputs.append(row)
    frames = physical(scratch, inputs, 'actual-checkpoint-call-frames')
    results = []
    for index, row in enumerate(frames):
        assert row['completed']
        sp = row['boundary_gp'][4]
        stack = next((bank for bank in row['banks'] if bank['address'] == SP - 512))
        raw = bytes.fromhex(stack['after'])
        stack_at = sp - stack['address']
        continuation, argument = struct.unpack_from('<II', raw, stack_at)
        if index < 4:
            assert continuation == PREPARE_RETURN and argument == 0
            assert row['boundary_gp'][6:8] == [TABLE + index * 4, 4 - index]
            site = 0x126942
        elif index == 4:
            assert continuation == ENTRY and row['boundary_gp'][0] == 0xa5c80001
            argument = row['boundary_gp'][0]
            site = 0x12698c
        elif index == 5:
            assert continuation == 0x1269c0 and argument == 0
            site = 0x1269ba
        else:
            assert continuation == RESTORE_RETURN and sp == SP - 4
            site = RESTORE_CALLER
        assert site in row['executed_sites']
        results.append(dict(site=hex(site), target=hex(row['return_pc']), continuation=hex(continuation),
            operand=hex(argument)))
    return results


def comparison_rows(scratch, inputs):
    observed = physical(scratch, copy.deepcopy(inputs), 'original-checkpoint-copy-tail')
    prepare_entries = {row['id']: row for row in physical(scratch, [dict(row, return_pc=ACTIVITY)
        for row in copy.deepcopy(inputs) if row['prepare']], 'original-table-prepare-call')}
    parsed = []
    for row in observed:
        start = prepare_entries.get(row['id'])
        before = {bank['address']: bank['after'] for bank in start['banks']} if start else None
        writes = row['writes'][len(start['writes']):] if start else row['writes']
        banks = [dict(bank, before=before[bank['address']]) if before else bank for bank in row['banks']]
        table = words(*CALLBACKS).hex()
        banks.append(dict(address=TABLE, before=table, after=table))
        boundary = row['boundary_target']
        if row['prepare']:
            assert start['completed'] and row['completed']
            assert [store['instruction'] for store in writes] == ([0x694a6] if row['active'] else [])
        else:
            assert row['completed'] == (boundary != OBJECT_BOUNDARY)
            if boundary == OBJECT_BOUNDARY:
                assert row['boundary']['instruction'] == OBJECT_BOUNDARY
            elif boundary:
                assert ISLAND_BOUNDARY not in row['executed_sites']
            assert writes[0]['instruction'] == 0x1269a4
            copy_stores = [store for store in writes if store['instruction'] == 0x1269b8]
            assert len(copy_stores) == SLOT_BYTES // 4 and copy_stores[0]['address'] == SLOTS + row['slot'] * SLOT_BYTES
            expected = next(bank['before'] for bank in banks if bank['address'] == ARENA)
            assert ''.join(store['written'] for store in copy_stores) == expected
            end = next(bank['after'] for bank in banks if bank['address'] == SLOTS)
            begin = next(bank['before'] for bank in banks if bank['address'] == SLOTS)
            offset = 2 * SLOT_BYTES * row['slot']
            assert end == begin[:offset] + expected + begin[offset + 2 * SLOT_BYTES:]
            if not boundary:
                assert [store['instruction'] for store in writes[-3:]] == [0x1cb69d, 0x1269cd, 0x1269d3]
        initial = abi(start) if start else dict(gp=row['gp'], fp=row['before_fp'], eflags=row['eflags'],
            xmm=[[0x6b000000 + row['id'] * 37 + n * 4 + k for k in range(4)] for n in range(8)])
        parsed.append(dict(name=row['name'], prepare=row['prepare'], boundary=boundary, start=initial,
            end=abi(row), writes=writes, banks=banks))
    return parsed


DRIVER = CPP[:CPP.index('int main(')].replace(
    'native_campaign_save_pending_tu15.hpp', 'native_campaign_checkpoint_copy_tu15.hpp') + r'''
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
        bool boundary=false;
        struct Child {};
        SourcePhysicsWorldRuntimeServices services;
        services.required_owner=[&](auto &,auto call,auto &,const auto &){
            const auto target=row.at("boundary").get<std::uint32_t>();
            check(!call.tail && call.target==target && call.instruction==
                (target==0x1496f0u?0x1cb65fu:0x1cb68cu),"actual scope callback");
            throw Child{};
        };
        try {
            if (row.at("prepare").get<bool>())
                native_campaign_checkpoint_prepare_activity_tu15(memory,state,*state.floating_point,services,observe);
            else native_campaign_checkpoint_copy_tu15(memory,state,*state.floating_point,services,observe);
        } catch (const Child &) { boundary=true; }
        check(boundary==!row.at("boundary").is_null(),"scope continuation");
        compare(state,row.at("end"));
        const auto &written=row.at("writes");
        check(stores.size()==written.size(),"store count " + std::to_string(stores.size()) +
            " expected " + std::to_string(written.size()));
        for(std::size_t i=0;i<stores.size();++i) {
            const auto want=decode(written[i]);
            check(equal(stores[i],want),"ordered store " + std::to_string(i) + " wanted " +
                written[i].dump() + " got PC " + std::to_string(stores[i].instruction));
        }
        for(const auto &bank:row.at("banks"))
            check(memory.banks.at(bank.at("address"))==bytes(bank.at("after")),"retained bank");
    } catch(const std::exception &error) {
        throw std::runtime_error(row.at("name").get<std::string>()+": "+error.what());
    }
    std::cout << rows.size() << " native checkpoint copy and prepare cases matched.\n";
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
    source = ROOT / 'src/campaign/ai/native_campaign_checkpoint_copy_tu15.cpp'
    proof = (source, OBSERVER, Path(__file__).resolve(),
        ROOT / 'include/halo2/native_campaign_checkpoint_copy_tu15.hpp',
        ROOT / 'src/campaign/ai/native_campaign_checkpoint_slot_tu15.hpp',
        ROOT / 'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
        ROOT / 'src/physics/runtime/native_tu15_object_scan.hpp',
        ROOT / 'include/halo2/native_tu15_object_scan_kernel.hpp',
        ROOT / 'tools/validate_native_campaign_save_pending_tu15.py',
        ROOT / 'tools/validate_native_campaign_ai_save_timer_tu15.py')
    pins = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    assert digest(NEW_DEFAULT) == NEW_PIN
    owners = reference(Xbe(NEW_DEFAULT), scratch)
    inputs = cases()
    call_frames = observed_call_frames(scratch, inputs[0])
    rows = comparison_rows(scratch, inputs)
    fixture, driver = scratch / 'checkpoint-copy.json', scratch / 'checkpoint-copy.cpp'
    fixture.write_text(json.dumps(rows))
    driver.write_text(DRIVER)
    results = {}
    for label, compiler, options in (('gcc', 'g++', ['-O2']), ('clang', 'clang++', ['-O2']),
            ('sanitizers', 'g++', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie'])):
        executable = scratch / f'copy-{label}'
        run([compiler, '-std=c++20', *options, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, source, '-o', executable])
        results[label] = run([executable, fixture])
        print(results[label], flush=True)
    assert pins == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN, original_owners=owners, actual_call_frames=call_frames,
        prepare_callbacks=[hex(callback) for callback in CALLBACKS[:4]], final_callback=hex(CALLBACKS[4]),
        matched_prepare_returns=sum(row['prepare'] for row in rows),
        matched_copy_returns=sum(not row['prepare'] and not row['boundary'] for row in rows),
        matched_restore_writer_returns=sum(row['return_pc']==RESTORE_RETURN for row in inputs),
        matched_copy_handoffs=sum(bool(row['boundary']) for row in rows),
        ordered_stores=sum(len(row['writes']) for row in rows),
        native_results=results, source_hashes=pins, owned_scratch=str(scratch),
        full_writer=False, production_binding=False, retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
