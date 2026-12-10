#!/usr/bin/env python3
"""Compare native TU1.5 registry lookup around actual normalization and comparison."""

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


HEADER = 'src/campaign/native_campaign_cache_registry_lookup_tu15.hpp'
ENTRY, END, NORMALIZE, COMPARE_PATH = 0x1a4e80, 0x1a4edc, 0x1a51d0, 0x11f2f0
BODY_SHA = 'aefce417d7172f6e5d808380d8bbb472f09738b3c5e51664e238e0c18ed0b395'
NORMALIZE_SHA = '468ea93b9cd82156c11158f11ee0ff7819f339446f677ca7e757fa4dd61cdca7'
CALLER, CALL, RESUME, VALIDATE = 0x125308, 0x12530a, 0x12530f, 0x125260
PATH, REGISTRY, SLOT_BYTES, SLOTS = 0x1005000, 0x566ad8, 0x804, 6
HEADER_POINTER, SELECTED_SLOT, NONE = 0x556590, 0x569af0, 0xffffffff
EDGES = {0x1a4e98: (NORMALIZE, 0x1a4e9d), 0x1a4eaa: (COMPARE_PATH, 0x1a4eaf)}
STAGES = {ENTRY: 'entry', 0x1a4e9d: 'after_normalization', 0x1a4eaf: 'after_compare'}


@dataclass(frozen=True)
class Case:
    name: str
    request: bytes
    normalized: bytes
    hits: tuple[int, ...] = ()
    caller: bool = False
    cold: bool = False


def authenticate(image, code):
    assert hashlib.sha256(image.data).hexdigest() == NEW_PIN
    assert hashlib.sha256(image.read(ENTRY, END - ENTRY)).hexdigest() == BODY_SHA
    assert hashlib.sha256(image.read(NORMALIZE, 0x87)).hexdigest() == NORMALIZE_SHA
    assert code.at(CALLER).bytes.hex() == '8bc6'
    for site, (target, resume) in {**EDGES, CALL: (ENTRY, RESUME)}.items():
        op = code.at(site)
        assert op.mnemonic == 'call' and op.operands[0].imm == target and site + op.size == resume
    assert code.at(0x125335).operands[0].imm == VALIDATE
    assert code.at(0x12532c).bytes.hex() == 'f3a5'
    assert image.read(REGISTRY, SLOT_BYTES * SLOTS) == bytes(SLOT_BYTES * SLOTS)


def corpus():
    for index in range(SLOTS):
        yield Case(f'exact_slot_{index}', b'LOCKOUT.MAP', b'd:\\maps\\lockout.map',(index,),index % 2 == 0)
    yield Case('first_duplicate_wins', b'maps\\TURF.MAP', b'd:\\maps\\turf.map',(0,3,5),True)
    yield Case('first_middle_duplicate_wins', b'Midship', b'd:\\maps\\midship.map',(2,4),True)
    yield Case('multiple_extension', b'd:\\maps\\Midship.debug.map', b'd:\\maps\\midship.map',(5,),True)
    yield Case('retains_t_drive', b't:\\DLC\\Relic.MAP', b't:\\dlc\\relic.map',(2,),True)
    yield Case('retains_w_drive', b'w:\\User\\Coagulation.MAP', b'w:\\user\\coagulation.map',(4,),True)
    yield Case('uppercase_drive_falls_back', b'T:\\DLC\\Relic.MAP', b'd:\\maps\\relic.map',(4,),True)
    yield Case('empty_leaf', b'', b'd:\\maps\\.map',(3,))
    yield Case('missing_populated_registry', b'Turf', b'd:\\maps\\turf.map',caller=True)
    yield Case('missing_cold_registry', b'Lockout', b'd:\\maps\\lockout.map',caller=True,cold=True)
    yield Case('missing_cold_empty_request', b'', b'd:\\maps\\.map',cold=True)


def setup(cpu, case, seed):
    stack=STACK-4*(seed%4)
    source=PATH+seed%4
    gp=[0xaefc6c29+seed*0x21a+i*0x31 for i in range(8)]
    gp[0],gp[4],gp[6]=source,stack,source
    pattern=lambda size:bytes((i+seed*31)%255+1 for i in range(size))
    table=bytearray(bytes(SLOT_BYTES*SLOTS) if case.cold else pattern(SLOT_BYTES*SLOTS))
    if not case.cold:
        for slot in range(SLOTS):
            start=slot*SLOT_BYTES+0x24
            if slot in case.hits:
                name=case.normalized.upper() if seed%2 else case.normalized
            else:
                name=f'd:\\maps\\nonmatching_{slot}.map'.encode()
            table[start:start+len(name)+1]=name+b'\0'
    banks={
        stack-0x600:pattern(0x600)+struct.pack('<I',RETURN)+pattern(0x10),
        source:case.request+b'\0'+bytes(8),
        REGISTRY:bytes(table),
        SELECTED_SLOT:struct.pack('<I',0x821f3491),
        HEADER_POINTER:pattern(0x800),
    }
    for address,data in banks.items():
        cpu.write(address,data)
    cpu.prepare(CALLER if case.caller else ENTRY,stack,dict(zip(REGS,gp,strict=True)))
    cpu.trace(6,cpu.debug_offset+7*8,0)
    return gp,banks,source


def capture_stage(cpu,code,registers,banks,stop,name,index):
    stage=STAGES[registers.rip]
    before=frame(cpu,registers)
    starts={at:cpu.read(at,len(data)) for at,data in banks.items()}
    sites,stores,edge=[],[],None
    while registers.rip!=stop:
        pc=registers.rip
        assert ENTRY<=pc<END and len(sites)<24
        sites.append(pc)
        pending=[(at,width,cpu.read(at,width)) for at,width in destinations(code.at(pc),registers)]
        registers=step(cpu,registers,code)
        stores.extend([pc,at,old.hex(),cpu.read(at,width).hex()] for at,width,old in pending)
        if pc in EDGES:
            target,resume=EDGES[pc]
            args=cpu.read(registers.rsp,4)
            assert registers.rip==target and struct.unpack('<I',args)[0]==resume
            edge=dict(site=pc,target=target,resume=resume,args=args.hex())
            break
    flag_site=next(pc for pc in reversed(sites) if code.at(pc).mnemonic in ('add','cmp','sub','or','xor','test'))
    undefined_af=code.at(flag_site).mnemonic in ('or','xor','test')
    return registers,dict(name=f'{name}_{index}_{stage}',stage=stage,before=before,after=frame(cpu,registers),
                          instructions=sites,stores=stores,edge=edge,flag_mask=0xec5 if undefined_af else 0xed5,
                          banks=[[at,data.hex(),cpu.read(at,len(data)).hex()] for at,data in starts.items()])


def capture(cpu,code,case,seed):
    gp,banks,source=setup(cpu,case,seed)
    registers=cpu.registers()
    stop=RESUME if case.caller else RETURN
    if case.caller:
        registers=step(cpu,registers,code)
        assert registers.rip==CALL and registers.rax==source
        registers=step(cpu,registers,code)
        assert registers.rip==ENTRY and cpu.read(registers.rsp,4)==struct.pack('<I',RESUME)
    rows,visits=[],[]
    providers=Counter()
    normalized_path=registers.rsp-0x100
    while registers.rip!=stop:
        registers,row=capture_stage(cpu,code,registers,banks,stop,case.name,len(rows))
        rows.append(row)
        if row['edge'] is None:
            break
        target,resume=row['edge']['target'],row['edge']['resume']
        provider_stack=registers.rsp
        if target==NORMALIZE:
            assert registers.rdi==source and registers.rbx==normalized_path
            assert cpu.read(normalized_path,1)==bytes(1)
        else:
            slot=len(visits)
            assert registers.rcx==normalized_path and registers.rax==REGISTRY+slot*SLOT_BYTES+0x24
            visits.append(slot)
        registers=run_until(cpu,resume)
        assert registers.rsp==provider_stack+4
        providers[hex(target)]+=1
        if target==NORMALIZE:
            assert cpu.read(normalized_path,0x100).split(b'\0',1)[0]==case.normalized
        else:
            assert (registers.rax==0)==(visits[-1] in case.hits)
    expected=case.hits[0] if case.hits else NONE
    assert registers.rax==expected and registers.rsp==gp[4]+(0 if case.caller else 4)
    assert all(getattr(registers,REGS[i])==gp[i] for i in (3,5,6,7))
    assert visits==list(range(expected+1 if expected!=NONE else SLOTS))
    assert cpu.read(REGISTRY,SLOT_BYTES*SLOTS)==banks[REGISTRY]
    assert cpu.read(SELECTED_SLOT,4)==banks[SELECTED_SLOT]
    assert cpu.read(HEADER_POINTER,0x800)==banks[HEADER_POINTER]
    if not case.caller:
        return rows,providers,'direct_return'
    if expected==NONE:
        return rows,providers,'unadmitted_slot_return'
    registers=run_until(cpu,VALIDATE)
    assert registers.rsi==HEADER_POINTER and registers.rbx&0xff==1
    assert cpu.read(registers.rsp,4)==struct.pack('<I',0x12533a)
    assert cpu.read(SELECTED_SLOT,4)==struct.pack('<I',expected)
    start=expected*SLOT_BYTES+4
    assert cpu.read(HEADER_POINTER,0x800)==banks[REGISTRY][start:start+0x800]
    return rows,providers,'selected_header_validator_entry'


COMPARE = COMPARE_PREFIX.replace(
    '#include "campaign/native_campaign_menu_local_users_tu15.hpp"',
    '#include "campaign/native_campaign_cache_registry_lookup_tu15.hpp"').replace(
    'namespace menu = native_campaign_menu_local_users_tu15;',
    'namespace registry = native_campaign_cache_registry_lookup_tu15;') + r'''
unsigned compare(const json &fixture) {
    Memory memory;
    for(const auto &bank : fixture.at("banks")) memory.banks.emplace(bank.at(0),unhex(bank.at(1)));
    auto writes=json::array(), instructions=json::array();
    SourcePhysicsContactRecordObserver observer=[&](const auto &store) {
        writes.push_back(json::array({store.instruction,store.address,hex(store.before),hex(store.written)}));
    };
    SourcePhysicsContactRuntimeServices services;
    services.instruction=[&](std::uint32_t site){instructions.push_back(site);};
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
    const auto dispatch=[&](auto &callee,std::uint32_t owner,std::uint32_t site) {
        if(edge.is_null() || owner!=edge.at("target") || site!=edge.at("site"))
            throw std::runtime_error("Unexpected cache registry provider");
        std::array<std::byte,4> frame;
        memory.read(callee.gp[4],frame);
        if(hex(frame)!=edge.at("args").get<std::string>())
            throw std::runtime_error("Cache registry provider CALL frame differs");
        throw ChildBoundary{owner};
    };
    registry::CacheRegistryLookup lookup(state,dispatch);
    json reached;
    try {
        if(fixture.at("stage")=="entry") lookup.run();
        else if(fixture.at("stage")=="after_normalization") lookup.continue_after_normalization();
        else if(fixture.at("stage")=="after_compare") lookup.continue_after_compare();
        else throw std::runtime_error("Missing cache registry continuation");
    } catch(const ChildBoundary &provider) {
        reached=provider.owner;
    }
    if(reached!=(edge.is_null()?json():edge.at("target")) ||
       instructions!=fixture.at("instructions") || writes!=fixture.at("stores"))
        throw std::runtime_error("Cache registry provider, instruction or ordered stores differ");
    check_frame(state.save(),fixture.at("after"),fixture.at("flag_mask"));
    for(const auto &bank:fixture.at("banks"))
        if(memory.banks.at(bank.at(0))!=unhex(bank.at(2)))
            throw std::runtime_error("Cache registry lookup changed retained bytes");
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
    std::cout<<rows.size()<<" physical cache registry stages and "<<stores<<" ordered stores match\n";
}
'''


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report',type=Path,required=True)
    parser.add_argument('--sanitizers',action='store_true')
    args=parser.parse_args()
    scratch=Path(os.environ['HALO2_TEST_SCRATCH'])
    files=(HEADER,'tools/validate_native_campaign_cache_registry_lookup_tu15.py',
           'tools/validate_native_campaign_cache_header_validation_tu15.py',
           'tools/validate_native_campaign_menu_local_users_tu15.py',
           'tools/validate_native_campaign_game_exit_tu15.py','tools/original_audio_cpu.py',
           'src/physics/runtime/physics_step_internal.hpp','src/physics/runtime/physics_world_runtime_internal.hpp')
    pins={name:hashlib.sha256((ROOT/name).read_bytes()).hexdigest() for name in files}
    image,cases,rows=Xbe(NEW_DEFAULT),list(corpus()),[]
    code=_Code(image,'.text')
    authenticate(image,code)
    providers,outcomes=Counter(),Counter()
    with OriginalAudioCpu(image,scratch/'original.elf',0x27f,0x1f80) as cpu:
        for seed,case in enumerate(cases):
            captured,calls,outcome=capture(cpu,code,case,seed)
            rows.extend(captured)
            providers.update(calls)
            outcomes[outcome]+=1
    sites={site for row in rows for site in row['instructions']}
    assert sites=={op.address for op in code.md.disasm(image.read(ENTRY,END-ENTRY),ENTRY)}
    assert {case.hits[0] for case in cases if case.hits}==set(range(SLOTS))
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
                original_normalizer=[NORMALIZE,0x1a5257,NORMALIZE_SHA],original_loader_call=[CALL,ENTRY,RESUME],
                discovered_original_lookup_cases=len(cases),original_caller_frames=sum(case.caller for case in cases),
                original_caller_outcomes=outcomes,physical_stages=len(rows),original_provider_returns=providers,
                source_registry=[REGISTRY,SLOTS,SLOT_BYTES,0x24],missing_selected_index=NONE,
                miss_is_stopped_before_selected_cell_write=True,
                unchecked_missing_header_source=REGISTRY-SLOT_BYTES+4,original_bsp_or_map_loader_started=False,
                ordered_primary_stores=sum(len(row['stores']) for row in rows),
                all_executable_sites=[hex(pc) for pc in sorted(sites)],original_instructions_patched=False,
                provider_results_supplied=False,cold_registry_misses=sum(case.cold for case in cases),
                source_sha256=pins,address_undefined_sanitizers=args.sanitizers,
                production_binding_qualified=False,compilers=results,commands=commands,
                owned_scratch=str(scratch),retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True,exist_ok=True)
    args.report.write_text(json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    main()
