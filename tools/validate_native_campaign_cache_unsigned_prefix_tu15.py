#!/usr/bin/env python3
"""Compare the unsigned 1252E0 signature prefix for exact prepared stock map paths."""

import argparse
from collections import Counter
from dataclasses import dataclass
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess

import validate_native_campaign_cache_signature_initialization_tu15 as init
import validate_native_campaign_cache_signing_path_tu15 as signing
from validate_native_campaign_cache_header_validation_tu15 import run_until, step
from validate_native_campaign_menu_local_users_tu15 import (
    COMPARE as MENU_COMPARE, NEW_DEFAULT, NEW_PIN, OriginalAudioCpu, REGS, ROOT, Xbe, _Code,
    destinations, frame,
)


PREPARE, EXCEPTIONS, EXCEPTION_TABLE = 0x21b540, 0x21b8e0, 0x47c730
RETURN_PREPARE, REGISTRY_CALL, REJECTION = 0x125300, 0x12530a, 0x1253f7
LOCALE, SELECTED_SLOT = 0x48d508, 0x569af0
HEADER = 'src/campaign/native_campaign_cache_signature_tu15.hpp'
BODIES = {
    PREPARE: (0x21b5ae, 'c8f355d995c8d47d9d9896355588d8c3272ea57e6a2b9e0e813406468ebc1458'),
    EXCEPTIONS: (0x21b913, '82d61a10b23e3c8d06d889fd5fa9cb4b909c5a42c8f672dfd0cf77c77056dc30'),
    init.CALLER: (0x12530f, '05243ccc586ad7af13aca6711f28342716fa0647010de9aa7dd8fc589983172d'),
}
EDGES = {site:target for site,(target,_,_) in init.EDGES.items() if target!=init.BEGIN}
EDGES.update({0x21b555:init.LOOKUP,0x21b56d:EXCEPTIONS,0x21b58f:init.COPY})
MAPS = {
    '00a_introduction': (0,0x45f0f0,'4c5dc9276825d637682794607f72f116f7fbe821c1542623329dc4d5671844a7'),
    '07b_forerunnership': (12,0x4629b8,'96fda820e61091c1dca5a0d85b234becfb7b618b25977f33ce683f0f15ad5495'),
}


@dataclass(frozen=True)
class Case:
    label: str
    path: bytes
    enabled: bool
    admitted: bool
    exception_comparisons: int


def authenticate(image,code):
    init.authenticate(image,code)
    signing.authenticate(image,code)
    for entry,(end,digest) in BODIES.items():
        assert hashlib.sha256(image.read(entry,end-entry)).hexdigest()==digest
    for site,target in EDGES.items():
        op=code.at(site)
        assert op.mnemonic=='call' and op.operands[0].imm==target and op.size==5
    table=image.read(EXCEPTION_TABLE,60)
    assert hashlib.sha256(table).hexdigest()=='cac0d60fb5be717709aab2a3bcad4ee6eb2023c7d6c74aff39b12e94b80f1163'
    pointers=struct.unpack('<15I',table)
    assert len(set(pointers))==15
    paths={address:image.read(address,0x104).split(b'\0',1)[0]+b'\0' for address in pointers}
    builtins=image.read(init.BUILTIN,13*init.ROW_BYTES)
    builtin_paths=[builtins[i:i+0x104].split(b'\0',1)[0]+b'\0' for i in range(0,len(builtins),init.ROW_BYTES)]
    assert not (set(paths.values()) & set(builtin_paths))
    archive=builtins+table+b''.join(paths[address] for address in sorted(paths))
    assert len(archive)==4399 and hashlib.sha256(archive).hexdigest()=='3abe186145cb64ffc9564b5f4480f10c5e91806ef0832940838778765f5e5598'
    assert image.read(signing.REGISTERED,signing.ENABLED-signing.REGISTERED+1)==bytes(0x15e5)
    assert image.read(LOCALE,4)==bytes(4)
    return pointers,paths,builtin_paths,hashlib.sha256(archive).hexdigest()


def prepared_maps(root,pointers,paths):
    manifests=[json.loads((root/file).read_text()) for file in ('provenance.json','graphics-conversion.json')]
    outputs={}
    for leaf,(index,address,pin) in MAPS.items():
        relative=f'halo2/h2_maps_win64_dx11/{leaf}.map'
        path=root/relative
        with path.open('rb') as stream:
            data=stream.read(896)
            stream.seek(0)
            digest=hashlib.file_digest(stream,'sha256').hexdigest()
        assert digest==pin and data[:8]==struct.pack('<II',0x68656164,13)
        scenario=data[0xd0:0x1d0].split(b'\0',1)[0]
        assert scenario==paths[address][:-1] and pointers[index]==address
        def has_pin(obj):
            if isinstance(obj,list): return any(map(has_pin,obj))
            if isinstance(obj,dict):
                return (obj.get('path')==relative and obj.get('converted_sha256')==pin) or any(map(has_pin,obj.values()))
            return False
        assert all(has_pin(manifest) for manifest in manifests)
        outputs[leaf]=dict(path=str(path),sha256=pin,scenario=scenario.decode(),
                           exception_ordinal=index,exception_pointer_cell=hex(EXCEPTION_TABLE+4*index),
                           exception_pointer=hex(address))
    return outputs


def corpus(maps):
    for leaf,row in maps.items():
        path=row['scenario'].encode()
        count=1+row['exception_ordinal']
        yield Case(leaf+'_cold',path,False,True,0)
        yield Case(leaf+'_factory_registered_other',path,True,True,count)
        yield Case(leaf+'_uppercase_factory_registered_other',path.upper(),True,True,count)
    yield Case('unknown_disabled',b'scenarios\\solo\\unlisted\\unlisted',False,True,0)
    yield Case('unknown_active_registration',b'scenarios\\solo\\unlisted\\unlisted',True,False,15)
    yield Case('short_path_is_not_exception',b'd:\\maps\\07b_forerunnership.map',True,False,15)


def run_exception(cpu,resume):
    # Execute the entire source exception search and count actual compare calls.
    cpu.trace(6,cpu.debug_offset,resume)
    cpu.trace(6,cpu.debug_offset+8,0x21b8f8)
    cpu.trace(6,cpu.debug_offset+7*8,5)
    seen=[]
    while True:
        cpu.trace(7)
        registers=cpu.wait_stop()
        if registers.rip==resume:
            cpu.trace(6,cpu.debug_offset+7*8,0)
            return registers,seen
        assert registers.rip==0x21b8f8 and len(seen)<15
        seen.append(registers.rax)


def capture(cpu,code,case,seed,factory_bank,pointers):
    # Reproduce the no-XBE world's writable signing state and cold CRT locale.
    stack,source=init.STACK-4*(seed%4),init.PATH+seed%4
    gp=[0x8cc419e1+seed*0xa3+i*0x135 for i in range(8)]
    gp[0],gp[4],gp[6]=source,stack,source
    stack_bytes=bytes((i+7*seed)%255+1 for i in range(0x620))
    bank=bytearray(0x11f)
    struct.pack_into('<I',bank,0x118,0xffffffff)
    banks={stack-0x600:stack_bytes,source:case.path.ljust(0x120,b'\0'),init.NAME:bank,LOCALE:bytes(4),
           SELECTED_SLOT:struct.pack('<I',0xffffffff),
           signing.REGISTERED:factory_bank if case.enabled else bytes(0x15e5)}
    for address,raw in banks.items():
        cpu.write(address,bytes(raw))
    cpu.prepare(init.CALLER,gp[4],dict(zip(REGS,gp,strict=True)))
    cpu.trace(6,cpu.debug_offset+7*8,0)
    registers=run_until(cpu,init.ENTRY)
    records,provider_outcomes,exception_pointers=[],Counter(),[]
    for owner,stop in ((init.ENTRY,init.CALL_RETURN),(PREPARE,RETURN_PREPARE)):
        assert registers.rip==owner
        owner_stack=registers.rsp
        output=registers.rax if owner==PREPARE else None
        if output is not None:
            assert cpu.read(owner_stack,8)==struct.pack('<2I',RETURN_PREPARE,gp[6])
            assert output==owner_stack+24
        while registers.rip!=stop:
            stage=registers.rip
            before=frame(cpu,registers)
            starts={at:cpu.read(at,len(raw)) for at,raw in banks.items()}
            sites,stores,edge,last_flags=[],[],None,None
            while registers.rip!=stop:
                pc=registers.rip
                assert owner<=pc<(init.END if owner==init.ENTRY else BODIES[PREPARE][0])
                op=code.at(pc)
                sites.append(pc)
                if op.mnemonic in ('add','sub','test','xor','or','cmp'):
                    last_flags=op.mnemonic
                destinations_here=[(registers.rdi,4)] if pc==0x21b553 else destinations(op,registers)
                pending=[(at,n,cpu.read(at,n)) for at,n in destinations_here]
                registers=step(cpu,registers,code)
                stores.extend([pc,at,old.hex(),cpu.read(at,n).hex()] for at,n,old in pending)
                if pc in EDGES:
                    target=EDGES[pc]
                    size={init.COPY:16,init.LOOKUP:8,EXCEPTIONS:4}[target]
                    args=cpu.read(registers.rsp,size)
                    assert registers.rip==target and struct.unpack_from('<I',args)[0]==pc+5
                    edge=dict(site=pc,target=target,resume=pc+5,args=args.hex())
                    break
            records.append(dict(name=f'{case.label}_{stage:x}',stage=stage,edge=edge,
                                before=before,after=frame(cpu,registers),sites=sites,stores=stores,
                                flag_mask=0xec5 if last_flags in (None,'test','xor','or') else 0xed5,
                                banks=[[at,data.hex(),cpu.read(at,len(data)).hex()] for at,data in starts.items()]))
            if not edge: continue
            target=edge['target']
            entry_stack=registers.rsp
            if target==EXCEPTIONS:
                registers,seen=run_exception(cpu,edge['resume'])
                assert registers.rax&255==int(case.admitted)
                exception_pointers.extend(seen)
            else:
                registers=run_until(cpu,edge['resume'])
            assert registers.rsp==entry_stack+(8 if target==init.LOOKUP else 4)
            if target==init.LOOKUP: assert registers.rax&255==0
            provider_outcomes[hex(target)]+=1
            if target==EXCEPTIONS:
                # MOV BL,AL belongs to the actual returning caller frame.
                registers=step(cpu,registers,code)
            if pc==0x21b58f:
                # Verify the rejection diagnostic and return on original CPU.
                registers=run_until(cpu,stop)
        assert registers.rsp==owner_stack+(4 if owner==init.ENTRY else 8)
        if owner==init.ENTRY:
            assert cpu.read(init.NAME,0x104)==case.path.ljust(0x104,b'\0')
            assert cpu.read(init.NAME+0x104,0x14)==bytes(0x14)
            assert cpu.read(0x47c728,7)==bytes.fromhex('ffffffff000100')
            registers=run_until(cpu,PREPARE)
    assert registers.rax&255==int(case.admitted)
    assert exception_pointers==list(pointers[:case.exception_comparisons])
    expected_diagnostic=bytes(0x120) if case.admitted else bytes(8)+case.path.ljust(0x118,b'\0')
    assert cpu.read(output,0x120)==expected_diagnostic
    assert cpu.read(SELECTED_SLOT,4)==banks[SELECTED_SLOT]
    assert cpu.read(init.NAME,0x104)==case.path.ljust(0x104,b'\0')
    assert cpu.read(0x47c728,7)==bytes.fromhex('ffffffff000100')
    destination=REGISTRY_CALL if case.admitted else REJECTION
    registers=run_until(cpu,destination)
    report=dict(name=case.label,registration_enabled=case.enabled,admitted=case.admitted,
                original_destination=hex(registers.rip),exception_comparisons=case.exception_comparisons,
                exception_pointers=list(map(hex,exception_pointers)),provider_returns=provider_outcomes)
    return records,report


COMPARE=MENU_COMPARE.split('unsigned compare(',1)[0].replace(
    '#include "campaign/native_campaign_menu_local_users_tu15.hpp"',
    '#include "campaign/native_campaign_cache_signature_initialization_tu15.hpp"\n'
    '#include "campaign/native_campaign_cache_signature_tu15.hpp"').replace(
    'namespace menu = native_campaign_menu_local_users_tu15;',
    'namespace init = native_campaign_cache_signature_initialization_tu15;\n'
    'namespace signing = native_campaign_cache_signature_tu15;')+r'''
unsigned compare(const json &fixture) {
    Memory memory;
    for (const auto &bank : fixture.at("banks")) memory.banks.emplace(bank.at(0),unhex(bank.at(1)));
    auto writes=json::array(), instructions=json::array();
    SourcePhysicsContactRecordObserver observer=[&](const auto &store) {
        writes.push_back(json::array({store.instruction,store.address,hex(store.before),hex(store.written)}));
    };
    SourcePhysicsContactRuntimeServices services;
    services.instruction=[&](std::uint32_t site) {instructions.push_back(site);};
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
        if (edge.is_null() || owner!=edge.at("target") || site!=edge.at("site"))
            throw std::runtime_error("Unsigned prefix entered an unexpected provider");
        const auto args=edge.at("args").get<std::string>();
        std::vector<std::byte> frame(args.size()/2);
        memory.read(callee.gp[4],frame);
        if (hex(frame)!=args) throw std::runtime_error("Unsigned prefix provider frame differs");
        throw ChildBoundary{owner};
    };
    init::SignatureInitialization initialization(state,dispatch);
    signing::CacheSignature preparation(state,dispatch);
    json reached;
    try {
        switch (fixture.at("stage").get<std::uint32_t>()) {
        case 0x21b4e0u: initialization.run(); break;
        case 0x21b4f7u: initialization.continue_after_copy(); break;
        case 0x21b507u: initialization.continue_after_path_lookup(); break;
        case 0x21b540u: preparation.prepare_read(); break;
        case 0x21b55au: preparation.prepare_after_lookup(); break;
        case 0x21b574u: preparation.finish_prepare(); break;
        default: throw std::runtime_error("Unexpected unsigned native continuation");
        }
    } catch (const ChildBoundary &provider) {
        reached=provider.owner;
    }
    if (reached!=(edge.is_null()?json():edge.at("target")))
        throw std::runtime_error("Unsigned prefix provider boundary differs");
    compare_log(instructions,fixture.at("sites"),"Instruction order");
    compare_log(writes,fixture.at("stores"),"Ordered writes");
    check_frame(state.save(),fixture.at("after"),fixture.at("flag_mask"));
    for (const auto &bank : fixture.at("banks"))
        if (memory.banks.at(bank.at(0))!=unhex(bank.at(2)))
            throw std::runtime_error("Unsigned prefix changed a retained memory bank");
    return unsigned(writes.size());
}

int main(int argc,char **argv) {
    if (argc!=2) return 2;
    std::ifstream input(argv[1]);
    const auto rows=json::parse(input);
    unsigned stores=0;
    for (const auto &row : rows) try {
        stores+=compare(row);
    } catch (const std::exception &error) {
        std::cerr<<row.at("name")<<": "<<error.what()<<'\n';
        return 1;
    }
    std::cout<<rows.size()<<" physical unsigned prefix stages and "<<stores<<" ordered stores match\n";
}
'''


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report',type=Path,required=True)
    parser.add_argument('--prepared-cache',type=Path)
    parser.add_argument('--sanitizers',action='store_true')
    args=parser.parse_args()
    prepared=args.prepared_cache or ROOT/Path((ROOT/'assets/mcc-source.tsv').read_text().splitlines()[1].split('\t')[1])
    scratch=Path(os.environ['HALO2_TEST_SCRATCH'])
    files=(HEADER,init.HEADER,Path(__file__).resolve().relative_to(ROOT),
           'tools/validate_native_campaign_cache_signature_initialization_tu15.py',
           'tools/validate_native_campaign_cache_signing_path_tu15.py',
           'tools/validate_native_campaign_cache_header_validation_tu15.py',
           'tools/validate_native_campaign_menu_local_users_tu15.py','tools/validate_native_campaign_game_exit_tu15.py',
           'tools/original_audio_cpu.py','src/physics/runtime/physics_step_internal.hpp',
           'src/physics/runtime/physics_world_runtime_internal.hpp','include/halo2/prepared_cache_signing_data_tu15.hpp')
    pins={str(name):hashlib.sha256((ROOT/name).read_bytes()).hexdigest() for name in files}
    image=Xbe(NEW_DEFAULT)
    code=_Code(image,'.text')
    pointers,paths,builtin,archive=authenticate(image,code)
    maps=prepared_maps(prepared,pointers,paths)
    unrelated=builtin[8][:-1]
    rows,outcomes=[],[]
    with OriginalAudioCpu(image,scratch/'original.elf',0x27f,0x1f80) as cpu:
        factory_bank=signing.actual_registered_factory(cpu,(unrelated,),1)
        for seed,case in enumerate(corpus(maps)):
            captured,outcome=capture(cpu,code,case,seed,factory_bank,pointers)
            rows.extend(captured)
            outcomes.append(outcome)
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
    report=dict(passed=True,original_xbe_sha256=NEW_PIN,prepared_maps=maps,prepared_signing_archive_sha256=archive,
                exception_count=len(pointers),factory_registered_count=1,factory_unrelated_path=unrelated.decode(),
                original_cases=outcomes,original_initialization_body_sha256=init.BODY_PIN,
                original_bodies={hex(key):value for key,value in BODIES.items()},physical_stages=len(rows),
                ordered_stores=sum(len(row['stores']) for row in rows),
                rejection_epilogue_physical_only=True,
                original_sdk_or_sha_providers_called=False,cache_registry_entered=False,
                provider_results_supplied=False,original_instructions_patched=False,production_binding_qualified=False,
                address_undefined_sanitizers=args.sanitizers,compilers=results,source_sha256=pins,commands=commands,
                owned_scratch=str(scratch),retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True,exist_ok=True)
    args.report.write_text(json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    main()
