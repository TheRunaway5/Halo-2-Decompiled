#!/usr/bin/env python3
"""Compare native TU1.5 BSP cache loading at the original provider boundaries."""

import argparse
from collections import Counter
from dataclasses import dataclass
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess

from validate_native_campaign_cache_header_validation_tu15 import run_until, step
from validate_native_campaign_menu_local_users_tu15 import (
    COMPARE_PREFIX, NEW_DEFAULT, NEW_PIN, OriginalAudioCpu, REGS, ROOT, RETURN, STACK,
    Xbe, _Code, destinations, frame,
)


HEADER = 'src/campaign/native_campaign_bsp_cache_load_tu15.hpp'
ENTRY, END, CALLER, CALLER_RETURN = 0x1255c0, 0x1256d2, 0x11ea14, 0x11ea19
BODY_SHA = '282d706941967fafd281c682bade333aed30748e83cf101b6f0b7787be6030a0'
READ, UPDATE, RETIRE, CLOSE, VERIFY, DIAG = 0x125870, 0x2e07f9, 0x21b5f0, 0x2e0847, 0x21b630, 0x9b3c0
EDGES = {0x1255e7: (READ, 0x1255ec, 12), 0x125617: (UPDATE, 0x12561c, 16),
         0x125620: (RETIRE, 0x125625, 4), 0x125645: (CLOSE, 0x12564a, 12),
         0x125664: (VERIFY, 0x125669, 8), 0x125676: (DIAG, 0x12567b, 4)}
STAGES = {ENTRY: 'entry', 0x1255ec: 'after_read', 0x12561c: 'after_update',
          0x12564a: 'after_close', 0x125669: 'after_verification',
          0x12567b: 'publish_bsp'}
DESCRIPTOR, BSP, TAGS, HANDLE = 0x1005000, 0x1006800, 0x1008400, 0x1005800
ORIGINAL_NAME, DIGEST, HANDLE_CELL, POLICY = 0x47c610, 0x47c714, 0x47c728, 0x47c72c
BSP_SLOT, TAG_TABLE_PTR = 0x556d94, 0x4f0414
BUILTIN_ROW, DIAGNOSTIC_BANK, DIAGNOSTIC_SIZE = 0x453c28, 0x51d2c8, 0x51d45c
NONE = 0xffffffff


@dataclass(frozen=True)
class Case:
    name: str
    entry: int = 0x1255ec
    length: int = 0x773
    eax: int = 0x731f2c01
    signed_bsp: bool = False
    earlier_error: bool = False
    handle_type: int = 3
    live_handle: bool = True
    valid_bsp: bool = True
    bsp_index: int = 4
    lightmap: int = NONE
    good_digest: bool = True
    caller: bool = False


def authenticate(image, code):
    assert hashlib.sha256(image.data).hexdigest() == NEW_PIN
    assert hashlib.sha256(image.read(ENTRY, END - ENTRY)).hexdigest() == BODY_SHA
    assert code.at(CALLER).bytes.hex() == 'e8a76b0000'
    assert code.at(CALLER).operands[0].imm == ENTRY
    for site, (target, resume, _) in EDGES.items():
        instruction = code.at(site)
        assert instruction.mnemonic == 'call' and instruction.operands[0].imm == target
        assert site + instruction.size == resume
    assert code.at(0x125888).operands[0].imm == 0x1a3b70
    for site, cell, ordinal in ((0x2e1004, 0x41b630, 0x80000151),
                                (0x2e100a, 0x41b634, 0x80000150)):
        jump = code.at(site)
        assert jump.mnemonic == 'jmp' and jump.operands[0].mem.disp == cell
        assert struct.unpack('<I',image.read(cell,4))[0] == ordinal


def corpus():
    lengths = (0, 1, 0x1ff, 0x200, 0x201, 0x7fffffff, 0xfffffe00, 0xffffffff)
    for length in lengths:
        yield Case(f'entry_{length:08x}', entry=ENTRY, length=length)
        yield Case(f'caller_{length:08x}', entry=ENTRY, length=length, caller=True)
    yield Case('read_failure', eax=0xc7aa2900)
    yield Case('unsigned_positive', live_handle=False)
    yield Case('invalid_sbsp', valid_bsp=False)
    yield Case('distinct_lightmap', bsp_index=-2, lightmap=0x91970006)
    yield Case('same_slot_lightmap', bsp_index=-1, lightmap=0x9197ffff)
    yield Case('early_signature_error_none', signed_bsp=True, earlier_error=True, live_handle=False)
    yield Case('early_signature_error_with_real_close_error', signed_bsp=True, earlier_error=True)
    yield Case('real_update_error_and_retire', signed_bsp=True)
    yield Case('actual_sha_update_boundary', signed_bsp=True, handle_type=2)
    yield Case('actual_sha_finalize_boundary', signed_bsp=True, earlier_error=True, handle_type=2)
    yield Case('declared_update_ok_then_real_close_error', entry=0x12561c, eax=0, signed_bsp=True)
    yield Case('declared_update_ok_without_handle', entry=0x12561c, eax=0, signed_bsp=True, live_handle=False)
    yield Case('declared_provider_disabled_signing', entry=0x12561c, eax=0, signed_bsp=False, live_handle=False)
    yield Case('declared_close_success_digest_match', entry=0x12564a, eax=0, signed_bsp=True)
    yield Case('declared_close_success_digest_mismatch', entry=0x12564a, eax=0, signed_bsp=True, good_digest=False)
    yield Case('declared_close_failure_retains_error', entry=0x12564a, eax=0x103, signed_bsp=True, valid_bsp=False)


def make_fixture(image, case, seed):
    stack = STACK - 4 * (seed % 4)
    outer_gp = [0xa7bc2771 + seed * 0x333 + i * 0x125 for i in range(8)]
    outer_gp[0], outer_gp[4] = DESCRIPTOR, stack
    pattern = lambda size: bytes((i + seed * 11) % 255 + 1 for i in range(size))
    stack_base = stack - 0x400
    stack_data = bytearray(pattern(0x420))
    struct.pack_into('<I', stack_data, 0x400, RETURN)
    gp = outer_gp.copy()
    if case.entry != ENTRY:
        gp[4] -= 0x12c
        struct.pack_into('<3I', stack_data, gp[4] - stack_base, outer_gp[7], outer_gp[6], outer_gp[3])
        gp[0], gp[7] = case.eax, DESCRIPTOR
        gp[3] &= 0xffffff00
        gp[6] = ((case.length + 0x1ff) & 0xfffffe00)
    name = image.read(BUILTIN_ROW, 0x104)
    digest = bytearray(image.read(BUILTIN_ROW + 0x104, 20))
    if not case.good_digest:
        digest[seed % len(digest)] ^= 1
    policy = name + bytes(digest) + struct.pack('<I3B', HANDLE if case.live_handle else NONE,
                                                case.signed_bsp, 1, case.earlier_error)
    descriptor = bytearray(pattern(0x20))
    struct.pack_into('<III', descriptor, 0, 0xda128f10 + seed, case.length, BSP)
    struct.pack_into('<h', descriptor, 0x14, case.bsp_index)
    struct.pack_into('<I', descriptor, 0x1c, case.lightmap)
    tag_bsp = 0x8891021f + seed
    tag_lightmap = 0x9d2bac70 + seed
    bsp = struct.pack('<4I', 0xbff30832, tag_bsp, tag_lightmap, 0x73627370 if case.valid_bsp else 0x73507370)
    banks = {stack_base: bytes(stack_data), DESCRIPTOR: bytes(descriptor), BSP: bsp,
             TAGS - 0x100: pattern(0x300), TAG_TABLE_PTR: struct.pack('<I', TAGS),
             BSP_SLOT: pattern(4), ORIGINAL_NAME: policy, HANDLE: struct.pack('<I',case.handle_type)+pattern(0x7c),
             DIAGNOSTIC_BANK: pattern(0x1a0)}
    for local_player in range(4):
        banks[0x55d774 + 0xc74 * local_player] = struct.pack('<I',NONE)
    return gp, outer_gp, banks, tag_bsp, tag_lightmap


def flag_mask(sites, code):
    flaggers = {'test','or','xor','cmp','add','sub','inc','shl'}
    mnemonic = next((code.at(site).mnemonic for site in reversed(sites)
                     if code.at(site).mnemonic in flaggers), None)
    if mnemonic == 'shl':
        return 0x6c5
    return 0xec5 if mnemonic in ('test','xor','or',None) else 0xed5


def capture_stage(cpu, code, registers, banks, stop, name, index):
    stage = STAGES[registers.rip]
    before = frame(cpu,registers)
    starts = {at:cpu.read(at,len(data)) for at,data in banks.items()}
    sites, stores, completed, edge = [], [], [], None
    while registers.rip != stop:
        pc = registers.rip
        assert ENTRY <= pc < END and len(sites) < 80
        sites.append(pc)
        pending = [(at,width,cpu.read(at,width)) for at,width in destinations(code.at(pc),registers)]
        registers = step(cpu,registers,code)
        stores.extend([pc,at,old.hex(),cpu.read(at,width).hex()] for at,width,old in pending)
        if pc in EDGES:
            target,resume,width = EDGES[pc]
            arguments = cpu.read(registers.rsp,width)
            assert registers.rip == target and struct.unpack_from('<I',arguments)[0] == resume
            call = dict(site=pc,target=target,resume=resume,args=arguments.hex())
            if target == RETIRE:
                call['before'] = frame(cpu,registers)
                assert cpu.read(HANDLE,4) == struct.pack('<I',3)
                registers = run_until(cpu,resume)
                assert cpu.read(HANDLE_CELL,4) == struct.pack('<I',NONE)
                call['after'] = frame(cpu,registers)
                completed.append(call)
                continue
            edge = call
            break
    return registers,dict(name=f'{name}_{index}_{stage}',stage=stage,before=before,after=frame(cpu,registers),
                          instructions=sites,stores=stores,edge=edge,completed=completed,flag_mask=flag_mask(sites,code),
                          banks=[[at,data.hex(),cpu.read(at,len(data)).hex()] for at,data in starts.items()])


def signed16(value):
    return struct.unpack('<h',struct.pack('<H',value & 0xffff))[0]


def capture(cpu,image,code,case,seed):
    gp, outer_gp, banks, new_bsp, new_lightmap = make_fixture(image,case,seed)
    for address,data in banks.items():
        cpu.write(address,data)
    cpu.prepare(CALLER if case.caller else case.entry,gp[4],dict(zip(REGS,gp,strict=True)))
    cpu.trace(6,cpu.debug_offset+7*8,0)
    registers=cpu.registers()
    stop=CALLER_RETURN if case.caller else RETURN
    if case.caller:
        registers=step(cpu,registers,code)
        assert registers.rip==ENTRY and cpu.read(registers.rsp,4)==struct.pack('<I',stop)
    rows, providers, verification_outcomes = [], [], []
    while registers.rip!=stop:
        registers,row=capture_stage(cpu,code,registers,banks,stop,case.name,len(rows))
        rows.append(row)
        providers.extend((call['target'],None) for call in row['completed'])
        edge=row['edge']
        if edge is None:
            break
        target, resume = edge['target'], edge['resume']
        arguments = bytes.fromhex(edge['args'])
        stack = registers.rsp
        if target==READ:
            rounded=(case.length+0x1ff)&0xfffffe00
            assert registers.rsi==rounded and registers.rdx==BSP
            assert struct.unpack('<3I',arguments)==(resume,NONE,0xda128f10+seed)
            registers=run_until(cpu,0x1a3b70)
            assert cpu.read(registers.rsp,12)==struct.pack('<3I',0x12588d,rounded,BSP)
            providers.append((target,0x1a3b70))
            break
        if target==UPDATE:
            assert struct.unpack('<4I',arguments)==(resume,HANDLE,BSP,case.length)
            if case.handle_type==2:
                registers=run_until(cpu,0x2e100a)
                assert cpu.read(registers.rsp,16)==struct.pack('<4I',0x2e0754,HANDLE+8,BSP,case.length)
                providers.append((target,0x2e100a))
                break
        if target==CLOSE:
            assert struct.unpack('<3I',arguments)==(resume,HANDLE,DIGEST)
            if case.handle_type==2:
                registers=run_until(cpu,0x2e1004)
                assert cpu.read(registers.rsp,12)==struct.pack('<3I',0x2e0772,HANDLE+8,DIGEST)
                providers.append((target,0x2e1004))
                break
        if target==VERIFY:
            output=struct.unpack_from('<I',arguments,4)[0]
            assert output==stack+0x14 and registers.rdx==output
            signing = cpu.read(POLICY,1) != bytes(1)
            prior_error = cpu.read(POLICY+2,1) != bytes(1)
            reason = 2 if prior_error else 1 if signing and not case.good_digest else 0
        if target==DIAG:
            assert registers.rax==0x120 and registers.rdx==stack+0x10
            report_data=cpu.read(registers.rdx,0x120)
        registers=run_until(cpu,resume)
        providers.append((target,None))
        assert registers.rsp==stack+len(arguments)
        if target in (UPDATE,CLOSE):
            assert registers.rax==0x32
        if target==VERIFY:
            assert (registers.rax&0xff)==(reason==0)
            assert cpu.read(output,8)==struct.pack('<2I',0,reason)
            if reason==1:
                assert cpu.read(output+0x10c,20)==cpu.read(DIGEST,20)
            verification_outcomes.append(reason)
        if target==DIAG:
            assert cpu.read(DIAGNOSTIC_BANK,1)==b'\1'
            assert cpu.read(DIAGNOSTIC_BANK+2,len(report_data))==report_data
            assert cpu.read(DIAGNOSTIC_SIZE,4)==struct.pack('<I',len(report_data))
    if registers.rip==stop:
        assert registers.rsp==outer_gp[4]+4 and all(getattr(registers,REGS[i])==outer_gp[i] for i in (3,6,7))
        expected=case.valid_bsp and not (case.entry==0x1255ec and case.eax&0xff==0)
        assert (registers.rax&0xff)==expected
        if expected:
            assert cpu.read(BSP_SLOT,4)==struct.pack('<I',BSP)
            bsp_slot=TAGS+16*case.bsp_index+8
            light_slot=TAGS+16*signed16(case.lightmap)+8
            tagged=case.lightmap!=NONE
            assert cpu.read(bsp_slot,4)==struct.pack('<I',new_lightmap if tagged and bsp_slot==light_slot else new_bsp)
            if tagged:
                assert cpu.read(light_slot,4)==struct.pack('<I',new_lightmap)
        else:
            assert cpu.read(BSP_SLOT,4)==banks[BSP_SLOT]
            assert cpu.read(TAGS-0x100,0x300)==banks[TAGS-0x100]
    return rows,providers,verification_outcomes


COMPARE = COMPARE_PREFIX.replace(
    '#include "campaign/native_campaign_menu_local_users_tu15.hpp"',
    '#include "campaign/native_campaign_bsp_cache_load_tu15.hpp"\n'
    '#include "campaign/native_campaign_cache_signature_tu15.hpp"\n'
    '#include "campaign/native_campaign_cache_signature_sdk_tu15.hpp"').replace(
    'namespace menu = native_campaign_menu_local_users_tu15;',
    'namespace bsp = native_campaign_bsp_cache_load_tu15;') + r'''
unsigned compare(const json &fixture) {
    Memory memory;
    for (const auto &bank : fixture.at("banks")) memory.banks.emplace(bank.at(0),unhex(bank.at(1)));
    auto writes=json::array(),instructions=json::array();
    const auto primary=[](std::uint32_t pc){return pc>=0x1255c0u&&pc<0x1256d2u;};
    SourcePhysicsContactRecordObserver observer=[&](const auto &store) {
        if(primary(store.instruction))
            writes.push_back(json::array({store.instruction,store.address,hex(store.before),hex(store.written)}));
    };
    SourcePhysicsContactRuntimeServices services;
    services.instruction=[&](std::uint32_t site){if(primary(site))instructions.push_back(site);};
    physics_world_runtime_detail::WorldState state{memory,observer,services,SourcePhysicsContactImage::TitleUpdate15};
    SourcePhysicsWorldRuntimeAbi abi{};
    const auto &before=fixture.at("before");
    abi.gp=before.at("gp").get<decltype(abi.gp)>();
    abi.eflags=before.at("flags");
    abi.x87_status=before.at("fp")[1];
    abi.floating_point=SourcePhysicsFactoryFloatingPoint{before.at("fp")[0],before.at("fp")[2]};
    const auto xmm=unhex(before.at("xmm"));
    std::memcpy(abi.xmm.data(),xmm.data(),xmm.size());
    state.load(abi);

    const auto &edge=fixture.at("edge");
    unsigned completed{};
    const auto verify_frame=[&](auto &child, const json &call) {
        const auto args=call.at("args").get<std::string>();
        std::vector<std::byte> frame(args.size()/2);
        memory.read(child.gp[4],frame);
        if(hex(frame)!=args) throw std::runtime_error("Native BSP load provider frame differs");
    };
    const auto dispatch=[&](auto &child,std::uint32_t owner,std::uint32_t site) {
        if (owner==0x21b5f0u && site==0x125620u) {
            const auto &call=fixture.at("completed").at(completed++);
            verify_frame(child,call);
            check_frame(child.save(),call.at("before"),0xec5u);
            const auto unowned=[](auto &,std::uint32_t,std::uint32_t) {
                throw std::runtime_error("Unsupported SDK selector should avoid a platform call");
            };
            const auto close=[&](auto &signature,std::uint32_t target,std::uint32_t call_site) {
                if(target!=0x2e0847u || call_site!=0x21b609u)
                    throw std::runtime_error("Signature commit chose a different child");
                native_campaign_cache_signature_sdk_tu15::SignatureSdk(signature,unowned).close();
            };
            native_campaign_cache_signature_tu15::CacheSignature(child,close).commit();
            check_frame(child.save(),call.at("after"),0xec5u);
            return;
        }
        if(edge.is_null() || site!=edge.at("site") || owner!=edge.at("target"))
            throw std::runtime_error("Native BSP load selected a different provider");
        verify_frame(child,edge);
        throw ChildBoundary{owner};
    };
    bsp::BspCacheLoad loader(state,dispatch);
    json reached;
    try {
        if(fixture.at("stage")=="entry") loader.run();
        else if(fixture.at("stage")=="after_read") loader.after_read();
        else if(fixture.at("stage")=="after_update") loader.after_update();
        else if(fixture.at("stage")=="after_close") loader.after_close();
        else if(fixture.at("stage")=="after_verification") loader.after_verification();
        else if(fixture.at("stage")=="publish_bsp") loader.publish_bsp();
        else throw std::runtime_error("Unknown BSP-load phase");
    } catch (const ChildBoundary &call) {
        reached=call.owner;
    }
    if(completed!=fixture.at("completed").size() || reached!=(edge.is_null()?json():edge.at("target")) ||
       instructions!=fixture.at("instructions") || writes!=fixture.at("stores"))
        throw std::runtime_error("BSP load provider, instruction, or store observations differ");
    check_frame(state.save(),fixture.at("after"),fixture.at("flag_mask"));
    for(const auto &bank:fixture.at("banks"))
        if(memory.banks.at(bank.at(0))!=unhex(bank.at(2)))
            throw std::runtime_error("BSP load final bank differs");
    return unsigned(writes.size());
}

int main(int argc,char **argv) {
    if(argc!=2)return 2;
    std::ifstream input(argv[1]);
    const auto rows=json::parse(input);
    unsigned stores=0;
    for(const auto &row:rows)try {
        stores+=compare(row);
    }catch(const std::exception &error) {
        std::cerr<<row.at("name")<<": "<<error.what()<<'\n';
        return 1;
    }
    std::cout<<rows.size()<<" physical BSP-load stages and "<<stores<<" ordered stores match\n";
}
'''


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report',type=Path,required=True)
    parser.add_argument('--sanitizers',action='store_true')
    args=parser.parse_args()
    scratch=Path(os.environ['HALO2_TEST_SCRATCH'])
    files=(HEADER,'tools/validate_native_campaign_bsp_cache_load_tu15.py',
           'src/campaign/native_campaign_cache_signature_tu15.hpp','src/campaign/native_campaign_cache_signature_sdk_tu15.hpp',
           'tools/validate_native_campaign_cache_header_validation_tu15.py',
           'tools/validate_native_campaign_menu_local_users_tu15.py','tools/validate_native_campaign_game_exit_tu15.py',
           'tools/original_audio_cpu.py','src/physics/runtime/physics_step_internal.hpp',
           'src/physics/runtime/physics_world_runtime_internal.hpp')
    pins={name:hashlib.sha256((ROOT/name).read_bytes()).hexdigest() for name in files}
    image,cases,rows,providers,verification_outcomes=Xbe(NEW_DEFAULT),list(corpus()),[],[],[]
    code=_Code(image,'.text')
    authenticate(image,code)
    with OriginalAudioCpu(image,scratch/'original.elf',0x27f,0x1f80) as cpu:
        for seed,case in enumerate(cases):
            stages,calls,reasons=capture(cpu,image,code,case,seed)
            rows.extend(stages)
            providers.extend(calls)
            verification_outcomes.extend(reasons)
    reached={pc for row in rows for pc in row['instructions']}
    assert reached=={op.address for op in code.md.disasm(image.read(ENTRY,END-ENTRY),ENTRY)}
    source,fixtures=scratch/'compare.cpp',scratch/'cases.json'
    source.write_text(COMPARE)
    fixtures.write_text(json.dumps(rows,separators=(',',':')))
    results,commands={},[]
    for compiler in ('g++','clang++'):
        binary=scratch/compiler
        command=[compiler,'-std=c++20','-O2','-fno-fast-math','-ffp-contract=off','-frounding-math',
                 '-Iinclude','-Isrc',str(source),'-o',str(binary)]
        if args.sanitizers:
            command.extend(('-fsanitize=address,undefined','-fno-omit-frame-pointer'))
        commands.append(command)
        subprocess.run(command,cwd=ROOT,check=True)
        results[compiler]=subprocess.check_output([binary,fixtures],text=True).strip()
        print(results[compiler],flush=True)
    assert all(hashlib.sha256((ROOT/name).read_bytes()).hexdigest()==pin for name,pin in pins.items())
    report=dict(passed=True,original_sha256=NEW_PIN,body=[ENTRY,END],body_sha256=BODY_SHA,
                original_caller=[CALLER,ENTRY,CALLER_RETURN],original_caller_frames=sum(case.caller for case in cases),
                original_native_stages=len(rows),stages=Counter(row['stage'] for row in rows),
                original_provider_returns=Counter(hex(target) for target,nested in providers if nested is None),
                stopped_nested_edges=Counter(f'{target:08x}->{nested:08x}' for target,nested in providers if nested),
                original_verification_outcomes=Counter(str(reason) for reason in verification_outcomes),
                original_hash_imports={'0x2e100a': [0x41b634,0x80000150], '0x2e1004': [0x41b630,0x80000151]},
                complete_true_bsp_returns=sum(row['edge'] is None and row['after']['gp'][0]&0xff==1 for row in rows),
                complete_false_bsp_returns=sum(row['edge'] is None and row['after']['gp'][0]&0xff==0 for row in rows),
                original_provider_calls=EDGES,declared_entry_register_stages=Counter(hex(case.entry) for case in cases if case.entry!=ENTRY),
                original_provider_results_injected=False,original_instructions_patched=False,
                total_ordered_stores=sum(len(row['stores']) for row in rows),
                all_executable_sites=[hex(pc) for pc in sorted(reached)],
                source_sha256=pins,address_undefined_sanitizers=args.sanitizers,
                production_binding_qualified=False,compilers=results,commands=commands,
                owned_scratch=str(scratch),retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True,exist_ok=True)
    args.report.write_text(json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    main()
