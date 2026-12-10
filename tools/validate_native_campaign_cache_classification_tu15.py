#!/usr/bin/env python3
"""Physically compare the TU1.5 cache classifier around its genuine providers."""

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
    COMPARE as MENU_COMPARE, NEW_DEFAULT, NEW_PIN, OriginalAudioCpu, REGS, ROOT, RETURN, STACK,
    Xbe, _Code, destinations, frame,
)


HEADER = 'src/campaign/native_campaign_cache_classification_tu15.hpp'
ENTRY, END = 0x1a4320, 0x1a43aa
CALLER, CALL, JOIN = 0x191890, 0x19189f, 0x1918a4
TARGETS = (0x1918ab, 0x1918ab, 0x1918ab, 0x1918b5, 0x19190d)
NORMALIZE, REGISTRY_LOOKUP, SECONDARY_LOOKUP, ALTERNATE_A, ALTERNATE_B = (
    0x1a51d0, 0x1a4e80, 0x1a4470, 0x1a4240, 0x1a42a0,
)
BODIES = {
    ENTRY: (END, 'd32dcf7f8ad884f467302a1af236043cc661569b0f3b8b4e93006bdca9dc726b'),
    NORMALIZE: (0x1a5257, '468ea93b9cd82156c11158f11ee0ff7819f339446f677ca7e757fa4dd61cdca7'),
    REGISTRY_LOOKUP: (0x1a4edc, 'aefce417d7172f6e5d808380d8bbb472f09738b3c5e51664e238e0c18ed0b395'),
    SECONDARY_LOOKUP: (0x1a4501, '31abb85f0f749287fdc8074844ccbf09422c33e5e08b54ff5787f9a310df1bbb'),
    ALTERNATE_A: (0x1a429a, 'c4b9bd9817ccb32f24bbb0aeca43532c564cbf326f883f45db27be257667c058'),
    ALTERNATE_B: (0x1a42fa, 'ebce8a140e4ddf99bb8d2bea70aacdcbd695e7c3175487981630cd6b242a706c'),
}
EDGES = {0x1a4333: NORMALIZE, 0x1a433c: REGISTRY_LOOKUP, 0x1a4356: SECONDARY_LOOKUP,
         0x1a4378: ALTERNATE_A, 0x1a4392: ALTERNATE_B}
PATH, REGISTRY, SLOT_BYTES, SLOTS = 0x1005000, 0x566ad8, 0x804, 6
SECONDARY, ROW_BYTES, ROWS = 0x569af4, 0x108, 8
FILES = ((0x56ab69, 0x56ad6c), (0x56ad70, 0x56ae70))
NONE = 0xffffffff
STOCK = {
    'lockout': (
        b'scenarios\\multi\\lockout\\lockout',
        '54681106880e9c97f16980c373c3cc633774f0ee8b682c61b5125e51e4c61827'),
    '00a_introduction': (
        b'scenarios\\solo\\00a_introduction\\00a_introduction',
        'd98103bc9d5bb864ed284fed246397a0b073c6f054b87a6e48bfe37cf13b7ce6'),
}


@dataclass(frozen=True)
class Case:
    name: str
    request: bytes
    normalized: bytes
    classification: int
    caller: bool = False
    hits: tuple[int, ...] = ()
    secondary: tuple[tuple[int, int], ...] = ()
    alternates: tuple[int | None, int | None] = (None, None)
    donor: str | None = None


def corpus():
    for index in range(SLOTS):
        donor = '00a_introduction' if index % 2 else 'lockout'
        yield Case(f'original_header_slot_{index}_{donor}', STOCK[donor][0],
                   b'd:\\maps\\' + donor.encode() + b'.map', 3, index >= 3, (index,), donor=donor)
    yield Case('registered_precedes_secondary_and_alternates', STOCK['lockout'][0], b'd:\\maps\\lockout.map',
               3, True, (0, 4, 5), ((2, 4),), (0x12, 0x34), 'lockout')
    yield Case('retains_t_path_on_repeated_normalization', b't:\\DLC\\Relic.MAP', b't:\\dlc\\relic.map', 3,
               True, (5,))
    yield Case('retains_w_path_on_repeated_normalization', b'w:\\User\\Coagulation.MAP',
               b'w:\\user\\coagulation.map', 3, False, (3,))
    yield Case('uppercase_drive_follows_default', b'W:\\User\\Headlong.MAP', b'd:\\maps\\headlong.map', 3,
               False, (0,))
    filename = b'd:\\maps\\lockout.map'
    request = STOCK['lockout'][0]
    yield Case('secondary_status_three_precedes_alternates', request, filename, 4,
               True, secondary=((0, 3),), alternates=(0x11, 0x22))
    yield Case('secondary_last_record_four', request, filename, 4, True, secondary=((7, 4),))
    yield Case('secondary_first_match_wins_even_if_later_status_is_higher', request, filename, 2,
               True, secondary=((0, 2), (7, 3)), alternates=(0x11, 0x22))
    yield Case('secondary_uses_signed_status_comparison', request, filename, 1,
               True, secondary=((4, -1),), alternates=(None, 0))
    yield Case('secondary_max_positive_status', request, filename, 4, False, secondary=((2, 0x7fffffff),))
    yield Case('alternate_a_accepts_zero_handle', request, filename, 2, True, alternates=(0, 0x22))
    yield Case('alternate_a_rejects_none_handle', request, filename, 1, False, alternates=(NONE, 0x22))
    yield Case('alternate_b_rejects_none_handle', request, filename, 0, True, alternates=(None, NONE))
    yield Case('missing_on_all_original_tables', request, filename, 0, True)
    yield Case('empty_input_with_no_alternate_handles', b'', b'd:\\maps\\.map', 0,
               False, alternates=(NONE, NONE))


def authenticate(image, code):
    assert hashlib.sha256(image.data).hexdigest() == NEW_PIN
    for at, (end, digest) in BODIES.items():
        assert hashlib.sha256(image.read(at, end-at)).hexdigest() == digest
    for site, owner in {**EDGES, CALL: ENTRY}.items():
        op = code.at(site)
        assert op.mnemonic == 'call' and op.operands[0].imm == owner and op.size == 5
    assert struct.unpack('<5I', image.read(0x191958, 20)) == TARGETS
    assert image.read(REGISTRY, SLOTS*SLOT_BYTES) == bytes(SLOTS*SLOT_BYTES)
    assert image.read(SECONDARY, ROWS*ROW_BYTES) == bytes(ROWS*ROW_BYTES)


def donor_headers():
    for name, (scenario, digest) in STOCK.items():
        with (ROOT/'assets/disc/maps'/f'{name}.map').open('rb') as stream:
            header = stream.read(0x800)
        assert hashlib.sha256(header).hexdigest() == digest
        assert header[0x1bc:0x2bc].split(b'\0',1)[0] == scenario and not header[0x20]
        yield name, header


def setup(cpu, code, donor, case, seed):
    stack = STACK - 4*(seed%4)
    source = PATH + seed%4
    gp = [0xa3196f01 + seed*0x110 + index*0x37 for index in range(8)]
    gp[0], gp[4] = source-(0x1c if case.caller else 0), stack
    stack_bytes = bytes((index+seed*31)%255+1 for index in range(0x900))
    stack_bytes += struct.pack('<I', RETURN) + bytes(16)
    registry, secondary = bytearray(SLOTS*SLOT_BYTES), bytearray(ROWS*ROW_BYTES)
    if case.hits:
        for slot in case.hits:
            start = slot*SLOT_BYTES
            struct.pack_into('<I', registry, start, 0x2468+slot)
            if case.donor:
                registry[start+4:start+SLOT_BYTES] = donor[case.donor]
            path = case.normalized.upper() if seed%2 else case.normalized
            registry[start+0x24:start+0x24+len(path)+1] = path+b'\0'
    for row, status in case.secondary:
        start = row*ROW_BYTES
        secondary[start:start+len(case.normalized)+1] = case.normalized+b'\0'
        struct.pack_into('<I', secondary, start+0x104, status & NONE)
    banks = {stack-0x900: stack_bytes, source-0x1c: bytes(0x1c)+case.request+b'\0'+bytes(16),
             REGISTRY: registry, SECONDARY: secondary}
    for (name, handle), alias in zip(FILES, case.alternates, strict=True):
        # Distinct populated names make the empty/request-match case explicit.
        path = case.request if alias is not None else b'nonmatching_cache'
        banks[name] = path+b'\0'+bytes(16)
        banks[handle] = struct.pack('<I', alias if alias is not None else 0)
    for address, data in banks.items():
        cpu.write(address, bytes(data))
    cpu.prepare(CALLER if case.caller else ENTRY, stack, dict(zip(REGS,gp,strict=True)))
    cpu.trace(6,cpu.debug_offset+7*8,0)
    registers = cpu.registers()
    if case.caller:
        while registers.rip != ENTRY:
            assert CALLER <= registers.rip <= CALL
            registers = step(cpu,registers,code)
        assert cpu.read(registers.rsp,4) == struct.pack('<I',JOIN)
    assert registers.rax == source
    return registers, banks, source


def capture(cpu, code, donors, case, seed):
    registers, banks, source = setup(cpu,code,donors,case,seed)
    initial_stack, stop = registers.rsp, JOIN if case.caller else RETURN
    normalized = initial_stack - 0x100
    rows, provider_returns = [], []
    while registers.rip != stop:
        entry = registers.rip
        before = frame(cpu,registers)
        starts = {at:cpu.read(at,len(data)) for at,data in banks.items()}
        edge,last_flags = None,None
        sites,stores = [],[]
        while registers.rip != stop:
            site = registers.rip
            assert ENTRY <= site < END and len(sites)<24
            op = code.at(site)
            sites.append(site)
            if op.mnemonic in ('sub','add','cmp','test','xor'):
                last_flags = op.mnemonic
            pending = [(at,n,cpu.read(at,n)) for at,n in destinations(op,registers)]
            registers = step(cpu,registers,code)
            stores.extend([site,at,old.hex(),cpu.read(at,n).hex()] for at,n,old in pending)
            if site in EDGES:
                owner,resume = EDGES[site],site+5
                assert registers.rip == owner and cpu.read(registers.rsp,4) == struct.pack('<I',resume)
                edge = dict(site=site, owner=owner, resume=resume)
                break
        rows.append(dict(name=f'{case.name}_{entry:x}', entry=entry, before=before, after=frame(cpu,registers),
                         sites=sites, stores=stores, edge=edge, flag_mask=0xec5 if last_flags in ('test','xor') else 0xed5,
                         banks=[[at,data.hex(),cpu.read(at,len(data)).hex()] for at,data in starts.items()]))
        if not edge:
            continue
        owner = edge['owner']
        expect = {NORMALIZE:normalized, REGISTRY_LOOKUP:min(case.hits,default=NONE),
                  SECONDARY_LOOKUP:SECONDARY+min(row for row, _ in case.secondary)*ROW_BYTES if case.secondary else 0,
                  ALTERNATE_A:NONE if case.alternates[0] is None else case.alternates[0],
                  ALTERNATE_B:NONE if case.alternates[1] is None else case.alternates[1]}[owner]
        if owner == NORMALIZE:
            assert registers.rdi == source and registers.rbx == normalized
        if owner in (REGISTRY_LOOKUP, ALTERNATE_A, ALTERNATE_B):
            assert registers.rax == (normalized if owner==REGISTRY_LOOKUP else source)
        if owner == SECONDARY_LOOKUP:
            assert registers.rcx == source
        original_stack = registers.rsp
        registers = run_until(cpu,edge['resume'])
        assert registers.rsp == original_stack+4 and registers.rax == expect
        if owner == NORMALIZE:
            assert cpu.read(normalized,0x100).split(b'\0',1)[0] == case.normalized
        provider_returns.append(owner)
    assert registers.rax == case.classification and registers.rsp == initial_stack+4
    assert all(cpu.read(at,len(data)) == bytes(data) for at,data in banks.items() if at >= REGISTRY and at < PATH)
    destination = None
    if case.caller:
        registers = step(cpu,registers,code)
        destination = registers.rip
        assert destination == TARGETS[case.classification]
    return rows,provider_returns,destination


COMPARE = MENU_COMPARE.split('unsigned compare(',1)[0].replace(
    '#include "campaign/native_campaign_menu_local_users_tu15.hpp"',
    '#include "campaign/native_campaign_cache_classification_tu15.hpp"').replace(
    'namespace menu = native_campaign_menu_local_users_tu15;',
    'namespace cache = native_campaign_cache_classification_tu15;') + r'''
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
    const auto &edge = fixture.at("edge");
    const auto dispatch = [&](auto &callee,std::uint32_t owner,std::uint32_t site) {
        if (edge.is_null() || owner!=edge.at("owner") || site!=edge.at("site") ||
            physics_step_detail::r(callee.memory,callee.gp[4],4)!=edge.at("resume"))
            throw std::runtime_error("Native cache classifier provider frame differs");
        throw ChildBoundary{owner};
    };
    cache::CacheClassification classifier(state,dispatch);
    json reached;
    try {
        switch(fixture.at("entry").get<std::uint32_t>()) {
        case 0x1a4320u: classifier.run(); break;
        case 0x1a4338u: classifier.after_normalization(); break;
        case 0x1a4341u: classifier.after_registry(); break;
        case 0x1a435bu: classifier.after_secondary(); break;
        case 0x1a437du: classifier.after_first_alternate(); break;
        case 0x1a4397u: classifier.after_second_alternate(); break;
        default: throw std::runtime_error("Unexpected native cache classifier continuation");
        }
    } catch (const ChildBoundary &provider) {
        reached = provider.owner;
    }
    if (reached != (edge.is_null()?json():edge.at("owner")))
        throw std::runtime_error("Cache classifier reached a different owner");
    compare_log(instructions,fixture.at("sites"),"Instruction order");
    compare_log(writes,fixture.at("stores"),"Ordered writes");
    check_frame(state.save(),fixture.at("after"),fixture.at("flag_mask"));
    for (const auto &bank : fixture.at("banks"))
        if (memory.banks.at(bank.at(0))!=unhex(bank.at(2)))
            throw std::runtime_error("Cache classifier changed a retained memory range");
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
    std::cout<<rows.size()<<" physical cache classifier stages and "<<stores<<" ordered stores match\n";
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report',type=Path,required=True)
    parser.add_argument('--sanitizers',action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    files = (HEADER,'tools/validate_native_campaign_cache_classification_tu15.py',
             'tools/validate_native_campaign_cache_header_validation_tu15.py',
             'tools/validate_native_campaign_menu_local_users_tu15.py','tools/validate_native_campaign_game_exit_tu15.py',
             'tools/original_audio_cpu.py','src/physics/runtime/physics_step_internal.hpp',
             'src/physics/runtime/physics_world_runtime_internal.hpp')
    pins = {name:hashlib.sha256((ROOT/name).read_bytes()).hexdigest() for name in files}
    image,cases,rows,providers,targets = Xbe(NEW_DEFAULT),list(corpus()),[],Counter(),Counter()
    code = _Code(image,'.text')
    authenticate(image,code)
    donors = dict(donor_headers())
    with OriginalAudioCpu(image,scratch/'original.elf',0x27f,0x1f80) as cpu:
        for seed,case in enumerate(cases):
            captured,called,destination = capture(cpu,code,donors,case,seed)
            rows += captured
            providers.update(map(hex,called))
            if destination:
                targets[hex(destination)]+=1
    sites = {site for row in rows for site in row['sites']}
    assert sites == {op.address for op in code.md.disasm(image.read(ENTRY,END-ENTRY),ENTRY)}
    assert {case.classification for case in cases if case.caller} == set(range(5))
    source,fixtures = scratch/'compare.cpp',scratch/'cases.json'
    source.write_text(COMPARE)
    fixtures.write_text(json.dumps(rows,separators=(',',':')))
    results,commands = {},[]
    for compiler in ('g++','clang++'):
        binary = scratch/compiler
        command = [compiler,'-std=c++20','-O2','-fno-fast-math','-ffp-contract=off','-frounding-math',
                   '-Iinclude','-Isrc',str(source),'-o',str(binary)]
        if args.sanitizers:
            command.extend(('-fsanitize=address,undefined','-fno-omit-frame-pointer'))
        commands.append(command)
        subprocess.run(command,cwd=ROOT,check=True)
        results[compiler]=subprocess.check_output([binary,fixtures],text=True).strip()
        print(results[compiler],flush=True)
    assert all(hashlib.sha256((ROOT/name).read_bytes()).hexdigest()==pin for name,pin in pins.items())
    report = dict(passed=True,original_xbe_sha256=NEW_PIN,original_bodies={hex(key):value for key,value in BODIES.items()},
                  original_donor_headers={key:hashlib.sha256(value).hexdigest() for key,value in donors.items()},
                  original_cases=len(cases),source_case_counts=Counter(case.classification for case in cases),
                  original_caller_frames=sum(case.caller for case in cases),original_caller_destinations=targets,
                  original_sites=len(sites),physical_stages=len(rows),ordered_stores=sum(len(row['stores']) for row in rows),
                  actual_original_provider_returns=providers,provider_results_supplied=False,original_instructions_patched=False,
                  production_binding_qualified=False,compilers=results,address_undefined_sanitizers=args.sanitizers,
                  source_sha256=pins,commands=commands,owned_scratch=str(scratch),retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True,exist_ok=True)
    args.report.write_text(json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    main()
