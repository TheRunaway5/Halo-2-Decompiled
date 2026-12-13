#!/usr/bin/env python3
"""Compare the CRT throwing allocator's real i386 control and caller frames."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import random
import subprocess

from oracle_smg_firing_1_1 import ROOT, Xbe, _Code, _trace
from validate_native_crt_array_destruction import GUARD, canonical_cases
from validate_native_crt_bounded_string import DRIVER
from validate_native_crt_bounded_utf16 import compare, hardware_with_input_controls, replace_once, word
from validate_native_crt_descriptor_mode import PROFILES, RETURN, fixture, sha
from validate_native_crt_variadic_formatter import tracer_diagnostics


ENTRY, FAILURE = 0x32A3BB, 0x32A41E
CALLBACK, ALLOCATION = 0x32CF28, 0x32CF16
GET_HEAP, HEAP = 0x2DB419, 0x2DE70E
HEADER = ROOT/"src/physics/runtime/native_crt_allocate_or_throw.hpp"
NATIVE = ROOT/"include/halo2/detail/native_crt_allocation.hpp"
PINS = {
    "tu15": ("2d4c8741cfcc88d4be365de2a2e96afe927a8f45c30aba1040b9524f0a05b8f5",
             "b6c2b367ff5ca5449ec8e2c32ed76dec076cfdb4f24b9ff20aefe9361bb20e6e"),
    "mappack11": ("122b1810eb13267f7aaaef6830f866b3c12f304fa2c12f0bec41e8b98511c7a6",
                  "553a8613183363024fb944495f9408768cb2aa84748ab10fd0608fa2bf4cc0a3"),
}


def tracer(source, script):
    source, script = tracer_diagnostics(source, script)
    source = replace_once(source, 'bool read_fault_observed=false;', '''bool read_fault_observed=false;
  unsigned heap_calls=0;
  const auto heap=limits.at("heap").get<std::uint32_t>();
  const auto replies=limits.at("heap_returns");''')
    source = replace_once(source, '   const auto it=instructions.find(std::uint32_t(r.rip));', '''
   // The caller executed the real heap CALL. Supply only its declared platform
   // reply and stdcall cleanup. No original instruction bytes are replaced.
   if(current==heap){
    check(heap_calls<replies.size(),"Unexpected heap call");
    const auto& reply=replies.at(heap_calls++);
    check(word(child,r.rsp)==reply.at(0).get<unsigned>()&&word(child,r.rsp+4)==0x61206000u&&
          word(child,r.rsp+8)==0&&word(child,r.rsp+12)==reply.at(1).get<unsigned>(),"Physical heap ABI differs");
    r.rip=reply.at(0).get<unsigned>();r.rax=reply.at(2).get<unsigned>();r.rsp+=16u;
    request(PTRACE_SETREGS,child,nullptr,&r);continue;
   }
   const auto it=instructions.find(std::uint32_t(r.rip));''')
    source = replace_once(source, '  row["exit_entry"]=std::uint32_t(r.rip);', '''
  if(boundary == return_address && fault.is_null())check(heap_calls==replies.size(),"Missing heap call");
  row["exit_entry"]=std::uint32_t(r.rip);''')
    script = replace_once(script, "for option in ('fault','mutation','before_repeat'):",
                          "for option in ('fault','mutation','before_repeat','heap','heap_returns'):")
    return source, script


def physical(label, directory, execute):
    profile = PROFILES[label]
    path, pin, delta = profile[:3]
    assert sha(path) == pin
    xbe = Xbe(path)
    code = _Code(xbe, ".text")
    xapi_delta = 0x3AB0 if delta else 0
    entry, failure = ENTRY-delta, FAILURE-delta
    heap, getter = HEAP-xapi_delta, GET_HEAP-xapi_delta
    policy_cell, callback_cell, mode_cell, heap_cell = ((0x4883F8,0x4881FC,0x56B800,0x566F08) if delta else
                                                       (0x48D6F8,0x48D4FC,0x573720,0x56EE28))
    callees = {'allocate': ALLOCATION-delta, 'policy':0x32CEEA-delta,
               'attempt':0x32CEC3-delta, 'retry':CALLBACK-delta, 'getter':getter}
    assert tuple(code.at(site-delta).operands[0].imm for site in (0x32A3D3,0x32A3C3,0x32A3CD)) == (
        callees['allocate'],callees['retry'],failure)
    expected={entry:16,failure:26}
    owners = (entry,failure,*callees.values(),0x16AAF,0x16AB5)
    sets = {at:_trace(code,at,{at}).code for at in owners}
    for at, listing_pin in zip((entry,failure),PINS[label],strict=True):
        listing = "".join(f"{pc:08x} {code.at(pc).bytes.hex()} {code.at(pc).mnemonic} {code.at(pc).op_str}\n"
                          for pc in sorted(sets[at]))
        assert len(sets[at]) == expected[at] and sha256(listing.encode()).hexdigest() == listing_pin
    mapped = {at:at for at in set().union(*(sets[at] for at in owners if at != failure))}
    selection = dict(address_map={},entries={f"{entry:x}":entry},instruction_map={f"{a:x}":a for a in mapped})
    rows=[]

    def add(size, *, mode=1, policy=0, callback=0, replies=(), stop=RETURN):
        index=len(rows)
        row=fixture(profile,index,0,0,True)
        stack=row["entry_abi"]["gp"][4]
        payload=random.Random(entry+index).randbytes(0x100)+word(RETURN)+word(size)+bytes(0x80)
        banks=((stack-0x100,payload),(policy_cell,word(policy)),(callback_cell,word(callback)),
               (mode_cell,word(mode)),(heap_cell,word(0x61206000)))
        row.update(entry=entry,exit_entry=stop,heap=heap,heap_returns=[(0x32CEE9-delta,v,w) for v,w in replies],
                   initial_banks=[dict(address=a,hex=b.hex()) for a,b in banks])
        rows.append(row)
        return row

    for mode in (0,1):
        for size in (0,1,15,16,17,0x12345,0xFFFFFFE0):
            width=max(1,size)
            if not mode:
                width=(width+15)&0xFFFFFFF0
            add(size,mode=mode,replies=[(width,0x61323450)])
    add(9,callback=0x16AAF,replies=[(9,0),(9,0x613241A0)])
    add(11,callback=0x16AAF,replies=[(11,0),(11,0),(11,0x613241B0)])
    add(13,policy=1,callback=0x16AAF,replies=[(13,0),(13,0x613241C0)])
    add(13,policy=1,callback=0x16AB5,replies=[(13,0)],stop=failure)
    add(31,callback=0x16AB5,replies=[(31,0)],stop=failure)
    add(31,replies=[(31,0)],stop=failure)
    add(0xFFFFFFE1,stop=failure)
    add(0xFFFFFFFF,callback=0x16AB5,stop=failure)
    normal=len(rows)
    row=add(9,replies=[(44,0x61325300)])
    row["mutation"]=dict(site=0x32A3D2-delta,gp=[[6,44]])
    row=add(9,callback=0x16AAF,replies=[(9,0),(9,0x61325300)])
    row["mutation"]=dict(site=0x32A3C8-delta,gp=[[0,0xF0F0]])
    row=add(9,callback=0x16AAF,replies=[(9,0)],stop=failure)
    row["mutation"]=dict(site=0x32A3C8-delta,gp=[[0,0]])
    cases=len(rows)
    for site,new_sp,write,replies,callback in (
        (ENTRY,GUARD+4,True,(),0),(0x32A3BC,GUARD-8,False,(),0),
        (0x32A3D2,GUARD+4,True,(),0),(0x32A3D3,GUARD+4,True,(),0),
        (0x32A3C2,GUARD+4,True,((9,0),),0),(0x32A3C3,GUARD+4,True,((9,0),),0),
        (0x32A3CA,GUARD,False,((9,0),),0x16AAF),(0x32A3CD,GUARD+4,True,((9,0),),0),
        (0x32A3DA,GUARD,False,((9,0x61323450),),0),(0x32A3DE,GUARD,False,((9,0x61323450),),0),
    ):
        row=add(9,callback=callback,replies=replies,stop=site-delta)
        row.update(mutation=dict(site=site-delta,gp=[[4,new_sp]]),
                   fault=dict(instruction=site-delta,address=GUARD,width=4,write=write))

    version="1.1" if delta else "1.5"
    original=execute(dict(image=version,cases=rows),selection,directory/"returns")
    prefixes={}
    for capture in original["cases"][:normal]:
        for site in capture["instructions"]:
            if site in sets[entry] and site not in prefixes:
                prefixes[site]=dict(rows[capture["id"]],id=len(rows)+len(prefixes),exit_entry=site)
    assert prefixes.keys() == set(sets[entry])
    stopped=execute(dict(image=version,cases=list(prefixes.values())),selection,directory/"prefixes")
    faults=len(rows)-cases
    rows+=list(prefixes.values())
    corpus=original["cases"]+stopped["cases"]
    if not delta:
        mapped_offsets={at:0x3B70 for at in set().union(sets[entry],*(sets[p] for p in callees.values() if p!=getter))}
        mapped_offsets.update({at:0x3AB0 for at in sets[getter]})
        canonical_cases(rows,corpus,lambda at:at-mapped_offsets.get(at,0))
    requests=directory/"requests.json"
    requests.write_text(json.dumps(rows,separators=(",", ":")))
    return requests,corpus,dict(image_sha256=pin,original_sites=16,wrapper_listing=PINS[label][0],
        failure_owner=f"{failure:x}",failure_listing=PINS[label][1],failure_call_site="32685d",
        normal_and_throw_cases=normal,live_mutations=cases-normal,genuine_faults=faults,original_prefixes=len(prefixes),
        physical_heap_service=f"{heap:x}",heap_returns_declared=True,
        original_instruction_patches=original["original_instruction_patches"])


def driver(scratch):
    source=replace_once(DRIVER.read_text(),'#include "native_tu15_frame_misc_harness.hpp"', '''
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/runtime/native_crt_allocate_or_throw.hpp"''')
    source=replace_once(source,'memory.write_only_fault = row.value("write_only_fault", false);',
                        'memory.write_only_fault = false;')
    source=replace_once(source,'native_tu15_crt_string::copy_bounded_bytes<Literal, Image, Stores>(state);','''
        using namespace native_crt_allocation;
        using namespace native_object_tick_detail::boundary;
        using Address = native_crt_image::Addresses<Image>;
        const auto resolve = [](std::uint32_t addr) {
            constexpr bool tu15 = Image == SourcePhysicsContactImage::TitleUpdate15;
            switch (addr) {
            case 0x4883f8u: return Address::data(0x48d6f8u, addr);
            case 0x56b800u: return Address::data(0x573720u, addr);
            case 0x566f08u: return Address::data(0x56ee28u, addr);
            default: return addr + (tu15 ? 0x3b70u : 0u);
            }
        };
        std::size_t heap_calls=0;
        const auto run = [&]<std::uint32_t Offset>() {
            const auto callback = [](WorldState& callee,std::uint32_t method,std::uint32_t origin) {
                if (origin != 0x3293c5u || (method != 0x16aafu && method != 0x16ab5u))
                    throw std::runtime_error("Unexpected original retry callback");
                Port<WorldState,true,Literal> p{callee,nullptr,nullptr,{}};
                p.at(method);
                if (method == 0x16aafu) p.gp[eax]=1;
                else p.gp[eax]=p.flags.logic(0,4);
                p.ret(method+(method == 0x16aafu ? 5u : 2u),0);
            };
            const auto try_again = [&](WorldState& child) {
                retry<Offset>(child,Address::data(0x48d4fcu,0x4881fcu),resolve(0x3293c7u),callback);
            };
            const auto route = [&](WorldState& child,std::uint32_t target,std::uint32_t site) {
                if (target == resolve(0x3268aeu) && site == 0x32685du && target == stop &&
                    physics_step_detail::r(memory, child.gp[esp]) == resolve(0x326862u))
                    throw Interrupted{};
                if (target != resolve(0x3293b8u) || site != 0x326853u ||
                    physics_step_detail::r(memory, child.gp[esp]) != resolve(0x326858u))
                    throw std::runtime_error("Throwing allocator kept a different child route");
                try_again(child);
            };
            const auto allocate_policy = [&](WorldState& child) {
                const auto try_heap = [&](WorldState& request) {
                    const auto get_heap = [&](WorldState& v) {
                        if constexpr (Offset) process_heap<heap_getter_observation_offset>(v,resolve);
                        else process_heap<0>(v,resolve);
                    };
                    const auto heap = [&](WorldState& v) {
                        const auto& reply=row.at("heap_returns").at(heap_calls++);
                        const auto sp=v.gp[esp];
                        const auto load=[&](unsigned offset) { return physics_step_detail::r(memory,sp+offset); };
                        if (load(0) != reply.at(0) || load(4) != 0x61206000u || load(8) || load(12) != reply.at(1))
                            throw std::runtime_error("Native platform heap ABI differs");
                        v.gp[eax]=reply.at(2);
                        v.gp[esp]+=16u;
                    };
                    attempt<Offset>(request,resolve,get_heap,heap);
                };
                allocate<Offset>(child,resolve,[&](WorldState& v) {
                    allocate_with_retry<Offset>(v,resolve,try_heap,try_again);
                });
            };
            allocate_or_throw<Offset>(state,resolve,allocate_policy,route);
        };
        if constexpr (Image == SourcePhysicsContactImage::TitleUpdate15) {
            if (row.value("canonical_observations",false)) run.template operator()<0>();
            else run.template operator()<crt_observation_offset>();
        } else run.template operator()<0>();
        if (stop == 0x63000000u && heap_calls != row.at("heap_returns").size())
            throw std::runtime_error("Missing adapted heap response");
''')
    path=scratch/"throwing-allocation.cpp"
    path.write_text(source)
    return path


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report",type=Path,required=True)
    parser.add_argument("--compiler",action="append")
    parser.add_argument("--sanitizers",action="store_true")
    args=parser.parse_args()
    scratch=Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    paths=(HEADER,NATIVE,DRIVER,Path(__file__),ROOT/"tools/sandbox_first_person_hardware_trace_tu15.cpp",
           ROOT/"tools/validate_native_crt_bounded_utf16.py",ROOT/"src/physics/runtime/native_crt_stack_store.hpp",
           ROOT/"include/halo2/detail/native_process_startup.hpp")
    pins={str(path.relative_to(ROOT)):sha(path) for path in paths}
    receipt=dict(passed=False,owned_scratch=str(scratch),retained_large_artifacts=[],inputs=pins,results=[],
                 scope="Unchanged i386 wrapper, allocation and retry bodies and actual callback instruction bytes. "
                       "Declared platform heap replies are applied at the callee handoff. Failure stops at the real throw owner's entry.")
    try:
        execute,receipt["hardware_tracer_sha256"]=hardware_with_input_controls(scratch,customize=tracer)
        with ThreadPoolExecutor(2) as pool:
            jobs={label:pool.submit(physical,label,scratch/label,execute) for label in PROFILES}
            corpus={label:job.result() for label,job in jobs.items()}
        receipt["original"]={label:rows[2] for label,rows in corpus.items()}
        source=driver(scratch)
        for compiler in args.compiler or ["g++","clang++"]:
            binary=scratch/Path(compiler).name
            command=[compiler,"-std=c++20","-O2","-fno-fast-math","-Isrc","-Iinclude","-Itests",str(source),"-o",str(binary)]
            if args.sanitizers:
                command+=["-fsanitize=address,undefined","-fno-sanitize-recover=all","-fno-omit-frame-pointer"]
            run=subprocess.run(command,capture_output=True,text=True,timeout=230)
            if run.returncode:
                raise RuntimeError(run.stderr[-7000:])
            receipt["results"].append(dict(compiler=compiler,command=command,
                                            profiles={label:compare(binary,label,*rows[:2]) for label,rows in corpus.items()}))
        assert all(sha(ROOT/path)==pin for path,pin in pins.items())
        receipt["passed"]=True
    except Exception as error:
        receipt["error"]=str(error)
        raise
    finally:
        args.report.parent.mkdir(parents=True,exist_ok=True)
        args.report.write_text(json.dumps(receipt,indent=2,sort_keys=True)+"\n")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
