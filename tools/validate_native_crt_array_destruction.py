#!/usr/bin/env python3
"""Compare CRT reverse array destruction and interrupted cleanup on i386."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from copy import deepcopy
from hashlib import sha256
import json
import os
from pathlib import Path
import random
import re
import subprocess

from native_frame_misc_replacements import body, digest
from oracle_smg_firing_1_1 import ROOT, Xbe, _Code, _trace
from specialize_native_operands import specialize
from validate_native_crt_bounded_string import DRIVER
from validate_native_crt_bounded_utf16 import compare, hardware_with_input_controls, replace_once, word
from validate_native_crt_descriptor_mode import PROFILES, RETURN, fixture, sha
from validate_native_crt_variadic_formatter import tracer_diagnostics


HEADER = ROOT/"src/physics/runtime/native_crt_array_destruction.hpp"
PROVIDER = ROOT/"src/rendering/renderer/source_scene_device_constructor_tu15_generated.cpp"
PARENT, ENTRY, FINISH, CLEANUP = 0x2EEFF0, 0x32CE01, 0x32CE49, 0x32CDA3
OBJECT, GUARD = 0x61320000,0x61501000
BODY_PINS = {
    "32ce01": ("c2a42f7a66df2ef7ed0c0489e5f3e8dbf06ade7e6f3c8befeafc19ba62d91fc3",
                "a3507d7e113e157d00ff7ccccce07608b75c5e89824f3654a8277236641c9590"),
    "32ce49": ("2d9eae54da672d3026701a3b1114e519b099d61f1668757e9aa20be1884bcc05",
                "c725278e9cff11abec5874a881ab1973aabbef1e5a876215ef9cb30dda300c97"),
}
LISTINGS = {
    "tu15": ("a70aecdeaca0b5fe16e8d150df842254b19ece5b05b791a78a991ef92bc78e7a",
             "5cb8d4d22f750f0941659c9107317399411da39245785fe8c6eb1fa430a7b897",
             "0c34d90c201bfdd3aa1ee225308b6e701448ef92cb801d9545977f6f725b7b4f"),
    "mappack11": ("88368bb413393d6b05703e045e9a0b7835a12374ec139b469ffd507b3766ef4d",
                 "0586b9e8778ed21d79ff1c5857f66c380f70a973597165754c6c737f8a26fa0c",
                 "7c4cf111adbbc0df67112089c6885fabb60b8c9d0cd4ca4eeb0d189671be4e57"),
}
DESTRUCTORS = {"tu15":0x2E15C0,"mappack11":0x313620}
REMAINING_LISTINGS = {
    "tu15": "0db7a1e9689d079bbc42d38da2f6c85e6a6441fb294946c19d5941fad50993dd",
    "mappack11": "bcbcd345e02e45189ef3c6b4971ca11b0d1a9fe5a89cbff3ee23d221fa7c489b",
}
FORWARD, FORWARD_FINISH = 0x32CE61, 0x32CEAB
CONSTRUCTORS = {"tu15": 0x2EB830, "mappack11": 0x2E7D80}
FORWARD_LISTINGS = {
    "tu15": ("b78f5580d376a26d2aae28fcd3aa57141fb52d95b8e4c8fdb18064f26a6fb03c",
             "87a7d912ce9d22ea393ca4812290702e9653f50ba5cb7130424b0737b48253a2",
             "638c44a5b3926306616ebe21a84e5788f9872c57b86eeabfd40e871e45425138"),
    "mappack11": ("facc261040fa5ac6fe7afc12b7a4969c135e22de61547177cc7aab9b13df5f4f",
                  "e20f48d9dc7f474ff0c8482466fe7a4cada502279c0ff63b1bc07ae393f49b7a",
                  "ad99534444fd6072fd9b46e069519d1e0671cefcba9cfc7cbea5bf05714231cb"),
}


def source_routes():
    raw = PROVIDER.read_text()
    prepared,_ = specialize(raw)
    for index, text in enumerate((raw,prepared)):
        for entry, pins in BODY_PINS.items():
            assert digest(body(text,entry,complete_cfg=True))==pins[index]
            assert text.count(f"case 0x{entry}u:run_{entry}(s);break;")==1
            target = f"0x{entry}u" if index else f"selected(0x{entry}u,s.image)"
            assert text.count(f"if(target=={target}){{run_{entry}(s);return;}}")==1
        assert "run_32ce01(s);" in body(text,f"{PARENT:x}",complete_cfg=True)[0]
        assert "run_32ce49(s);" in body(text,"32ce01",complete_cfg=True)[0]
    return dict(canonical_sha256=sha(PROVIDER),prepared_sha256=sha256(prepared.encode()).hexdigest(),
                bodies=BODY_PINS)


def cases(profile, destructor, image):
    delta=profile[2]
    rows=[]

    def add(start, count, *, step=12, complete=1, root=ENTRY, stop=RETURN):
        index=len(rows)
        row=fixture(profile,index,0,0,True)
        stack=row["entry_abi"]["gp"][4]
        fs=row["entry_abi"]["fs_base"]
        rng=random.Random(ENTRY+index)
        words=lambda *values: b"".join(map(word,values))
        stack_bytes = rng.randbytes(0x100) + words(RETURN,start,step,count,destructor) + bytes(0x100)
        banks=[(stack-0x100,stack_bytes),(fs,words(0xffffffff)),
               (OBJECT,words(*([-1]*32))),
               (0x41BCE8 if delta else 0x41F758,image.read(0x41BCE8 if delta else 0x41F758,16))]
        if root==FINISH:
            bp=stack+0x80
            row["entry_abi"]["gp"][5]=bp
            frame = bytearray(stack_bytes)
            frame[0x164:0x168]=word(complete)
            frame[0x188:0x198]=words(start,step,count,destructor)
            banks[0]=(stack-0x100,frame)
        row.update(entry=root-delta,exit_entry=stop,
                   initial_banks=[dict(address=p,hex=b.hex()) for p,b in banks])
        rows.append(row)
        return row

    for count in (0,1,2,3,5,-1):
        for step, start in ((12,OBJECT),(16,OBJECT+3),(0,OBJECT+1),(-12,OBJECT+76)):
            add(start,count,step=step)
    for completion in (-1,1,0x100,0x80000000):
        add(OBJECT,3,complete=completion,root=FINISH)
    for count in (0,1,3,-1):
        add(OBJECT+36,count,complete=0,root=FINISH,stop=CLEANUP-delta)
    normal=len(rows)
    row=add(OBJECT,3)
    row["mutation"]=dict(site=0x32CE29-delta,skip=1,gp=[],words=[
        [row["entry_abi"]["gp"][4]+4,OBJECT+4]])
    row=add(OBJECT,1,root=FINISH,complete=1,stop=CLEANUP-delta)
    row["mutation"]=dict(site=0x32CE49-delta,gp=[],words=[[row["entry_abi"]["gp"][5]-0x1c,0]])
    for root, site, width, write, gp, complete in (
        (ENTRY,0x32CE01,4,True,[[4,GUARD+4]],1),
        (ENTRY,0x32CE08,4,True,[[4,GUARD+4]],1),
        (ENTRY,0x32CE2C,4,False,[[5,GUARD-0x14]],1),
        (FINISH,0x32CE49,4,False,[[5,GUARD+0x1c]],0),
        (FINISH,0x32CE4F,4,False,[[5,GUARD-0x14]],0),
        (FINISH,0x32CE58,4,True,[[4,GUARD+4]],0),
        (FINISH,0x32CE5B,4,True,[[4,GUARD+4]],0),
    ):
        row=add(OBJECT,3,root=root,complete=complete,stop=site-delta)
        row.update(mutation=dict(site=site-delta,gp=gp),
                   fault=dict(instruction=site-delta,address=GUARD,width=width,write=write))
    return rows,normal


def physical(label, directory, execute):
    profile=PROFILES[label]
    path,pin,delta=profile[:3]
    assert sha(path)==pin
    image=Xbe(path)
    code=_Code(image,".text")
    destructor=DESTRUCTORS[label]
    roots=(ENTRY-delta,FINISH-delta,destructor)
    owners=(roots[0],roots[1],roots[2],0x32A6E4-delta,0x32A71F-delta)
    sets={at:_trace(code,at,{at}).code for at in owners}
    original_parent = 0x2EB5D4 if delta else 0x2EF084
    assert code.at(original_parent).operands[0].imm==roots[0]
    assert code.at(original_parent-18).operands[0].imm==destructor
    for address, count, pin_listing in zip(roots,(20,8,16),LISTINGS[label],strict=True):
        listing="".join(f"{p:08x} {code.at(p).bytes.hex()} {code.at(p).mnemonic} {code.at(p).op_str}\n"
                        for p in sorted(sets[address]))
        assert len(sets[address])==count and sha256(listing.encode()).hexdigest()==pin_listing
    sites=set().union(*sets.values())
    paired=dict(address_map={},entries={f"{p:x}":p for p in roots[:2]},
                instruction_map={f"{p:x}":p for p in sites})
    rows, normal=cases(profile,destructor,image)
    image_name="1.1" if delta else "1.5"
    observed=execute(dict(image=image_name,cases=rows),paired,directory/"returns")
    result={}
    repeated=0
    for row, case in zip(rows[:normal],observed["cases"][:normal],strict=True):
        if row["entry"]==roots[0] and case["instructions"].count(destructor)==3:
            repeated+=1
        for site in case["instructions"]:
            if site in sets[row["entry"]] and site not in result:
                result[site]=dict(row,id=len(rows)+len(result),exit_entry=site)
    assert result.keys()==set(sets[roots[0]])|set(sets[roots[1]])
    assert repeated>=4
    stopped=execute(dict(image=image_name,cases=list(result.values())),paired,directory/"prefixes")
    requests=directory/"requests.json"
    requests.write_text(json.dumps([*rows,*result.values()],separators=(",",":")))
    return requests, observed["cases"]+stopped["cases"], dict(
        root_entry=f"{roots[0]:x}",cleanup_entry=f"{roots[1]:x}",routed_destructor=f"{destructor:x}",
        original_wrapper_sites=[20,8], destructive_child_sites=16, outer_cleanup_child_entry=f"{CLEANUP-delta:x}",
        completed_cases=28, actual_cleanup_boundaries=4, live_mutations=2, genuine_faults=7,
        interrupted_wrapper_prefixes=len(result), actual_three_destructor_cases=repeated,
        original_instruction_patches=observed["original_instruction_patches"])


def canonical_cases(rows, corpus, canonical):
    # Remap observations only. The executable image still owns stack values,
    # live children, scope data, registers, and memory contents.
    for row, captured in zip(deepcopy(rows), deepcopy(corpus), strict=True):
        row["id"] = captured["id"] = len(rows)
        row["canonical_observations"] = True
        row["exit_entry"] = canonical(row["exit_entry"])
        captured["exit_entry"] = canonical(captured["exit_entry"])
        if "mutation" in row:
            row["mutation"]["site"] = canonical(row["mutation"]["site"])
        if "fault" in row:
            row["fault"]["instruction"] = canonical(row["fault"]["instruction"])
            captured["observed_read_fault"]["instruction"] = row["fault"]["instruction"]
        captured["instructions"] = [canonical(site) for site in captured["instructions"]]
        for write in captured["writes"]:
            write["instruction"] = canonical(write["instruction"])
        rows.append(row)
        corpus.append(captured)


def remaining_physical(label, directory, execute):
    profile = PROFILES[label]
    path, pin, delta = profile[:3]
    assert sha(path) == pin
    image = Xbe(path)
    code = _Code(image, ".text")
    root = CLEANUP - delta
    destructor = DESTRUCTORS[label]
    sites = _trace(code, root, {root}).code
    listing = "".join(f"{p:08x} {code.at(p).bytes.hex()} {code.at(p).mnemonic} {code.at(p).op_str}\n"
                      for p in sorted(sites))
    scope = 0x41BCD8 if delta else 0x41F748
    scope_row = image.read(scope, 12)
    assert len(sites) == 14 and sha256(listing.encode()).hexdigest() == REMAINING_LISTINGS[label]
    assert scope_row == word(-1) + word(0x32CDD2-delta) + word(0x32CDF6-delta)
    assert code.at(0x32CE5B-delta).operands[0].imm == root
    assert code.at(0x32CEBD-delta).operands[0].imm == root
    traced = set(sites)
    frames = set()
    for callee in (destructor, 0x32A6E4-delta, 0x32A71F-delta):
        child = _trace(code, callee, {callee}).code
        traced.update(child)
        if callee != destructor:
            frames.update(child)
    selected = dict(address_map={}, entries={f"{root:x}":root}, instruction_map={f"{p:x}":p for p in traced})
    rows = []

    def add(pointer, width, count):
        index = len(rows)
        row = fixture(profile, index, 0, 0, True)
        stack = row["entry_abi"]["gp"][4]
        fs = row["entry_abi"]["fs_base"]
        payload = b"".join(map(word, (RETURN, pointer, width, count, destructor)))
        banks = [(stack-0x100,random.Random(root+index).randbytes(0x100)+payload+bytes(0x100)),
                 (fs,word(-1)), (OBJECT-64,word(-1)*64), (scope,scope_row)]
        row.update(entry=root,exit_entry=RETURN,initial_banks=[dict(address=p,hex=b.hex()) for p,b in banks])
        rows.append(row)
        return row

    for count in (0,1,2,3,7,-1,-0x7fffffff):
        for width, pointer in ((12,OBJECT+92),(16,OBJECT+113),(0,OBJECT+1),(-12,OBJECT+12)):
            add(pointer,width,count)
    normal = len(rows)
    for site, offset, value in ((0x32CDB3,12,1),(0x32CDB8,4,OBJECT+25),(0x32CDBB,8,20)):
        row = add(OBJECT+40, 12, 3)
        stack = row["entry_abi"]["gp"][4]
        row["mutation"] = dict(site=site-delta, skip=1, gp=[], words=[[stack+offset,value]])
    for site, register, value, write in (
        (0x32CDA3,4,GUARD+4,True),(0x32CDA5,4,GUARD+4,True),(0x32CDAA,4,GUARD+4,True),
        (0x32CDB8,5,GUARD-8,False),(0x32CDBB,5,GUARD-12,False),
        (0x32CDBE,5,GUARD-8,True),(0x32CDC1,5,GUARD-20,False),
        (0x32CDC1,4,GUARD+4,True),(0x32CDCA,4,GUARD+4,True),
        (0x32CDCF,4,GUARD,False),
    ):
        row = add(OBJECT+40,12,3)
        row.update(exit_entry=site-delta, mutation=dict(site=site-delta,gp=[[register,value]]),
                   fault=dict(instruction=site-delta,address=GUARD,width=4,write=write))
    image_name = "1.1" if delta else "1.5"
    returned = execute(dict(image=image_name,cases=rows),selected,directory/"returns")
    repeated = [row["instructions"].count(destructor) for row in returned["cases"][:normal]]
    assert repeated == [count for count in (0,1,2,3,7,0,0) for _ in range(4)]
    prefixes = {}
    for captured in returned["cases"][:normal]:
        for site in captured["instructions"]:
            if site in sites and site not in prefixes:
                prefixes[site] = dict(rows[captured["id"]],id=len(rows)+len(prefixes),exit_entry=site)
    assert prefixes.keys() == set(sites)
    stopped = execute(dict(image=image_name,cases=list(prefixes.values())),selected,directory/"prefixes")
    rows += list(prefixes.values())
    corpus = returned["cases"]+stopped["cases"]
    if not delta:
        canonical_cases(rows, corpus, lambda site: site-0x3B70 if site in sites or site in frames else site)

    requests = directory/"requests.json"
    requests.write_text(json.dumps(rows,separators=(",", ":")))
    return requests, corpus, dict(
        image_sha256=pin, entry=f"{root:x}", listing_sha256=REMAINING_LISTINGS[label],
        scope_address=f"{scope:x}", scope_row=scope_row.hex(), original_sites=len(sites),
        routed_destructor=f"{destructor:x}", returns=normal, interrupted_prefixes=len(prefixes),
        live_mutations=3, genuine_faults=10, canonical_observation_cases=0 if delta else len(rows)//2,
        original_instruction_patches=returned["original_instruction_patches"])


def forward_physical(label, directory, execute):
    profile = PROFILES[label]
    path, pin, delta = profile[:3]
    assert sha(path) == pin
    xbe = Xbe(path)
    code = _Code(xbe, ".text")
    forward, finish, reverse = (entry-delta for entry in (FORWARD,FORWARD_FINISH,CLEANUP))
    constructor, destructor = CONSTRUCTORS[label], DESTRUCTORS[label]
    scopes = (0x41BCF8,0x41BCD8) if delta else (0x41F768,0x41F748)
    forward_scope = xbe.read(scopes[0],12)
    assert forward_scope == word(-1)+word(0)+word(finish)
    call = 0x2E82BF if delta else 0x2EBD6F
    for site,target in ((call,forward),(call-0x12,constructor),(call-0x17,destructor),
                        (0x32CE9E-delta,finish),(0x32CEBD-delta,reverse)):
        assert code.at(site).operands[0].imm == target
    sets = {}
    for at in (forward,finish,reverse,constructor,destructor,0x32A6E4-delta,0x32A71F-delta):
        sets[at] = _trace(code,at,{at}).code
    for at,count,digest_pin in zip((forward,finish,constructor),(22,8,5),FORWARD_LISTINGS[label],strict=True):
        listing = "".join(f"{p:08x} {code.at(p).bytes.hex()} {code.at(p).mnemonic} {code.at(p).op_str}\n"
                          for p in sorted(sets[at]))
        assert len(sets[at]) == count and sha256(listing.encode()).hexdigest() == digest_pin
    selection = dict(address_map={},entries={f"{p:x}":p for p in (forward,finish)},
                     instruction_map={f"{p:x}":p for p in set().union(*sets.values())})
    rows=[]

    def add(pointer, width, count, *, root=forward, complete=0):
        index=len(rows)
        row=fixture(profile,index,0,0,True)
        registers=row["entry_abi"]["gp"]
        stack=registers[4]
        fs=row["entry_abi"]["fs_base"]
        args=b"".join(map(word,(pointer,width,count,constructor,destructor)))
        payload=bytearray(random.Random(root+index).randbytes(0x100)+word(RETURN)+args+bytes(0x100))
        if root == finish:
            registers[5]=stack+0x80
            frame=0x180
            payload[frame-0x20:frame-0x1c]=word(complete)
            payload[frame-0x1c:frame-0x18]=word(count)
            payload[frame+8:frame+28]=args
        banks=[(stack-0x100,payload),(fs,word(-1)),(OBJECT-0x80,word(-1)*96),
               *((scope,xbe.read(scope,12)) for scope in scopes)]
        row.update(entry=root,exit_entry=RETURN,initial_banks=[dict(address=at,hex=value.hex()) for at,value in banks])
        rows.append(row)
        return row

    for count in (0,1,2,3,6,-1,-0x80000000):
        for start,width in ((OBJECT,12),(OBJECT+2,7),(OBJECT+21,0),(OBJECT+64,-8)):
            add(start,width,count)
    constructor_cases=len(rows)
    for count in (0,1,3,6):
        add(OBJECT+count*12,12,count,root=finish)
    for complete in (1,-1,0x80000000):
        add(OBJECT+24,12,2,root=finish,complete=complete)
    normal=len(rows)
    # The live observer can change a loaded iterator, the saved constructor
    # index or stride, and whether the final cleanup must run.
    for site, offset, value, skip in ((0x32CE80,4,OBJECT+39,1),(0x32CE88,8,20,0),
                                     (0x32CE78,-0x20,3,1),(0x32CEAB,-0x24,0,0)):
        row=add(OBJECT,12,3)
        stack=row["entry_abi"]["gp"][4]
        row["mutation"]=dict(site=site-delta,skip=skip,gp=[],words=[[stack+offset,value]])
    after_mutations=len(rows)
    for root,site,reg,value,write in (
        (forward,0x32CE61,4,GUARD+4,True),(forward,0x32CE63,4,GUARD+4,True),
        (forward,0x32CE68,4,GUARD+4,True),(forward,0x32CE6F,5,GUARD+0x20,True),
        (forward,0x32CE7B,5,GUARD-0x10,False),(forward,0x32CE80,5,GUARD-8,False),
        (forward,0x32CE85,5,GUARD-0x14,False),(forward,0x32CE85,4,GUARD+4,True),
        (forward,0x32CE88,5,GUARD-0xc,False),(forward,0x32CE8B,5,GUARD-8,True),
        (forward,0x32CE9E,4,GUARD+4,True),(forward,0x32CEA8,4,GUARD,False),
        (finish,0x32CEAB,5,GUARD+0x20,False),(finish,0x32CEB1,5,GUARD-0x18,False),
        (finish,0x32CEBA,4,GUARD+4,True),(finish,0x32CEBD,4,GUARD+4,True),
    ):
        row=add(OBJECT+36,12,3,root=root)
        row.update(exit_entry=site-delta,mutation=dict(site=site-delta,gp=[[reg,value]]),
                   fault=dict(instruction=site-delta,address=GUARD,width=4,write=write))

    version="1.1" if delta else "1.5"
    original=execute(dict(image=version,cases=rows),selection,directory/"returns")
    constructors=[trace["instructions"].count(constructor) for trace in original["cases"][:constructor_cases]]
    assert constructors == [count for count in (0,1,2,3,6,0,0) for _ in range(4)]
    verified_reverse=[trace["instructions"].count(destructor) for trace in original["cases"][constructor_cases:normal]]
    assert verified_reverse == [0,1,3,6,0,0,0]
    prefixes={}
    wrapper_sites=set(sets[forward])|set(sets[finish])
    for captured in original["cases"][:normal]:
        for site in captured["instructions"]:
            if site in wrapper_sites and site not in prefixes:
                prefixes[site]=dict(rows[captured["id"]],id=len(rows)+len(prefixes),exit_entry=site)
    assert prefixes.keys() == wrapper_sites
    stopped=execute(dict(image=version,cases=list(prefixes.values())),selection,directory/"prefixes")
    faults=len(rows)-after_mutations
    rows += list(prefixes.values())
    corpus=original["cases"]+stopped["cases"]
    if not delta:
        crt_sites=set().union(*(sites for at,sites in sets.items() if at not in (constructor,destructor)))
        constructor_sites=sets[constructor]
        canonical_cases(rows,corpus,lambda site: site-0x3B70 if site in crt_sites else
                        site-0x3AB0 if site in constructor_sites else site)
    requests=directory/"requests.json"
    requests.write_text(json.dumps(rows,separators=(",", ":")))
    return requests,corpus,dict(
        image_sha256=pin,wrapper_listings=FORWARD_LISTINGS[label],scope_address=f"{scopes[0]:x}",scope_row=forward_scope.hex(),
        parent_call=f"{call:x}",constructor=f"{constructor:x}",destructor=f"{destructor:x}",
        wrapper_entries=[f"{forward:x}",f"{finish:x}"],wrapper_sites=[22,8],returns=normal,
        reverse_counts=verified_reverse,live_mutations=after_mutations-normal,genuine_faults=faults,
        interrupted_prefixes=len(prefixes),canonical_observation_cases=0 if delta else len(rows)//2,
        original_instruction_patches=original["original_instruction_patches"])


def driver_path(scratch, *, remaining=False, forward=False):
    driver=replace_once(DRIVER.read_text(),'#include "native_tu15_frame_misc_harness.hpp"', '''
#include "native_tu15_frame_misc_harness.hpp"
#include "halo2/detail/native_process_startup.hpp"
#include "physics/runtime/native_crt_array_destruction.hpp"''')
    # Its store observer reads the old bytes before publishing a write, so
    # admit that checked preimage fault at the same source PC.
    driver=replace_once(driver,'memory.write_only_fault = row.value("write_only_fault", false);',
                         'memory.write_only_fault = false;')
    implementation='''
        using namespace native_crt_array_destruction;
        constexpr auto pc = native_crt_image::Addresses<Image>::crt;
        constexpr auto delta = 0x32ce01u - pc(0x32ce01u);
        constexpr auto frame_offset = 0x3b70u - delta;
        const auto routed = [&](WorldState& child, std::uint32_t target, std::uint32_t site) {
            if (target == pc(0x32a6e4u)) {
                native_process_startup::enter_exception_frame<frame_offset>(
                    child, [](auto p) { return p + frame_offset; });
                return;
            }
            if (target == pc(0x32a71fu)) {
                native_process_startup::leave_exception_frame<frame_offset>(child);
                return;
            }
            if (target == pc(0x32cda3u) && target == stop && site == pc(0x32ce5bu))
                throw Interrupted{};
            constexpr auto destructor = native_crt_image::Addresses<Image>::data(0x2e15c0u, 0x313620u);
            if (target != destructor || site != pc(0x32ce2cu))
                throw std::runtime_error("Unexpected CRT array destruction route");
            using namespace native_object_tick_detail::boundary;
            Port<WorldState,true,Literal> p{child,nullptr,nullptr,{}};
            p.at(destructor); p.gp[edx] = p.gp[ecx];
            p.at(destructor+2u); p.gp[eax] = physics_step_detail::r(memory,p.gp[edx]+8u);
            p.at(destructor+5u); p.flags.logic(p.gp[eax],4);
            p.at(destructor+7u);
            if (!p.flags.sf) throw std::runtime_error("Outside authenticated no-GPU destructor fixtures");
            p.ret(destructor+0x24u,0);
        };
        if (row.at("entry").get<std::uint32_t>() == pc(0x32ce01u))
            destroy<Literal,Image>(state,routed,[&](WorldState& v) { finish<Literal,Image>(v,routed); });
        else
            finish<Literal,Image>(state,routed);
'''
    if remaining or forward:
        implementation = '''
        using namespace native_crt_array_destruction;
        using namespace native_object_tick_detail::boundary;
        constexpr auto pc = native_crt_image::Addresses<Image>::crt;
        constexpr auto adjustment = pc(0x32a6e4u) - 0x326b74u;
        const auto destroy = [&]<SourcePhysicsContactImage Observations>() {
            using Sites = native_crt_image::Addresses<Observations>;
            constexpr auto offset = Sites::crt(0x32a6e4u) - 0x326b74u;
            const auto enter = [](WorldState& child) {
                native_process_startup::enter_exception_frame<offset>(child, [](auto p) { return p + adjustment; });
            };
            const auto leave = [](WorldState& child) {
                native_process_startup::leave_exception_frame<offset>(child);
            };
            const auto route = [&](WorldState& child, std::uint32_t target, std::uint32_t site) {
                constexpr auto destructor = native_crt_image::Addresses<Image>::data(0x2e15c0u, 0x313620u);
                if (target != destructor || site != 0x329251u)
                    throw std::runtime_error("Remaining array destruction lost canonical required route");
                Port<WorldState,true,Literal> p{child,nullptr,nullptr,{}};
                p.at(destructor); p.gp[edx] = p.gp[ecx];
                p.at(destructor+2u); p.gp[eax] = physics_step_detail::r(memory,p.gp[edx]+8u);
                p.at(destructor+5u); p.flags.logic(p.gp[eax],4);
                p.at(destructor+7u);
                if (!p.flags.sf) throw std::runtime_error("Outside authenticated no-GPU destructor fixtures");
                p.ret(destructor+0x24u,0);
            };
            destroy_remaining<Image,Observations>(state,enter,leave,route);
        };
        if (row.value("canonical_observations",false))
            destroy.template operator()<SourcePhysicsContactImage::MapPack11>();
        else
            destroy.template operator()<Image>();
'''
    if forward:
        implementation=replace_once(implementation,'            destroy_remaining<Image,Observations>(state,enter,leave,route);','''
            const auto reverse = [&](WorldState& child) {
                destroy_remaining<Image,Observations>(child,enter,leave,route);
            };
            const auto finish = [&](WorldState& child) {
                finish_construction<Image,Observations>(child,reverse);
            };
            const auto constructor = [&](WorldState& child, std::uint32_t target, std::uint32_t site) {
                constexpr auto selected = native_crt_image::Addresses<Image>::data(0x2eb830u,0x2e7d80u);
                constexpr auto observed = Sites::data(0x2eb830u,0x2e7d80u);
                if (target != selected || site != 0x329315u ||
                        physics_step_detail::r(memory,child.gp[esp]) != pc(0x32ce88u))
                    throw std::runtime_error("Array construction changed its routed child ABI");
                Port<WorldState,true,Literal> p{child,nullptr,nullptr,{}};
                p.at(observed); p.gp[eax] = p.gp[ecx];
                const auto store = [&](std::uint32_t at, unsigned offset, std::uint32_t value) {
                    p.at(at);
                    physics_step_detail::w(memory,child.observe,at,p.gp[eax]+offset,4,value);
                };
                store(observed+2u,0,0);
                store(observed+8u,4,0);
                store(observed+15u,8,0x80000000u);
                p.ret(observed+22u,0);
            };
            if (row.at("entry").get<std::uint32_t>() == pc(0x32ce61u))
                construct<Image,Observations>(state,enter,leave,finish,constructor);
            else
                finish(state);
''')
    driver=replace_once(driver,"native_tu15_crt_string::copy_bounded_bytes<Literal, Image, Stores>(state);",implementation)
    path=scratch/"array_destruction_driver.cpp"
    path.write_text(driver)
    return path


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report",type=Path,required=True)
    parser.add_argument("--compiler",action="append")
    parser.add_argument("--sanitizers",action="store_true")
    scope=parser.add_mutually_exclusive_group()
    scope.add_argument("--remaining",action="store_true")
    scope.add_argument("--forward",action="store_true")
    args=parser.parse_args()
    scratch=Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    inputs=(HEADER,PROVIDER,DRIVER,Path(__file__),*(ROOT/p for p in (
        "src/physics/runtime/native_crt_stack_store.hpp","include/halo2/detail/native_process_startup.hpp",
        "tools/validate_native_crt_bounded_utf16.py","tools/sandbox_first_person_hardware_trace_tu15.cpp")))
    pins={str(p.relative_to(ROOT)):sha(p) for p in inputs}
    report=dict(passed=False,owned_scratch=str(scratch),retained_large_artifacts=[],inputs=pins,results=[])
    try:
        if not (args.remaining or args.forward):
            report["source_routes"]=source_routes()
        execute,report["generated_tracer_sha256"]=hardware_with_input_controls(scratch,customize=tracer_diagnostics)
        driver=driver_path(scratch,remaining=args.remaining,forward=args.forward)
        with ThreadPoolExecutor(2) as pool:
            prove=forward_physical if args.forward else remaining_physical if args.remaining else physical
            tasks={label:pool.submit(prove,label,scratch/label,execute) for label in PROFILES}
            data={label:task.result() for label,task in tasks.items()}
        report["original"]={label:contents[2] for label,contents in data.items()}
        for compiler in args.compiler or ["g++","clang++"]:
            binary=scratch/("array-destruction-"+Path(compiler).name)
            command=[compiler,"-std=c++20","-O2","-fno-fast-math","-Isrc","-Iinclude","-Itests",str(driver),"-o",str(binary)]
            if args.sanitizers:
                command+=["-fsanitize=address,undefined","-fno-sanitize-recover=all","-fno-omit-frame-pointer"]
            built=subprocess.run(command,capture_output=True,text=True,timeout=230)
            if built.returncode:
                raise ValueError(built.stderr[-6000:])
            report["results"].append(dict(compiler=compiler,command=command,
                profiles={label:compare(binary,label,*contents[:2]) for label,contents in data.items()}))
        assert all(sha(ROOT/path)==pin for path,pin in pins.items())
        report["passed"]=True
    except Exception as error:
        report["error"]=repr(error)
        raise
    finally:
        args.report.parent.mkdir(parents=True,exist_ok=True)
        args.report.write_text(json.dumps(report,indent=2,sort_keys=True)+"\n")
    return 0


if __name__=="__main__":
    raise SystemExit(main())
