#!/usr/bin/env python3
"""Compare the checkpoint allocator with unchanged physical TU1.5 i386."""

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
    ARENA, INPUTS, NEW_DEFAULT, NEW_PIN, OBSERVER, ROOT, SP, Xbe, _Code,
    abi, digest, physical, reference as checkpoint_reference, run, words,
)
from validate_native_campaign_save_pending_tu15 import CPP

CALLER, ENTRY, RETURN, PROTECT = 0x21bc00, 0x12ff10, 0x21bc39, 0x2db4ca
PROTECTION_IMPORT, PROTECTION_SLOT = 0x800000b6, 0x41b648
CACHE_STATE = 0x50ebb4
ALLOC, PAGES, TICKS = 0x12fe00, 0x13fe50, 0x22a5c0
MANAGER, PAGE_POOL, RECORD_POOL, PAGE_ROWS, RECORD_ROWS, BITMAP = (
    INPUTS + offset for offset in (0x100, 0x200, 0x280, 0x300, 0x400, 0x500))
PINS = {
    ENTRY: '8dd2b8bcd8d8f655f7a9e6fa6924c14856c4c98e62a901b59e162e599a5f8bf6',
    ALLOC: '657e662d55f1075d718765e8734e70551c3be56663e3df50ab54dfc57676c8d2',
    TICKS: '32d5a2d8e508ef41dc6e366efaf26e8aab00aa9f10156a9c5f4aad550e5a9830',
}
OWNERS = (*PINS, PAGES, 0x32a660, 0x16e6a0, 0x16e770, 0x16e860, PROTECT, 0x32ae70, 0x32acd0)


def reference(image, scratch):
    pins = checkpoint_reference(image, scratch)
    metadata = scratch / 'metadata.json'
    layout = json.loads(metadata.read_text())
    layout['required_owners'] = {}
    code = _Code(image, '.text')
    registers = {name: index for index, name in enumerate(('eax', 'ecx', 'edx', 'ebx', 'esp', 'ebp', 'esi', 'edi'))}
    for owner in OWNERS:
        sites = sorted(complete_body(code, owner).code)
        value = hashlib.sha256(b''.join(bytes(code.at(site).bytes) for site in sites)).hexdigest()
        assert owner not in PINS or value == PINS[owner]
        pins[hex(owner)] = value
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
            if instruction.mnemonic in ('push', 'pop', 'ret', 'call', 'leave'):
                pushes = instruction.mnemonic in ('push', 'call')
                operands.append(dict(base=5 if instruction.mnemonic == 'leave' else 4,
                    index=-1, scale=1, displacement=0xfffffffc if pushes else 0, bytes=4, read=not pushes, write=pushes))
            item = dict(instruction=site, bytes=instruction.bytes.hex(), operands=operands)
            if instruction.mnemonic.startswith('rep '):
                item['repeat_count_register'] = registers['ecx']
            layout['sites'].append(item)
    metadata.write_text(json.dumps(layout))
    assert code.at(0x21bc32).bytes.hex() == '33c9' and code.at(0x21bc34).operands[0].imm == ENTRY
    linker, assembly = scratch / 'link.ld', scratch / 'original.s'
    assert image.read(PROTECTION_SLOT, 4) == words(PROTECTION_IMPORT)
    linker.write_text(linker.read_text().rstrip()[:-1] + f'''
 .checkpoint_file 0x50e000:{{*(.checkpoint_file)}}
 .physical_slot 0x{PROTECTION_SLOT:x}:{{*(.physical_slot)}}
 .protection_stack 0x70002000:{{*(.protection_stack)}}
 .linux_mm_protect 0x{PROTECTION_IMPORT:x}:{{*(.linux_mm_protect)}}
}}
''')
    startup = '_start:\nfninit\nint3\njmp _start\n'
    saved = assembly.read_text()
    assert saved.count(startup) == 1
    assembly.write_text(saved.replace(startup, f'''
_start:
fninit
int3
movl $125, %eax
movl $0x{ARENA + 0x1000:x}, %ebx
movl $4096, %ecx
movl $1, %edx
int $0x80
test %eax, %eax
jne protection_failed
int3
jmp _start
''') + f'''
.section .checkpoint_file,"aw"
.space 4096
.section .physical_slot,"aw"
.long 0x{PROTECTION_IMPORT:x}
.section .protection_stack,"aw"
.space 4096
protection_cursor:
.long protection_cursor
.section .linux_mm_protect,"ax"
xchgl %esp, protection_cursor
pushfl
pushal
movl protection_cursor, %esi
cmpl $4, 12(%esi)
jne protection_failed
movl 4(%esi), %ebx
movl 8(%esi), %ecx
movl $3, %edx
movl $125, %eax
int $0x80
test %eax, %eax
jne protection_failed
popal
popfl
xchgl %esp, protection_cursor
int3
ret $12
protection_failed:
ud2
''')
    run(['as', '--32', assembly, '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', linker, scratch / 'original.o', '-o', scratch / 'reference'])
    observer = OBSERVER.read_text()
    observations = 'J reads=J::array(),writes=J::array(),boundary=nullptr;'
    stepping = 'check(WSTOPSIG(status)==SIGTRAP,"Unexpected original AI awareness stop");'
    result = 'result.push_back(J{{"id",c.at("id")},'
    setup = 'const auto initial=c.at("gp").get<std::array<std::uint32_t,8>>();'
    route = 'const auto it=sites.find(pc);'
    assert all(observer.count(anchor) == 1 for anchor in (observations, stepping, result, setup, route))
    observer = observer.replace(setup, f'''
  const bool protect_range=c.value("use_host_protection",false);
  const auto protected_at=0x{ARENA + 0x1000:x}u;
  auto try_same_value_write=[&]{{
   auto current=memory(child.pid,protected_at,1u);
   iovec local{{current.data(),1}},remote{{reinterpret_cast<void*>(std::uintptr_t(protected_at)),1}};
   errno=0;
   return process_vm_writev(child.pid,&local,1,&remote,1,0);
  }};
  if(protect_range){{
   request(PTRACE_CONT,child.pid);wait();
   check(WIFSTOPPED(status)&&WSTOPSIG(status)==SIGTRAP,"Read-only physical setup failed");
   check(try_same_value_write()==-1&&errno==EFAULT,"Original protection input must start read-only");
  }}
  ''' + setup)
    observer = observer.replace(observations, observations + ' J timestamps=J::array(); unsigned host_protections=0;')
    observer = observer.replace(route, f'''
   if(pc==0x{PROTECTION_IMPORT:x}u){{
    check(protect_range&&!host_protections,"Unexpected native Linux protection request");
    const auto physical_frame=memory(child.pid,std::uint32_t(regs.rsp),16u);
    std::array<std::uint32_t,4> frame{{}};
    std::memcpy(frame.data(),physical_frame.data(),16u);
    check(frame==std::array<std::uint32_t,4>{{0x12feceu,protected_at,c.at("size"),4u}},
      "Original request differs from its authenticated SDK frame");
    request(PTRACE_CONT,child.pid);wait();
    check(WIFSTOPPED(status)&&WSTOPSIG(status)==SIGTRAP,"Linux physical page protection failed");
    check(try_same_value_write()==1,"Original physical protection must make the page writable");
    request(PTRACE_SINGLESTEP,child.pid);wait();
    check(WIFSTOPPED(status)&&WSTOPSIG(status)==SIGTRAP,"Linux protection bridge did not return");
    user_regs_struct returned{{}};request(PTRACE_GETREGS,child.pid,nullptr,&returned);
    check(returned.rip==frame[0]&&returned.rsp==regs.rsp+16u,"Linux protection bridge lost its SDK return frame");
    ++host_protections;
    --steps;
    continue;
   }}
   ''' + route)
    observer = observer.replace(stepping, stepping +
        'if(pc==0x12ff20u||pc==0x12ffceu){user_regs_struct time{};'
        'request(PTRACE_GETREGS,child.pid,nullptr,&time);'
        'timestamps.push_back((std::uint64_t(std::uint32_t(time.rdx))<<32)|std::uint32_t(time.rax));}')
    observer = observer.replace(result, result + '{"timestamps",timestamps},{"host_protections",host_protections},')
    scratch_source = scratch / 'checkpoint-allocation-observer.cpp'
    scratch_source.write_text(observer)
    run(['c++', '-std=c++20', '-O2', scratch_source, '-o', scratch / 'observer'])
    return pins


def pool(rows, stride, bitmap, maximum=4):
    raw = bytearray(0x4c)
    struct.pack_into('<II', raw, 0x20, maximum, stride)
    raw[0x29] = 1
    struct.pack_into('<III', raw, 0x40, 0xa431, rows, bitmap)
    return raw


def cases():
    profiles = (
        ('zero_length', 0, 16, 16, RETURN),
        ('negative_length', -1, 16, 16, RETURN),
        ('minimum_signed_length', -0x80000000, 16, 16, RETURN),
        ('no_pages', 4096, 0, 16, RETURN),
        ('negative_page_count', 4096, -3, 16, RETURN),
        ('refused_budget_larger_than_pool', 0x4000, 16, 2, RETURN),
        ('refused_budget_at_required_pages', 4096, 16, 4, RETURN),
        ('refused_complete_page_search', 0x4000, 3, 16, RETURN),
        ('allocated_short_to_protection', 32, 16, 16, PROTECTION_IMPORT),
        ('allocated_page_to_protection', 4096, 16, 16, PROTECTION_IMPORT),
        ('allocated_short_protected_return', 32, 16, 16, RETURN),
        ('allocated_page_protected_return', 4096, 16, 16, RETURN),
    )
    rows = []
    for serial, (name, size, total, budget, target) in enumerate(profiles):
        stack = bytearray((i * 19 + serial * 31) & 0xff for i in range(0x3050))
        struct.pack_into('<I', stack, 0x3000, 0x126991)
        manager = bytearray(0x68)
        struct.pack_into('<i4I', manager, 0x30, total, 12, 19 + serial, 0xffffffff, 0xffffffff)
        struct.pack_into('<I', manager, 0x48, budget)
        struct.pack_into('<I', manager, 0x64, PAGE_POOL)
        banks = {
            CACHE_STATE: words(0, size & 0xffffffff, 0, 0, 0, 0, 0, 0),
            PROTECTION_SLOT: words(PROTECTION_IMPORT),
            0x4f2d24: words(RECORD_POOL),
            0x4f2d2c: words(0, ARENA, MANAGER if size > 0 else 0),
            MANAGER: manager, PAGE_POOL: pool(PAGE_ROWS, 0x18, BITMAP),
            RECORD_POOL: pool(RECORD_ROWS, 0x28, BITMAP + 4),
            PAGE_ROWS: bytes(4 * 0x18), RECORD_ROWS: bytes(4 * 0x28), BITMAP: bytes(8),
            ARENA: bytes([0x60 + serial]) * 0x2020,
            SP - 0x3000: stack,
        }
        rows.append(dict(id=serial, name=name, entry=CALLER, gameplay_entry=ENTRY, return_pc=target,
            gp=[0x98110000 | serial % 2, 0xa1284e30, 0x56ff821c, 0x3aa62a41,
                SP, 0x6d4b839e, 0xac43ed39, 0xd5c583d0],
            eflags=0x202, before_fp=[0x027f, 0, 0x1f80], live_x87=[], size=size, total=total,
            use_host_protection=name.endswith('protected_return'),
            banks=[dict(address=address, before=bytes(data).hex()) for address, data in sorted(banks.items())]))
    return rows


def comparison_rows(scratch, inputs):
    entries = {row['id']: row for row in physical(scratch, [dict(row, return_pc=ENTRY)
        for row in copy.deepcopy(inputs)], 'checkpoint-staging-allocator-entry')}
    observed = physical(scratch, copy.deepcopy(inputs), 'original-checkpoint-allocator-returns')
    results = []
    for row in observed:
        original = entries[row['id']]
        assert original['completed'] and row['completed']
        assert original['boundary_gp'][1] == 0
        assert original['timestamps'] == []
        attempts = row['size'] > 0 and row['total'] > 0
        assert (ALLOC in row['executed_sites']) == attempts
        boundary = row['return_pc'] == PROTECTION_IMPORT
        completed_allocation = row['use_host_protection']
        allocated = boundary or completed_allocation
        assert row['host_protections'] == int(completed_allocation)
        assert len(row['timestamps']) == 1 + int(attempts and not allocated)
        assert (TICKS in row['executed_sites']) == (attempts and not allocated)
        assert (0x12f110 not in row['executed_sites'] and 0x404d10 not in row['executed_sites']
            and 0x2dbf74 not in row['executed_sites'])
        if allocated:
            assert all(site in row['executed_sites'] for site in (PAGES, 0x16e770, 0x12fec3, PROTECT, 0x2db4d1))
        if boundary:
            sp = row['boundary_gp'][4]
            base = next(bank for bank in row['banks'] if bank['address'] == SP - 0x3000)
            fields = struct.unpack_from('<4I', bytes.fromhex(base['after']), sp - base['address'])
            assert fields == (0x12fece, ARENA + 0x1000, row['size'], 4)
        else:
            assert row['boundary_gp'][0] == (ARENA + 0x1000 if allocated else 0)
            assert 0x13002b in row['executed_sites']
        initial = {bank['address']: bank['after'] for bank in original['banks']}
        results.append(dict(name=row['name'], before=abi(original), expected=abi(row),
            protected=boundary, completed_allocation=completed_allocation, size=row['size'],
            native_allocator_attempt=attempts, timestamps=row['timestamps'],
            writes=row['writes'][len(original['writes']):],
            banks=[dict(bank, before=initial[bank['address']]) for bank in row['banks']]))
    return results


DRIVER = CPP[:CPP.index('int main(')].replace(
    'native_campaign_save_pending_tu15.hpp', 'native_campaign_checkpoint_allocate_tu15.hpp') + r'''
#include "halo2/source_runtime_host_physical_memory.hpp"
int main(int argc,char **argv) try {
    if (argc!=2) return 2;
    std::ifstream input(argv[1]);
    const auto rows=Json::parse(input);
    for (const auto &row:rows) try {
        SourceRuntimeMemory memory;
        SourceRuntimeHostPhysicalMemory physical(memory);
        constexpr std::uint32_t arena=0x80061000u, payload=arena+4096u;
        const bool complete_allocation=row.at("completed_allocation");
        check(physical.allocate({0x4000u,arena&0x7fffffffu,(arena&0x7fffffffu)+0x3fffu,0x1000u,4u})==arena,
            "actual host backing at the source token");
        for(const auto &bank:row.at("banks")) {
            const auto address=bank.at("address").get<std::uint32_t>();
            const auto initial=bytes(bank.at("before"));
            if(address==arena)
                memory.write(address,initial);
            else
                memory.mount(address,initial,SourceRuntimeMemory::Access::ReadWrite,"checkpoint allocation fixture");
        }
        if(complete_allocation) {
            physical.protect(payload,4096u,2u);
            bool writable=true;
            try { memory.validate_mutable_view(payload,1u); }
            catch(const std::runtime_error &) { writable=false; }
            check(!writable,"native allocation starts read-only");
        }
        SourcePhysicsWorldRuntimeAbi state{};
        load(state,row.at("before"));
        std::vector<SourcePhysicsContactRecordStore> stores;
        const SourcePhysicsContactRecordObserver observe=[&](const auto &store){stores.push_back(store);};
        bool protected_boundary=false, applied_protection=false;
        std::uint32_t instruction=0;
        const auto mark_instruction=[&](std::uint32_t pc){instruction=pc;};
        constexpr std::array<std::uint32_t,3> service_sites{0x38846eu,0x21f590u,0x33b595u};
        const bool trace=false;
        unsigned timestamps=0;
        struct Protection {};
        SourcePhysicsWorldRuntimeServices services;
        services.instruction=mark_instruction;
        services.instruction_cursor={&instruction,&trace,&trace,std::span(service_sites),
            std::this_thread::get_id(),&typeid(mark_instruction),true,true};
        services.timestamp_counter=[&] {
            check(instruction==(timestamps?0x12ffceu:0x12ff20u),"authentic timestamp call site");
            return row.at("timestamps").at(timestamps++).get<std::uint64_t>();
        };
        services.required_owner=[&](auto &bank,auto call,auto &at,const auto &){
            check(&bank==&memory && call.target==0x800000b6u && call.instruction==0x2db4d1u && call.tail,
                "actual native protection import");
            std::array<std::uint32_t,4> frame{};
            memory.read(at.gp[4],std::as_writable_bytes(std::span(frame)));
            check(frame==std::array<std::uint32_t,4>{0x12feceu,payload,row.at("size"),4u},
                "actual native protection frame");
            if(!complete_allocation)
                throw Protection{};
            check(!applied_protection,"one platform protection for the selected extent");
            physical.protect(frame[1],frame[2],frame[3]);
            memory.validate_mutable_view(payload,1u);
            std::array<std::byte,1> same{};
            memory.read(payload,same);
            memory.write(payload,same);
            at.gp[4]+=16u;
            applied_protection=true;
        };
        try {
            native_campaign_checkpoint_allocate_tu15(memory,state,*state.floating_point,services,observe);
        } catch (const Protection &) { protected_boundary=true; }
        check(protected_boundary==row.at("protected").get<bool>(),"actual page protection handoff");
        check(applied_protection==complete_allocation,"actual host physical permission change");
        check(timestamps==row.at("timestamps").size(),"native timestamp count");
        compare(state,row.at("expected"));
        const auto &written=row.at("writes");
        check(stores.size()==written.size(),"store count " + std::to_string(stores.size()) +
            " expected " + std::to_string(written.size()));
        for(std::size_t i=0;i<stores.size();++i)
            check(equal(stores[i],decode(written[i])),"ordered store " + std::to_string(i) + " wanted " +
                written[i].dump() + " got PC "+std::to_string(stores[i].instruction));
        for(const auto &bank:row.at("banks")) {
            const auto expected=bytes(bank.at("after"));
            check(std::ranges::equal(memory.view(bank.at("address"),expected.size()),expected),"retained bank");
        }
    } catch(const std::exception &error) {
        throw std::runtime_error(row.at("name").get<std::string>()+": "+error.what());
    }
    std::cout << rows.size() << " native checkpoint allocation calls matched.\n";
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
    source = ROOT / 'src/campaign/ai/native_campaign_checkpoint_allocate_tu15.cpp'
    physical_source = ROOT / 'src/physics/native_tu15_physical_allocation.cpp'
    host_sources = tuple(ROOT / name for name in ('src/runtime/source_runtime_memory.cpp',
        'src/runtime/source_runtime_host_physical_memory.cpp', 'src/runtime/source_runtime_snapshot_bytes.cpp',
        'src/assets/cache_file_snapshot.cpp'))
    proof = (source, physical_source, OBSERVER, Path(__file__).resolve(),
        ROOT / 'include/halo2/native_campaign_checkpoint_allocate_tu15.hpp',
        ROOT / 'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
        ROOT / 'src/physics/runtime/native_tu15_physical_allocation_abi.hpp',
        ROOT / 'src/physics/runtime/native_tu15_page_allocate_abi.hpp',
        ROOT / 'src/physics/runtime/native_tu15_datum_specific.hpp',
        ROOT / 'src/platform/native_tu15_physical_protection_abi.hpp',
        ROOT / 'src/platform/native_tu15_tick_conversion.hpp',
        ROOT / 'tools/validate_native_campaign_checkpoint_copy_tu15.py',
        ROOT / 'tools/validate_native_campaign_save_pending_tu15.py',
        ROOT / 'tools/validate_native_campaign_ai_save_timer_tu15.py', *host_sources)
    pins = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    assert digest(NEW_DEFAULT) == NEW_PIN
    owners = reference(Xbe(NEW_DEFAULT), scratch)
    rows = comparison_rows(scratch, cases())
    fixture, driver = scratch / 'checkpoint-allocation.json', scratch / 'checkpoint-allocation.cpp'
    fixture.write_text(json.dumps(rows))
    driver.write_text(DRIVER)
    results = {}
    for label, compiler, options in (('gcc', 'g++', ['-O2']), ('clang', 'clang++', ['-O2']),
            ('sanitizers', 'g++', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie'])):
        executable = scratch / f'alloc-{label}'
        run([compiler, '-std=c++20', *options, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, source, physical_source, *host_sources, '-o', executable])
        results[label] = run([executable, fixture])
        print(results[label], flush=True)
    assert pins == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN, original_owners=owners,
        matched_refusals=[row['name'] for row in rows if not row['protected'] and not row['completed_allocation']],
        matched_physical_allocation_attempts=sum(row['native_allocator_attempt'] for row in rows),
        matched_protection_handoffs=sum(row['protected'] for row in rows),
        matched_protected_returns=[row['name'] for row in rows if row['completed_allocation']],
        observed_timestamp_inputs=sum(len(row['timestamps']) for row in rows),
        ordered_stores=sum(len(row['writes']) for row in rows), native_results=results, source_hashes=pins,
        owned_scratch=str(scratch),
        physical_protection_provider='Unchanged original SDK frame with Linux i386 mprotect on a real read-only page',
        full_protected_allocation=True,
        production_binding=False, retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
