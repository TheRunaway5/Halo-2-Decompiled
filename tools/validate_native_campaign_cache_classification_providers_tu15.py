#!/usr/bin/env python3
"""Compare native cache classification fallbacks with the unchanged TU1.5 caller."""

import argparse
from collections import Counter
from dataclasses import dataclass
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess

import validate_native_campaign_cache_classification_tu15 as classifier
from validate_native_campaign_cache_header_validation_tu15 import run_until, step
from validate_native_campaign_menu_local_users_tu15 import (
    NEW_DEFAULT, NEW_PIN, OriginalAudioCpu, REGS, ROOT, RETURN, Xbe, _Code, destinations, frame,
)


HEADER = 'src/campaign/native_campaign_cache_classification_providers_tu15.hpp'
CLASSIFIER = classifier.ENTRY
SECONDARY, ALTERNATE_A, ALTERNATE_B = classifier.SECONDARY_LOOKUP, classifier.ALTERNATE_A, classifier.ALTERNATE_B
NORMALIZE, REGISTRY, COMPARE_PATH = classifier.NORMALIZE, classifier.REGISTRY_LOOKUP, 0x11f2f0
OWNERS = (CLASSIFIER, SECONDARY, ALTERNATE_A, ALTERNATE_B)
EXTERNAL = frozenset((NORMALIZE, REGISTRY, COMPARE_PATH))
EDGES = {**classifier.EDGES, 0x1a448a: NORMALIZE, 0x1a425d: NORMALIZE, 0x1a4270: NORMALIZE,
         0x1a4280: COMPARE_PATH, 0x1a42bd: NORMALIZE, 0x1a42d0: NORMALIZE, 0x1a42e0: COMPARE_PATH}
COLD = ((classifier.SECONDARY, 0x840), (0x56ab69, 0x203), (0x56ad6c, 4), (0x56ad70, 0x100), (0x56ae70, 4))
FLAG_OPS = frozenset(('sub','add','cmp','test','xor','or','sbb'))


@dataclass(frozen=True)
class Fixture:
    case: classifier.Case
    owner: int
    expected: int
    edits: tuple[tuple[int, bytes], ...] = ()


def corpus():
    for case in classifier.corpus():
        if not case.hits:
            yield Fixture(case, CLASSIFIER, case.classification)
    cold = tuple((address, bytes(size)) for address,size in COLD[1:])
    yield Fixture(classifier.Case('cold_empty_path', b'', b'd:\\maps\\.map', 2, True), CLASSIFIER, 2, cold)
    yield Fixture(classifier.Case('cold_nonempty_path', b'LOCKOUT', b'd:\\maps\\lockout.map', 0, True), CLASSIFIER, 0, cold)
    for row in range(classifier.ROWS):
        name = [b'Turf', b'Lockout'][row%2]
        path = b'd:\\maps\\'+name.lower()+b'.map'
        case = classifier.Case(f'direct_secondary_row_{row}',name,path,4,secondary=((row,3),))
        yield Fixture(case, SECONDARY, classifier.SECONDARY+row*classifier.ROW_BYTES)
    secondary = classifier.SECONDARY
    yield Fixture(classifier.Case('secondary_raw_uppercase_misses',b'Lockout',b'd:\\maps\\lockout.map',0),
                  SECONDARY, 0, ((secondary,b'D:\\MAPS\\LOCKOUT.MAP\0'),))
    for i,different in enumerate((b'e:\\maps\\lockout.map\0', b'd;\\maps\\lockout.map\0')):
        yield Fixture(classifier.Case(f'secondary_mismatch_pair_byte_{i}',b'Lockout',b'd:\\maps\\lockout.map',0),
                      SECONDARY, 0, ((secondary,different),))
    for index,owner in enumerate((ALTERNATE_A,ALTERNATE_B)):
        retained,_ = classifier.FILES[index]
        for alias,file_name in ((0, b'MAPS\\TURF.MAP'), (0x345678ef, b'Maps\\Turf.Debug.MAP'),
                                (classifier.NONE, b'Turf'), (0x890abcd, b'Maps\\Lockout.MAP')):
            handles = tuple(alias if bank==index else None for bank in range(2))
            case = classifier.Case(f'alternate_{index}_stored_{alias:x}', b'Turf', b'd:\\maps\\turf.map',
                                   0, alternates=handles)
            expected = classifier.NONE if b'Lockout' in file_name else alias
            yield Fixture(case, owner, expected, ((retained,file_name+b'\0'),))
        handles = tuple(0x90 if bank==index else None for bank in range(2))
        case = classifier.Case(f'alternate_{index}_retained_drive', b't:\\DLC\\Relic.MAP',
                               b't:\\dlc\\relic.map', 0, alternates=handles)
        yield Fixture(case, owner, 0x90, ((retained,b't:\\dlc\\RELIC.map\0'),))


def authenticate(image, code):
    classifier.authenticate(image,code)
    for site, target in EDGES.items():
        op = code.at(site)
        assert op.mnemonic=='call' and op.operands[0].imm==target and op.size==5
    return {hex(address):dict(bytes=size,sha256=hashlib.sha256(image.read(address,size)).hexdigest())
            for address,size in COLD if image.read(address,size)==bytes(size)}


def setup(cpu,code,donors,fixture,seed):
    registers,banks,source=classifier.setup(cpu,code,donors,fixture.case,seed)
    for address,raw in fixture.edits:
        # Clear region changes remain fully covered by their declared bank.
        for base,data in banks.items():
            offset=address-base
            if 0<=offset<len(data):
                changed=bytearray(data)
                changed[offset:offset+len(raw)]=raw
                banks[base]=changed
                break
        else:
            banks[address]=raw
        cpu.write(address,raw)
    if fixture.owner!=CLASSIFIER:
        gp={name:getattr(registers,name) for name in REGS}
        gp['rcx' if fixture.owner==SECONDARY else 'rax']=source
        cpu.prepare(fixture.owner,registers.rsp,gp)
        registers=cpu.registers()
    return registers,banks


def capture(cpu,code,donors,fixture,seed):
    registers,banks=setup(cpu,code,donors,fixture,seed)
    stop=classifier.JOIN if fixture.case.caller else RETURN
    initial_sp=registers.rsp
    owned_frames=[]
    stage_entry,stage_resumes=fixture.owner,[]
    rows,providers=[],Counter()
    while registers.rip!=stop:
        before=frame(cpu,registers)
        initial={at:cpu.read(at,len(data)) for at,data in banks.items()}
        sites,stores,edge,last_flags=[],[],None,None
        while registers.rip!=stop:
            site=registers.rip
            assert any(owner<=site<classifier.BODIES[owner][0] for owner in OWNERS),hex(site)
            op=code.at(site)
            sites.append(site)
            if op.mnemonic in FLAG_OPS:
                last_flags=op.mnemonic
            pending=[(at,n,cpu.read(at,n)) for at,n in destinations(op,registers)]
            registers=step(cpu,registers,code)
            stores.extend([site,at,old.hex(),cpu.read(at,n).hex()] for at,n,old in pending)
            if site in EDGES:
                target,resume=EDGES[site],site+5
                assert registers.rip==target and cpu.read(registers.rsp,4)==struct.pack('<I',resume)
                if target in OWNERS:
                    owned_frames.append(resume)
                else:
                    assert target in EXTERNAL
                    edge=dict(site=site,target=target,resume=resume)
                    break
            elif op.mnemonic=='ret' and owned_frames:
                assert registers.rip==owned_frames.pop()
        rows.append(dict(name=f'{fixture.case.name}_{len(rows)}',entry=stage_entry,resumes=stage_resumes,
                         before=before,after=frame(cpu,registers),sites=sites,stores=stores,edge=edge,
                         flag_mask=0xec5 if last_flags in ('or','xor','test') else 0xed5,
                         banks=[[at,data.hex(),cpu.read(at,len(data)).hex()] for at,data in initial.items()]))
        if edge:
            target=edge['target']
            sp=registers.rsp
            registers=run_until(cpu,edge['resume'])
            assert registers.rsp==sp+4
            providers[hex(target)]+=1
            stage_entry=None
            stage_resumes=[edge['resume'],*reversed(owned_frames)]
    assert not owned_frames and registers.rsp==initial_sp+4
    assert registers.rax==fixture.expected,(fixture.case.name,hex(registers.rax),hex(fixture.expected))
    assert all(cpu.read(at,len(data))==bytes(data) for at,data in banks.items() if classifier.REGISTRY<=at<classifier.PATH)
    destination=None
    if fixture.case.caller:
        registers=step(cpu,registers,code)
        destination=registers.rip
        assert destination==classifier.TARGETS[fixture.expected]
    return rows,providers,destination


COMPARE = classifier.COMPARE.split('unsigned compare(',1)[0].replace(
    '#include "campaign/native_campaign_cache_classification_tu15.hpp"',
    '#include "campaign/native_campaign_cache_classification_tu15.hpp"\n'
    '#include "campaign/native_campaign_cache_classification_providers_tu15.hpp"') + r'''
unsigned compare(const json &fixture) {
    Memory memory;
    for (const auto &bank : fixture.at("banks")) memory.banks.emplace(bank.at(0),unhex(bank.at(1)));
    auto writes = json::array(), instructions = json::array();
    SourcePhysicsContactRecordObserver observer = [&](const auto &store) {
        writes.push_back(json::array({store.instruction,store.address,hex(store.before),hex(store.written)}));
    };
    SourcePhysicsContactRuntimeServices services;
    services.instruction = [&](std::uint32_t site) { instructions.push_back(site); };
    physics_world_runtime_detail::WorldState state{memory,observer,services,SourcePhysicsContactImage::TitleUpdate15};
    SourcePhysicsWorldRuntimeAbi abi{};
    const auto &before = fixture.at("before");
    abi.gp = before.at("gp").get<decltype(abi.gp)>();
    abi.eflags = before.at("flags");
    abi.x87_status = before.at("fp")[1];
    abi.floating_point = SourcePhysicsFactoryFloatingPoint{before.at("fp")[0],before.at("fp")[2]};
    const auto xmm = unhex(before.at("xmm"));
    std::memcpy(abi.xmm.data(),xmm.data(),xmm.size());
    state.load(abi);
    const auto &expected = fixture.at("edge");
    std::function<void(physics_world_runtime_detail::WorldState &, std::uint32_t, std::uint32_t)> dispatch;
    dispatch = [&](auto &callee,std::uint32_t owner,std::uint32_t site) {
        if (owner == 0x1a4470u || owner == 0x1a4240u || owner == 0x1a42a0u) {
            cache::CacheClassificationProviders(callee,dispatch).run(owner);
            return;
        }
        if (expected.is_null() || owner!=expected.at("target") || site!=expected.at("site") ||
            physics_step_detail::r(callee.memory,callee.gp[4],4)!=expected.at("resume"))
            throw std::runtime_error("Native fallback provider frame differs");
        throw ChildBoundary{owner};
    };
    cache::CacheClassification classifier(state,dispatch);
    cache::CacheClassificationProviders providers(state,dispatch);
    json reached;
    try {
        if (!fixture.at("entry").is_null()) {
            const auto entry=fixture.at("entry").get<std::uint32_t>();
            if (entry == 0x1a4320u) classifier.run();
            else providers.run(entry);
        }
        for (const auto &resume : fixture.at("resumes")) {
            switch(resume.get<std::uint32_t>()) {
            case 0x1a4338u: classifier.after_normalization(); break;
            case 0x1a4341u: classifier.after_registry(); break;
            case 0x1a435bu: classifier.after_secondary(); break;
            case 0x1a437du: classifier.after_first_alternate(); break;
            case 0x1a4397u: classifier.after_second_alternate(); break;
            default: providers.resume(resume); break;
            }
        }
    } catch (const ChildBoundary &provider) {
        reached = provider.owner;
    }
    if (reached != (expected.is_null()?json():expected.at("target")))
        throw std::runtime_error("Cache fallback reached a different owner");
    compare_log(instructions,fixture.at("sites"),"Instruction order");
    compare_log(writes,fixture.at("stores"),"Ordered writes");
    check_frame(state.save(),fixture.at("after"),fixture.at("flag_mask"));
    for (const auto &bank : fixture.at("banks"))
        if (memory.banks.at(bank.at(0))!=unhex(bank.at(2)))
            throw std::runtime_error("Cache fallback changed a retained memory range");
    return unsigned(writes.size());
}

int main(int argc,char **argv) {
    if (argc!=2) return 2;
    std::ifstream input(argv[1]);
    const auto rows = json::parse(input);
    unsigned stores=0;
    for (const auto &row : rows) try {
        stores+=compare(row);
    } catch(const std::exception &error) {
        std::cerr<<row.at("name")<<": "<<error.what()<<'\n';
        return 1;
    }
    std::cout<<rows.size()<<" physical cache fallback stages and "<<stores<<" ordered stores match\n";
}
'''


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report',type=Path,required=True)
    parser.add_argument('--sanitizers',action='store_true')
    args=parser.parse_args()
    scratch=Path(os.environ['HALO2_TEST_SCRATCH'])
    files=(HEADER,classifier.HEADER,Path(__file__).resolve().relative_to(ROOT),
           'tools/validate_native_campaign_cache_classification_tu15.py',
           'tools/validate_native_campaign_cache_header_validation_tu15.py',
           'tools/validate_native_campaign_menu_local_users_tu15.py','tools/validate_native_campaign_game_exit_tu15.py',
           'tools/original_audio_cpu.py','src/physics/runtime/physics_step_internal.hpp',
           'src/physics/runtime/physics_world_runtime_internal.hpp')
    pins={str(name):hashlib.sha256((ROOT/name).read_bytes()).hexdigest() for name in files}
    image,cases,rows,providers,targets=Xbe(NEW_DEFAULT),list(corpus()),[],Counter(),Counter()
    code=_Code(image,'.text')
    cold=authenticate(image,code)
    assert len(cold)==len(COLD)
    donors=dict(classifier.donor_headers())
    with OriginalAudioCpu(image,scratch/'original.elf',0x27f,0x1f80) as cpu:
        for seed,fixture in enumerate(cases):
            captured,called,target=capture(cpu,code,donors,fixture,seed)
            rows.extend(captured)
            providers.update(called)
            if target:
                targets[hex(target)]+=1
    sites={site for row in rows for site in row['sites']}
    coverage={hex(owner):[hex(i.address) for i in code.md.disasm(image.read(owner,classifier.BODIES[owner][0]-owner),owner)
                          if i.address not in sites] for owner in OWNERS}
    assert all(not coverage[hex(owner)] for owner in OWNERS[1:]),coverage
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
    report=dict(passed=True,original_xbe_sha256=NEW_PIN,original_bodies={hex(key):value for key,value in classifier.BODIES.items()},
                original_cold_banks=cold,original_cases=len(cases),original_caller_frames=sum(f.case.caller for f in cases),
                source_cases_by_entry=Counter(hex(f.owner) for f in cases),original_caller_destinations=targets,
                original_sites=len(sites),unvisited_sites_by_owner=coverage,physical_stages=len(rows),
                ordered_stores=sum(len(r['stores']) for r in rows),actual_original_provider_returns=providers,
                cold_empty_path_classification=2,provider_results_supplied=False,original_instructions_patched=False,
                production_binding_qualified=False,compilers=results,address_undefined_sanitizers=args.sanitizers,
                source_sha256=pins,commands=commands,owned_scratch=str(scratch),retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True,exist_ok=True)
    args.report.write_text(json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    main()
