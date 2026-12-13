#!/usr/bin/env python3
"""Check the native cache language query and original settings import boundary."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import random
import subprocess

from native_frame_misc_replacements import install_cache_language
from oracle_smg_firing_1_1 import ROOT, Xbe, _Code, _trace
from specialize_native_operands import specialize
from validate_native_crt_array_destruction import GUARD
from validate_native_crt_bounded_string import DRIVER
from validate_native_crt_bounded_utf16 import compare, hardware_with_input_controls, replace_once, word
from validate_native_crt_descriptor_mode import PROFILES, RETURN, fixture, sha
from validate_native_crt_variadic_formatter import tracer_diagnostics

SOURCE = ROOT/"src/assets/source_cache_startup_tu15_generated.cpp"
QUERY, THUNK, KERNEL = 0x33A4A6, 0x2E101C, 0x80000018
PROOF = {
    "tu15": (QUERY, THUNK, 0x41B6F0, "facbf5a9d64e4da953627c21999786d4143b665a1cf3d82637051e85424b3fde",
             "23e8b3d343af4ed3c19f803ec1f08537da7259e835808fe251ab06b211567a1e"),
    "mappack11": (0x33692A,0x2DD56C,0x417C50,"3acf8a16e582cf935ca7b3444ab2c0b49f8c349d0fb6fc5b9ba06fbaecbf1acb",
                  "1ebf82392c4c9736c2e308e9b551ced59467ae025c5a68fe44c75789ea4da57f"),
}


def tracer(source, script):
    source,script = tracer_diagnostics(source,script)
    source=replace_once(source,'   const auto it=instructions.find(std::uint32_t(r.rip));','''
   if(current==0x80000018u){
    // Original indirect tail JMP has already retired. Supply the explicit
    // host query result, checking all six stack words first.
    const auto sp=std::uint32_t(r.rsp), bp=std::uint32_t(r.rbp);
    const auto& reply=limits.at("language_reply");
    check(sp==bp-32u&&word(child,sp)==reply.at(0).get<unsigned>()&&word(child,sp+4)==7u&&
          word(child,sp+8)==bp-8u&&word(child,sp+12)==bp-4u&&word(child,sp+16)==4u&&
          word(child,sp+20)==0u,"Physical settings import frame differs");
    const auto value=reply[2];
    if(!value.is_null()) {put_word(child,bp-8u,4u);put_word(child,bp-4u,value.get<unsigned>());}
    r.rip=reply[0].get<unsigned>();r.rax=reply[1].get<unsigned>();r.rsp=sp+24u;
    request(PTRACE_SETREGS,child,nullptr,&r);continue;
   }
   const auto it=instructions.find(std::uint32_t(r.rip));''')
    script=replace_once(script,"for option in ('fault','mutation','before_repeat'):",
                        "for option in ('fault','mutation','before_repeat','language_reply'):")
    return source,script


def physical(label, directory, execute):
    profile=PROFILES[label]
    path,pin=profile[:2]
    assert sha(path)==pin
    xbe=Xbe(path)
    code=_Code(xbe,".text")
    entry,thunk,cell,*pins=PROOF[label]
    delta=QUERY-entry
    resume=0x33A4BE-delta
    assert code.at(0x33A4B9-delta).operands[0].imm==thunk
    assert code.at(thunk).operands[0].mem.disp==cell and xbe.read(cell,4)==word(KERNEL)
    starts={entry,thunk}
    sites=set()
    for root,count,digest in zip((entry,thunk),(24,1),pins,strict=True):
        traced=_trace(code,root,starts).code
        listing="".join(f"{pc:08x} {code.at(pc).bytes.hex()} {code.at(pc).mnemonic} {code.at(pc).op_str}\n"
                        for pc in sorted(traced))
        assert len(traced)==count and sha256(listing.encode()).hexdigest()==digest
        sites.update(traced)
    selection=dict(address_map={},entries={f"{root:x}":root for root in starts},
                   instruction_map={f"{pc:x}":pc for pc in sites})
    rows=[]

    def add(status, value, *, stop=RETURN, root=entry, routed_target=KERNEL):
        index=len(rows)
        row=fixture(profile,index,0,0,True)
        stack=row["entry_abi"]["gp"][4]
        banks=((stack-0x100,random.Random(root+index).randbytes(0x100)+word(RETURN)+bytes(0x100)),
               (cell,word(routed_target)))
        row.update(entry=root,exit_entry=stop,language_reply=(resume,status,value), routed_target=routed_target,
                   initial_banks=[dict(address=at,hex=data.hex()) for at,data in banks])
        rows.append(row)
        return row

    for status in (0,0x40000001,0x7fffffff):
        for value in (0,1,2,6,9,10,0x80000000,0xffffffff):
            add(status,value)
    for status in (0x80000000,0xc000009c,0xffffffff):
        add(status,None)
    add(0,None,stop=KERNEL)
    add(0,None,stop=KERNEL,root=thunk)
    add(0,None,stop=0x63600000,root=thunk,routed_target=0x63600000)
    normal=len(rows)
    row=add(0,1)
    row["mutation"]=dict(site=0x33A4BE-delta,gp=[[0,0xc000009c]])
    row=add(0,1)
    row["mutation"]=dict(site=0x33A4C2-delta,gp=[],words=[[row["entry_abi"]["gp"][4]-8,11]])
    row=add(0,None,stop=0x63600000)
    row.update(mutation=dict(site=thunk,gp=[],words=[[cell,0x63600000]]),routed_target=0x63600000)
    mutated=len(rows)
    for site, register, value, write in (
        (QUERY,4,GUARD+4,True),(0x33A4A9,4,GUARD+4,True),(0x33A4B2,4,GUARD+4,True),
        (0x33A4B9,4,GUARD+4,True),(0x33A4C2,5,GUARD+4,False),(0x33A4CD,5,GUARD,False),
        (0x33A4D1,5,GUARD,False),(0x33A4D2,4,GUARD,False),
    ):
        at=site-delta
        row=add(0,10 if site==0x33A4CD else 1,stop=at)
        row.update(mutation=dict(site=at,gp=[[register,value]]),
                   fault=dict(instruction=at,address=GUARD,width=4,write=write))
    version="1.1" if delta else "1.5"
    originals=execute(dict(image=version,cases=rows),selection,directory/"returns")
    interrupted={}
    for capture in originals["cases"][:normal]:
        for at in capture["instructions"]:
            if at not in interrupted:
                interrupted[at]=dict(rows[capture["id"]],id=len(rows)+len(interrupted),exit_entry=at)
    assert interrupted.keys()==sites
    prefixes=execute(dict(image=version,cases=list(interrupted.values())),selection,directory/"prefixes")
    faults=len(rows)-mutated
    rows+=list(interrupted.values())
    requests=directory/"requests.json"
    requests.write_text(json.dumps(rows,separators=(",", ":")))
    return requests,originals["cases"]+prefixes["cases"],dict(
        image_sha256=pin,entry=f"{entry:x}",thunk=f"{thunk:x}",iat_cell=f"{cell:x}",
        import_ordinal=24,import_word=f"{KERNEL:x}",listing_sha256=pins,stock_cases=normal,
        observer_mutations=mutated-normal,physical_faults=faults,original_prefixes=len(interrupted),
        original_instruction_patches=originals["original_instruction_patches"])


def driver(scratch, *, public=False):
    source=replace_once(DRIVER.read_text(),'#include "native_tu15_frame_misc_harness.hpp"','''
#include "native_tu15_frame_misc_harness.hpp"
#include "assets/native_tu15_xbox_get_language.hpp"
#include "assets/native_tu15_nv_setting_thunk.hpp"
#include "halo2/source_cache_startup_tu15.hpp"''')
    source=replace_once(source,'memory.write_only_fault = row.value("write_only_fault", false);',
                        'memory.write_only_fault = false;')
    implementation='''
        constexpr bool legacy = Image == SourcePhysicsContactImage::MapPack11;
        constexpr auto query_pc = legacy ? 0x33692au : 0x33a4a6u;
        constexpr auto thunk_pc = legacy ? 0x2dd56cu : 0x2e101cu;
        const auto route = [&](auto& mem, const SourcePhysicsContactRuntimeCall& call, auto& regs, const auto&) {
            if (call.instruction != thunk_pc || !call.tail || call.target != row.at("routed_target"))
                throw std::runtime_error("Settings import target or tail route changed");
            if (call.target == stop) throw Interrupted{};
            const auto& reply = row.at("language_reply");
            const auto sp = regs.gp[4], bp = regs.gp[5];
            const auto load = [&](unsigned offset) { return physics_step_detail::r(mem,sp+offset); };
            if (call.target!=0x80000018u || sp!=bp-32u || load(0)!=reply.at(0) || load(4)!=7u ||
                    load(8)!=bp-8u || load(12)!=bp-4u || load(16)!=4u || load(20)!=0u)
                throw std::runtime_error("Native settings import frame differs");
            if (!reply.at(2).is_null()) {
                memory.put(bp-8u,4);
                memory.put(bp-4u,reply.at(2).get<std::uint32_t>());
            }
            regs.gp[0]=reply.at(1).get<std::uint32_t>();
            regs.gp[4]+=24u;
        };
        services.required_owner=route;
        const auto entry=row.at("entry").get<std::uint32_t>();
'''
    if public:
        implementation+='''
        if (legacy || !mutation.is_null() || !fault.is_null()) throw std::runtime_error("Unexpected CacheStartup fixture");
        try {
            source_run_cache_startup_tu15(memory,entry,abi,*abi.floating_point,services,observe);
        } catch (...) {
            state.load(abi);
            throw;
        }
        state.load(abi);
'''
    else:
        implementation+='''
        const auto thunk = [](WorldState& child) {
            native_nv_setting_thunk_detail::run<Literal,Image>(child,
                [](WorldState& callee,std::uint32_t target,std::uint32_t site,bool tail) {
                    callee.required(site,target,tail);
                });
        };
        if (entry == query_pc) native_xbox_get_language_detail::run<Literal,Image>(state,thunk);
        else thunk(state);
'''
    source=replace_once(source,"native_tu15_crt_string::copy_bounded_bytes<Literal, Image, Stores>(state);",implementation)
    path=scratch/("public.cpp" if public else "language.cpp")
    path.write_text(source)
    return path


def compile_driver(command):
    p=subprocess.run(command,capture_output=True,text=True,timeout=220)
    if p.returncode:
        raise RuntimeError(p.stderr[-7500:])


def link_language_owner(scratch, alias, compiler, cases):
    source=scratch/"language-owner.cpp"
    source.write_text('''
#include "halo2/source_cache_startup_tu15.hpp"
#include "halo2/native_tu15_language.hpp"
#include "halo2/detail/physics_scalar_memory.hpp"
#include <iostream>
#include <nlohmann/json.hpp>
int main() {
    using namespace halo2;
    constexpr std::uint32_t stack=0x61200800u;
    nlohmann::json results=nlohmann::json::array();
    for (const auto& name: {"en","ja","de","fr","es","it","ko","zh","pt","nl"}) {
        SourceRuntimeMemory memory;
        mount_native_tu15_cache_startup_data(memory);
        memory.mount(stack-0x100u,std::vector<std::byte>(0x200),SourceRuntimeMemory::Access::ReadWrite,"language caller stack");
        physics_step_detail::w(memory,{},0,stack,4,0x63000000u);
        SourcePhysicsWorldRuntimeAbi abi{};
        abi.gp[4]=stack;
        abi.gp[5]=stack+0x50u;
        abi.eflags=0x202u;
        const auto value=native_tu15_platform_language(name);
        NativeTu15Language language(memory,{name,"",value});
        SourcePhysicsWorldRuntimeServices services;
        std::vector<std::uint32_t> instructions;
        services.instruction=[&](auto pc) { instructions.push_back(pc); };
        services.required_owner=[&](auto& bank,const auto& call,auto& child,const auto&) {
            if (!language.try_call(bank,call,child)) throw std::runtime_error("Missing native language import owner");
        };
        source_run_cache_startup_tu15(memory,0x33a4a6u,abi,{0x27f,0x1f80},services);
        if (abi.gp[0]!=value || abi.gp[4]!=stack+4u || abi.gp[5]!=stack+0x50u || language.queries()!=1 ||
                physics_step_detail::r(memory,stack-8u)!=value || physics_step_detail::r(memory,stack-12u)!=4u)
            throw std::runtime_error("Native language import lost its owned result or stack frame");
        results.push_back({{"language",name},{"value",value},{"instructions",instructions}});
    }
    std::cout<<results.dump()<<'\\n';
}
''')
    binary=scratch/(alias.stem+"-language-owner")
    sdl=subprocess.check_output(["pkg-config","--cflags","--libs","sdl2"],text=True).split()
    command=[compiler,"-std=c++20","-O2","-fno-fast-math","-Isrc","-Iinclude",str(source),str(alias),
             "src/assets/native_tu15_cache_startup_data.cpp","src/ui/native_tu15_language.cpp",
             "src/runtime/source_runtime_memory.cpp","src/runtime/source_runtime_snapshot_bytes.cpp",
             "src/assets/cache_file_snapshot.cpp",*sdl,"-o",str(binary)]
    compile_driver(command)
    rows=json.loads(subprocess.check_output([str(binary)],text=True,timeout=60))
    original={case["language_reply"][2]:case["instructions"] for case in cases
              if case["exit_entry"]==RETURN and case["language_reply"][0]==0x33A4BE and
              case["language_reply"][1]==0 and "mutation" not in case and case["language_reply"][2] is not None}
    assert sorted(r["value"] for r in rows)==list(range(10))
    assert all(r["instructions"]==original[1] for r in rows)
    return dict(command=command,native_preference_cases=len(rows),result_stream=rows)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report",type=Path,required=True)
    parser.add_argument("--compiler",action="append")
    parser.add_argument("--sanitizers",action="store_true")
    parser.add_argument("--public",action="store_true")
    args=parser.parse_args()
    scratch=Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    paths=(SOURCE,DRIVER,Path(__file__),ROOT/"tools/native_frame_misc_replacements.py",
           ROOT/"tools/specialize_native_operands.py",*(ROOT/"src/assets"/f"native_tu15_{name}.hpp" for name in
               ("xbox_get_language", "xbox_get_language_systems", "nv_setting_thunk", "nv_setting_thunk_systems")))
    if args.public:
        paths+=tuple(ROOT/path for path in ("src/ui/native_tu15_language.cpp","src/runtime/source_runtime_memory.cpp",
                     "src/runtime/source_runtime_snapshot_bytes.cpp","src/assets/cache_file_snapshot.cpp",
                     "src/assets/native_tu15_cache_startup_data.cpp"))
    hashes={str(path.relative_to(ROOT)):sha(path) for path in paths}
    report=dict(passed=False,inputs=hashes,owned_scratch=str(scratch),retained_large_artifacts=[],results=[],
                scope="Both physical i386 caller/thunk pairs, with a declared platform service response at ordinal 24.")
    try:
        execute,report["tracer_sha256"]=hardware_with_input_controls(scratch,customize=tracer)
        with ThreadPoolExecutor(2) as pool:
            labels=("tu15",) if args.public else PROFILES
            jobs={label:pool.submit(physical,label,scratch/label,execute) for label in labels}
            proof={label:job.result() for label,job in jobs.items()}
        report["original"]={label:values[2] for label,values in proof.items()}
        source=driver(scratch,public=args.public)
        base=["-std=c++20","-O2","-fno-fast-math","-ffp-contract=off","-frounding-math","-Isrc","-Iinclude","-Itests",str(source)]
        if args.public:
            raw=SOURCE.read_text()
            requests,cases,_=proof["tu15"]
            rows=[(row,expected) for row,expected in zip(json.loads(requests.read_text()),cases,strict=True)
                  if not {"fault","mutation"}&row.keys()]
            requests=scratch/"public-requests.json"
            requests.write_text(json.dumps([row for row,_ in rows]))
            for mode in ("raw","selected"):
                literal=mode=="selected"
                prepared=specialize(raw)[0] if literal else raw
                bound,_=install_cache_language(raw,prepared,literal=literal)
                alias=scratch/(mode+"-cache.cpp")
                alias.write_text(bound)
                binary=scratch/(mode+"-public")
                command=[(args.compiler or ["g++"])[0],*base,str(alias),"-o",str(binary)]
                compile_driver(command)
                report["results"].append(dict(mode=mode,command=command,alias_sha256=sha(alias),
                    real_platform_owner=link_language_owner(scratch,alias,command[0],cases),
                    **compare(binary,"tu15",requests,[expected for _,expected in rows])))
        else:
            for compiler in args.compiler or ["g++","clang++"]:
                binary=scratch/Path(compiler).name
                command=[compiler,*base,"-o",str(binary)]
                if args.sanitizers:
                    command+=["-fsanitize=address,undefined","-fno-sanitize-recover=all","-fno-omit-frame-pointer"]
                compile_driver(command)
                report["results"].append(dict(compiler=compiler,command=command,
                    profiles={label:compare(binary,label,*values[:2]) for label,values in proof.items()}))
        assert all(sha(ROOT/path)==value for path,value in hashes.items())
        report["passed"]=True
    except Exception as error:
        report["error"]=str(error)
        raise
    finally:
        args.report.parent.mkdir(parents=True,exist_ok=True)
        args.report.write_text(json.dumps(report,indent=2,sort_keys=True)+"\n")
    return 0


if __name__=="__main__":
    raise SystemExit(main())
