#!/usr/bin/env python3
"""Compare actual checkpoint retirement of physically preallocated staging buffers."""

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
import validate_native_campaign_checkpoint_allocate_tu15 as allocation
from validate_native_campaign_checkpoint_allocate_tu15 import (
    ARENA, CACHE_STATE, MANAGER, NEW_DEFAULT, NEW_PIN, OBSERVER, PAGE_POOL, PAGE_ROWS,
    RECORD_POOL, RECORD_ROWS, ROOT, SP, Xbe, _Code, abi, digest, physical, run, words,
)
from validate_native_campaign_save_pending_tu15 import CPP

RELEASE, COMPLETE, SCAN = 0x21bb90, 0x21bb50, 0x12ef10
RELEASE_JOIN, COMPLETE_JOIN, WAIT = 0x21bc16, 0x12ef31, 0x2dbf74
FREE, PAGE, RESOURCE, DATUM = 0x130030, 0x140310, 0x12fd10, 0x16e8a0
HEADER, BUFFER = ARENA + 0x1000 - 36, ARENA + 0x1000
PINS = {FREE: '9b95187e64f7f486c641fb8120faceb2e6901de9288687f69bdf801d1d1cefc0',
    RESOURCE: 'f2cdbc06c25bffb2cc58c667ec6ada786449d4167cba7216e90ef67677ed1e62',
    PAGE: '0eb1dce8cccca3a9784e72d7ccaa2443cd0684d2f8a31fb30be844cb20e6eaf1',
    COMPLETE: '851a233c42cd3f50a6f25e5c30019c9e4a27ea5d35559626576477de514472f2'}


def original_allocations(scratch):
    cases = [case for case in allocation.cases() if case['use_host_protection']]
    for case in cases:
        bank = next(bank for bank in case['banks'] if bank['address'] == MANAGER)
        data = bytearray.fromhex(bank['before'])
        struct.pack_into('<I', data, 0x20, RESOURCE)
        bank['before'] = data.hex()
    result = {row['size']: row for row in physical(scratch, cases, 'actual-before-staging-release')}
    for row in result.values():
        assert row['completed'] and row['host_protections'] == 1 and row['boundary_gp'][0] == BUFFER
        assert all(pc in row['executed_sites'] for pc in (allocation.ENTRY, allocation.ALLOC, 0x12fec3, 0x12fef7))
        banks = {bank['address']: bytes.fromhex(bank['after']) for bank in row['banks']}
        datum, code, pointer, size, cookie, callback, canceller, next_, previous = struct.unpack_from(
            '<9I', banks[ARENA], HEADER - ARENA)
        assert code == BUFFER ^ 0x02281972 and pointer == BUFFER and size == row['size']
        assert (cookie, callback, canceller, next_, previous) == (0, COMPLETE, RELEASE, 0, 0)
        assert banks[0x4f2d2c][:4] == words(HEADER)
        assert not struct.unpack_from('<I', banks[RECORD_ROWS], (datum & 0xffff) * 40 + 0x10)[0]
    return result


def retirement_reference(image, scratch, pins):
    code = _Code(image, '.text')
    metadata = scratch / 'metadata.json'
    layout = json.loads(metadata.read_text())
    layout['required_owners'] = {}
    registers = {name: index for index, name in enumerate(('eax', 'ecx', 'edx', 'ebx', 'esp', 'ebp', 'esi', 'edi'))}
    for owner in (*PINS, RELEASE, SCAN, DATUM):
        sites = sorted(complete_body(code, owner).code)
        actual = hashlib.sha256(b''.join(bytes(code.at(site).bytes) for site in sites)).hexdigest()
        assert owner not in PINS or actual == PINS[owner]
        pins[hex(owner)] = actual
        for site in sites:
            instruction = code.at(site)
            operands = []
            for op in instruction.operands:
                if op.type != X86_OP_MEM or instruction.mnemonic == 'lea':
                    continue
                compare = instruction.mnemonic in ('cmp', 'test')
                operands.append(dict(base=registers.get(instruction.reg_name(op.mem.base), -1),
                    index=registers.get(instruction.reg_name(op.mem.index), -1), scale=op.mem.scale,
                    displacement=op.mem.disp & 0xffffffff, bytes=op.size,
                    read=bool(op.access & CS_AC_READ) or compare,
                    write=bool(op.access & CS_AC_WRITE) and not compare))
            if instruction.mnemonic in ('push', 'call', 'leave', 'pop', 'ret'):
                pushes = instruction.mnemonic in ('push', 'call')
                operands.append(dict(base=5 if instruction.mnemonic == 'leave' else 4, index=-1, scale=1,
                    displacement=0xfffffffc if pushes else 0, bytes=4, read=not pushes, write=pushes))
            item = dict(instruction=site, bytes=instruction.bytes.hex(), operands=operands)
            if instruction.mnemonic.startswith('rep '):
                item['repeat_count_register'] = registers['ecx']
            layout['sites'].append(item)
    assert code.at(0x12ef2f).op_str == 'eax' and code.at(0x21bc11).operands[0].imm == RELEASE
    metadata.write_text(json.dumps(layout))
    assembly = scratch / 'original.s'
    source = assembly.read_text()
    assert source.count('cmpl $4, 12(%esi)') == 1
    assembly.write_text(source.replace('cmpl $4, 12(%esi)', 'cmpl $0x404, 12(%esi)'))
    run(['as', '--32', assembly, '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', scratch / 'link.ld', scratch / 'original.o', '-o', scratch / 'reference'])
    observer = scratch / 'checkpoint-allocation-observer.cpp'
    source = observer.read_text()
    pattern = '0x12feceu,protected_at,c.at("size"),4u'
    assert source.count(pattern) == 1
    observer.write_text(source.replace(pattern, '0x13005bu,protected_at,c.at("size"),0x404u'))
    run(['c++', '-std=c++20', '-O2', observer, '-o', scratch / 'observer'])


def cases(allocations):
    rows = []
    for size, allocated in sorted(allocations.items()):
        profile = [
            ('release_exact', RELEASE, True, True, RELEASE_JOIN),
            ('release_short', RELEASE, True, False, RELEASE_JOIN),
            ('complete_exact', COMPLETE, True, True, COMPLETE_JOIN),
            ('complete_short', COMPLETE, True, False, COMPLETE_JOIN),
            ('complete_in_flight', COMPLETE, False, False, COMPLETE_JOIN),
            ('release_in_flight', RELEASE, False, False, WAIT),
            ('release_associated', RELEASE, True, True, RESOURCE),
        ]
        for index, (name, owner, ready, matched, target) in enumerate(profile):
            serial = len(rows)
            banks = {bank['address']: bytearray.fromhex(bank['after']) for bank in allocated['banks']}
            bank = banks[ARENA]
            datum = struct.unpack_from('<I', bank, HEADER - ARENA)[0]
            work_slot = index % 2
            if target == RESOURCE:
                struct.pack_into('<I', banks[RECORD_ROWS], (datum & 0xffff) * 40 + 0x10, PAGE_ROWS)
            banks[CACHE_STATE] = struct.pack('<5IhBB8x', 0, size, BUFFER, int(ready),
                size if matched else size - 1, work_slot, 0x91, 0xb8)
            stack = banks[SP - 0x3000]
            stack[:] = bytes((index * 77 + i * 19) & 0xff for i in range(len(stack)))
            rows.append(dict(id=serial, name=f'{name}_{size}', owner=owner,
                entry=allocation.CALLER if owner == RELEASE else SCAN, gameplay_entry=owner, return_pc=target,
                use_host_protection=ready, size=size, datum=datum, slot=work_slot, ready=ready, matched=matched,
                gp=[0xd8170000 | work_slot, 0x78cc8a8f, 0xd87a5b25, 0x897125ab, SP, 0x7bd7bdce, 0xf39e7251, 0xe17ed17e],
                eflags=0x202, before_fp=[0x027f | ((serial % 4) << 10), serial % 64, 0x1f80 | (serial % 64)], live_x87=[],
                banks=[dict(address=address, before=contents.hex()) for address, contents in sorted(banks.items())]))
    return rows


def comparison_rows(scratch, inputs):
    entries = {row['id']: row for row in physical(scratch, [dict(row, return_pc=row['owner'],
        use_host_protection=False) for row in copy.deepcopy(inputs)], 'genuine-staging-release-entries')}
    observed = physical(scratch, copy.deepcopy(inputs), 'genuine-staging-release-returns')
    rows = []
    for row in observed:
        entry = entries[row['id']]
        assert row['completed'] and entry['completed'] and row['host_protections'] == int(row['ready'])
        assert (0x21bc11 if row['owner'] == RELEASE else 0x12ef2f) in entry['executed_sites']
        banks = {bank['address']: bytes.fromhex(bank['after']) for bank in row['banks']}
        complete = row['ready'] and row['return_pc'] != RESOURCE
        if complete:
            assert all(pc in row['executed_sites'] for pc in (FREE, PAGE, RESOURCE, 0x12fde9, DATUM,
                0x12fdfb, 0x140387, 0x1300a0, 0x21bbe3 if row['owner'] == RELEASE else 0x21bb82))
            assert banks[CACHE_STATE][8:12] == bytes(4) and banks[0x4f2d2c][:4] == bytes(4)
            assert banks[CACHE_STATE][22 + row['slot']] == int(row['matched'])
            assert banks[RECORD_POOL][0x3c:0x40] == banks[PAGE_POOL][0x3c:0x40] == bytes(4)
            assert banks[RECORD_ROWS][(row['datum'] & 0xffff) * 40:(row['datum'] & 0xffff) * 40 + 2] == bytes(2)
            assert banks[PAGE_ROWS][(row['datum'] & 0xffff) * 24:(row['datum'] & 0xffff) * 24 + 2] == bytes(2)
        if row['return_pc'] == RESOURCE:
            assert banks[CACHE_STATE][8:12] == words(BUFFER) and banks[RECORD_POOL][0x3c:0x40] == words(1)
        starts = {bank['address']: bank['after'] for bank in entry['banks']}
        rows.append(dict(name=row['name'], before=abi(entry), after=abi(row), owner=row['owner'],
            complete=complete, expected_handoff=row['return_pc'] if row['return_pc'] in (RESOURCE, WAIT) else 0,
            size=row['size'], protection=row['ready'], stores=row['writes'][len(entry['writes']):],
            banks=[dict(bank, before=starts[bank['address']]) for bank in row['banks']]))
    return rows


DRIVER = CPP[:CPP.index('int main(')].replace('native_campaign_save_pending_tu15.hpp',
    'native_campaign_checkpoint_staging_release_tu15.hpp') + r'''
#include "halo2/source_runtime_host_physical_memory.hpp"
int main(int argc, char **argv) try {
    if (argc != 2) return 2;
    std::ifstream input(argv[1]);
    const auto rows = Json::parse(input);
    for (const auto &row : rows) try {
        SourceRuntimeMemory memory;
        SourceRuntimeHostPhysicalMemory physical(memory);
        constexpr std::uint32_t arena = 0x80061000u, buffer = arena + 4096u;
        constexpr std::uint32_t low = arena & 0x7fffffffu;
        check(physical.allocate({0x4000u,low,low+0x3fffu,4096u,4u}) == arena,"actual native page owner");
        for (const auto &bank : row.at("banks")) {
            const auto address = bank.at("address").get<std::uint32_t>();
            const auto initial = bytes(bank.at("before"));
            if (address == arena) memory.write(address,initial);
            else memory.mount(address,initial,SourceRuntimeMemory::Access::ReadWrite,"checkpoint retirement case");
        }
        const bool needs_protection = row.at("protection");
        if (needs_protection) {
            physical.protect(buffer,4096u,2u);
            bool initially_writable = true;
            try { memory.validate_mutable_view(buffer,1u); }
            catch (const std::runtime_error &) { initially_writable = false; }
            check(!initially_writable,"staging payload starts read-only");
        }
        SourcePhysicsWorldRuntimeAbi state{};
        load(state,row.at("before"));
        std::vector<SourcePhysicsContactRecordStore> stores;
        const SourcePhysicsContactRecordObserver observe = [&](const auto &store) { stores.push_back(store); };
        SourcePhysicsWorldRuntimeServices services;
        std::uint32_t current_site = 0;
        const auto instruction = [&](auto site) { current_site = site; };
        constexpr std::array<std::uint32_t,3> service_sites{0x38846eu,0x21f590u,0x33b595u};
        const bool tracing = false;
        services.instruction = instruction;
        services.instruction_cursor = {&current_site,&tracing,&tracing,std::span(service_sites),
            std::this_thread::get_id(),&typeid(instruction),true,true};
        bool applied_protection = false;
        struct Child { std::uint32_t target; };
        services.required_owner = [&](auto &called_memory, auto call, auto &at, const auto &) {
            check(&called_memory == &memory,"staging child memory identity");
            if (call.target == 0x800000b6u) {
                check(call.instruction == 0x2db4d1u && call.tail && needs_protection && !applied_protection,
                    "actual protection import");
                std::array<std::uint32_t,4> frame{};
                memory.read(at.gp[4],std::as_writable_bytes(std::span(frame)));
                check(frame == std::array<std::uint32_t,4>{0x13005bu,buffer,row.at("size"),0x404u},
                    "exact page release protection frame");
                physical.protect(frame[1],frame[2],frame[3]);
                memory.validate_mutable_view(buffer,1u);
                at.gp[4] += 16u;
                applied_protection = true;
                return;
            }
            check((call.target == 0x12fd10u && call.instruction == 0x14032cu && !call.tail) ||
                (call.target == 0x2dbf74u && call.instruction == 0x21bba9u && !call.tail),
                "unexpected native staging retirement child");
            throw Child{call.target};
        };
        std::uint32_t handoff = 0;
        try {
            if (row.at("owner") == 0x21bb90u)
                native_campaign_checkpoint_staging_release_tu15(memory,state,*state.floating_point,services,observe);
            else
                native_campaign_checkpoint_staging_complete_tu15(memory,state,*state.floating_point,services,observe);
        } catch (const Child &child) { handoff = child.target; }
        check(handoff == row.at("expected_handoff") && applied_protection == needs_protection,"staging free/residual ownership");
        compare(state,row.at("after"));
        const auto &written = row.at("stores");
        check(stores.size() == written.size(),"store count " + std::to_string(stores.size()) +
            " expected " + std::to_string(written.size()));
        for (std::size_t i = 0; i < stores.size(); ++i)
            check(equal(stores[i],decode(written[i])),"ordered store " + std::to_string(i) +
                " wanted " + written[i].dump() + " got PC " + std::to_string(stores[i].instruction));
        for (const auto &bank : row.at("banks")) {
            const auto expected = bytes(bank.at("after"));
            check(std::ranges::equal(memory.view(bank.at("address"),expected.size()),expected),"retained bank");
        }
    } catch (const std::exception &error) {
        throw std::runtime_error(row.at("name").get<std::string>() + ": " + error.what());
    }
    std::cout << rows.size() << " native checkpoint resource retirement comparisons passed\n";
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
    assert digest(NEW_DEFAULT) == NEW_PIN
    image = Xbe(NEW_DEFAULT)
    source = ROOT / 'src/campaign/ai/native_campaign_checkpoint_staging_release_tu15.cpp'
    host_sources = tuple(ROOT / name for name in ('src/runtime/source_runtime_memory.cpp',
        'src/runtime/source_runtime_host_physical_memory.cpp', 'src/runtime/source_runtime_snapshot_bytes.cpp',
        'src/assets/cache_file_snapshot.cpp'))
    proof = (source, OBSERVER, Path(__file__).resolve(), *host_sources,
        ROOT / 'include/halo2/native_campaign_checkpoint_staging_release_tu15.hpp',
        ROOT / 'src/campaign/ai/native_campaign_checkpoint_resource_retire_tu15.hpp',
        ROOT / 'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
        ROOT / 'src/platform/native_tu15_physical_protection_abi.hpp',
        ROOT / 'src/physics/runtime/native_tu15_page_retire_abi.hpp',
        ROOT / 'src/physics/runtime/native_tu15_datum_delete_abi.hpp',
        ROOT / 'include/halo2/native_tu15_page_retire_kernel.hpp',
        ROOT / 'include/halo2/native_tu15_datum_delete_kernel.hpp',
        ROOT / 'tools/validate_native_campaign_checkpoint_allocate_tu15.py',
        ROOT / 'tools/validate_native_campaign_save_pending_tu15.py',
        ROOT / 'tools/validate_native_campaign_checkpoint_copy_tu15.py',
        ROOT / 'tools/validate_native_campaign_ai_save_timer_tu15.py')
    hashes = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    pins = allocation.reference(image, scratch)
    preallocated = original_allocations(scratch)
    retirement_reference(image, scratch, pins)
    rows = comparison_rows(scratch, cases(preallocated))
    fixture, driver = scratch / 'checkpoint-retire.json', scratch / 'checkpoint-retire.cpp'
    fixture.write_text(json.dumps(rows))
    driver.write_text(DRIVER)
    results = {}
    for label, compiler, options in (('gcc', 'g++', ['-O2']), ('clang', 'clang++', ['-O2']),
            ('sanitizers', 'g++', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie'])):
        executable = scratch / f'retire-{label}'
        run([compiler, '-std=c++20', *options, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, source, *host_sources, '-o', executable])
        results[label] = run([executable, fixture])
        print(results[label], flush=True)
    assert hashes == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN, original_owners=pins,
        original_allocator_sizes=sorted(preallocated), genuine_callers=[hex(0x21bc11), hex(0x12ef2f)],
        complete_free_returns=[row['name'] for row in rows if row['complete']],
        residuals=[dict(case=row['name'], target=hex(row['expected_handoff'])) for row in rows if row['expected_handoff']],
        ready_publications=sum(row['protection'] for row in rows), ordered_stores=sum(len(row['stores']) for row in rows),
        real_platform_protection='Linux i386 mprotect via unchanged source 0x2DB4CA service frame, host policy 0x404',
        native_results=results, source_hashes=hashes, owned_scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
