#!/usr/bin/env python3
"""Check the bounded UTF-16 copy and its real REP boundaries on i386."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import random
import subprocess
import types

import oracle_sandbox_first_person_hardware_tu15 as hardware
from oracle_smg_firing_1_1 import ROOT, Xbe, _Code, _trace
from validate_native_crt_descriptor_mode import PROFILES, fixture, sha
from validate_native_crt_formatter_output import DRIVER

HEADER = ROOT / "src/physics/runtime/native_tu15_crt_bounded_utf16.hpp"
STACK_STORE = ROOT / "src/physics/runtime/native_crt_stack_store.hpp"
ENTRY, RETURN = 0x32a8ed, 0x63000000
DATA, DESTINATION = 0x61400000, 0x61400060
COPIES = {
    "tu15": "1c8ca8930057b13ca3fe10a452d9ba8080d4c64e595e9d0b2d9675ac8f5f2495",
    "mappack11": "d2b96390c340615b3a7c05aec2376b8c9941667551ffce0ee5c568559f4ba68d",
}
FAULT_PAGE = 0x61501000
REPEATED_DWORD, REPEATED_WORD = 0x32a91e, 0x32a922
STORE, LOAD = 0x32a904, 0x32a901


def replace_once(text, old, new):
    if text.count(old) != 1:
        raise ValueError("The existing original execution harness changed")
    return text.replace(old,new,1)


def hardware_with_input_controls(scratch, *, customize=None):
    """Extend only the test tracer in owned scratch.

    Original XBE bytes and its machine-state capture bridge are unchanged.
    The tracer can now stop between repetitions, apply a register observer
    mutation, and admit a declared genuine read or write page fault.
    """
    tracer_path = ROOT / "tools/sandbox_first_person_hardware_trace_tu15.cpp"
    source = tracer_path.read_text()
    source = replace_once(source, 'const auto fault=limits.value("unmapped_read_fault",J{});', '''
  const auto fault=limits.value("fault",J{});
  const auto mutation=limits.value("mutation",J{});
  const auto before_repeat=limits.value("before_repeat",0u);
  unsigned hits=0, mutations=0;
  const auto replace_gp=[](user_regs_struct &state,unsigned index,unsigned value){
   switch(index){
    case 0:state.rax=value;break; case 1:state.rcx=value;break;
    case 2:state.rdx=value;break; case 3:state.rbx=value;break;
    case 4:state.rsp=value;break; case 5:state.rbp=value;break;
    case 6:state.rsi=value;break; case 7:state.rdi=value;break;
    default:throw std::runtime_error("Invalid observer register");
   }
  };''')
    # The shared tracer now counts boundary visits. These fixtures supply
    # their own zero-based before_repeat plus the declared operand fault.
    source = replace_once(source, '''  for(;;){
   const auto active_pc=std::uint32_t(r.rip);
   const bool pending_fault=!fault.is_null()&&!read_fault_observed&&active_pc==fault.at("instruction").get<std::uint32_t>();
   if(active_pc==boundary&&++boundary_occurrences==stop_occurrence&&!pending_fault)break;
   if(active_pc==return_address&&!pending_fault)break;
   const auto it=instructions.find''', '''  while(std::uint32_t(r.rip)!=return_address){
   const auto current=std::uint32_t(r.rip);
   if(fault.is_null()&&current==boundary&&hits++==before_repeat)break;
   if(!mutation.is_null() && current==mutation.at("site") && mutations++==mutation.value("skip",0u)){
    for(const auto &pair:mutation.at("gp"))replace_gp(r,pair.at(0),pair.at(1));
    for(const auto &cell:mutation.value("words",J::array()))
     put_word(child,cell.at(0).get<std::uint32_t>(),cell.at(1).get<std::uint32_t>());
    if(mutation.contains("direction"))r.eflags=(r.eflags&~0x400ull)|mutation.at("direction").get<unsigned>();
    request(PTRACE_SETREGS,child,nullptr,&r);
   }
   bool expected_operand=false;
   const auto declared=[&](std::uint32_t address,unsigned width,bool write){
    return !fault.is_null()&&current==fault.at("instruction")&&write==fault.at("write")&&
           width==fault.at("width")&&address<=fault.at("address").get<std::uint32_t>()&&
           fault.at("address").get<std::uint32_t>()-address<width;
   };
   const auto it=instructions.find''')
    source = replace_once(source, '''     if(!fault.is_null()&&i.canonical==fault.at("instruction").get<std::uint32_t>()&&p==4&&w.width==4){
      check(fault.at("address")==4&&fault.at("width")==4,"Unsupported declared read fault");
      check(retained.upper_bound(p)==retained.begin(),"Fault address is retained");
     }else require_retained(p,w.width,i.canonical);''', '''
     if(declared(p,w.width,false))expected_operand=true;
     else require_retained(p,w.width,i.canonical);''')
    source = replace_once(source, 'const auto p=location(w,r,fs_base);require_retained(p,w.width,i.canonical);for(unsigned off=0;', '''
     const auto p=location(w,r,fs_base);
     if(declared(p,w.width,true)){expected_operand=true;continue;}
     require_retained(p,w.width,i.canonical);for(unsigned off=0;''')
    source = replace_once(source, 'allow_read_fault=!fault.is_null()&&i.canonical==fault.at("instruction").get<std::uint32_t>();',
                          'allow_read_fault=expected_operand;')
    source = replace_once(source, '''    check(std::uint32_t(r.rip)==old&&reinterpret_cast<std::uintptr_t>(info.si_addr)==4&&info.si_code==SEGV_MAPERR,"Declared read did not raise its actual unmapped-page fault");
    row["read_fault"]=J{{"instruction",old},{"address",4},{"signal",SIGSEGV},{"code",info.si_code},{"instruction_retired",false}};
''', '''    const auto fault_address=fault.at("address").get<std::uint32_t>();
    check(std::uint32_t(r.rip)==old&&reinterpret_cast<std::uintptr_t>(info.si_addr)==fault_address&&
          info.si_code==SEGV_MAPERR,"Declared access did not cause an actual unmapped fault");
    r.eflags &= ~0x10000ull; // Linux presents RF on the delivered fault.
    row["read_fault"]=J{{"instruction",old},{"address",fault_address},{"width",fault.at("width")},
        {"write",fault.at("write")},{"instruction_retired",false}};
''')
    # If hardware just completed the last store, it moves EIP forward.
    # Publish the repository's terminal REP observation and keep EIP at
    # that logical boundary for the requested state capture only.
    source = replace_once(source, '   if(i.repeated&&repetitions&&std::uint32_t(r.rip)!=old)row["instructions"].push_back(i.canonical);',
                          '''   if(i.repeated&&repetitions&&std::uint32_t(r.rip)!=old) {
    if(old==boundary&&hits++==before_repeat) { r.rip=old;break; }
    if(!mutation.is_null() && old==mutation.at("site") && mutations++==mutation.value("skip",0u)){
     for(const auto &pair:mutation.at("gp"))replace_gp(r,pair.at(0),pair.at(1));
     if(mutation.contains("direction"))r.eflags=(r.eflags&~0x400ull)|mutation.at("direction").get<unsigned>();
     if(r.rcx)r.rip=old;
     request(PTRACE_SETREGS,child,nullptr,&r);
    }
    row["instructions"].push_back(i.canonical);
   }''')
    tracer = scratch/"trace_utf16.cpp"
    script_path = Path(hardware.__file__)
    script = script_path.read_text()
    script = replace_once(script, "    (directory/'input.bin').write_bytes(data)",
                          '''        for option in ('fault','mutation','before_repeat'):
            if option in c:
                limits[str(c['id'])][option] = c[option]
    (directory/'input.bin').write_bytes(data)''')
    script = replace_once(script, "'rep stosd','rep stosb'", "'rep stosd','rep stosb','rep stosw'")
    script = replace_once(script, "        if 'unmapped_read_fault' in c:\n            row['observed_read_fault']",
                          "        if 'fault' in c:\n            row['observed_read_fault']")
    script = replace_once(script, "assert row['observed_read_fault']['instruction'] == c['unmapped_read_fault']['instruction']",
                          "assert row['observed_read_fault']['instruction'] == c['fault']['instruction']")
    script = replace_once(script, "    tracer = ROOT/'tools/sandbox_first_person_hardware_trace_tu15.cpp'",
                          f"    tracer = Path({str(tracer)!r})")
    if customize:
        source, script = customize(source, script)
    tracer.write_text(source)
    module=types.ModuleType("bounded_utf16_hardware")
    module.__file__=str(script_path)
    exec(compile(script,str(script_path),"exec"),module.__dict__)
    return module.execute,sha(tracer)


def word(value, width=4):
    return (value % (1 << (width*8))).to_bytes(width,"little")


def make_row(profile, index, count, source, destination, values, direction, *, fault=None):
    delta = profile[2]
    row = fixture(profile,index,0,0,True)
    row["entry"] = ENTRY-delta
    abi = row["entry_abi"]
    abi["eflags"] = (abi["eflags"] & ~0x400) | direction
    sp = abi["gp"][4]
    rng = random.Random(ENTRY+index)
    data = bytearray(rng.randbytes(0x100))
    for offset, value in enumerate(values):
        location = source-DATA+2*offset
        data[location:location+2] = word(value,2)
    banks = [(sp-16,rng.randbytes(16)+b"".join(map(word,(RETURN,destination,source,count)))),
             (DATA,data)]
    # These isolated pages make the fault genuine regardless of the other
    # rows in the same bridge. The next page is outside every fixture bank.
    if fault is not None:
        banks.append((FAULT_PAGE-16,rng.randbytes(16)))
        row.update(exit_entry=fault["instruction"],fault=fault)
    row["initial_banks"] = [dict(address=p,hex=b.hex()) for p,b in banks]
    return row


def original(label, scratch, execute, tracer_sha):
    profile = PROFILES[label]
    path, pin, delta = profile[:3]
    assert sha(path)==pin
    entry = ENTRY-delta
    code = _Code(Xbe(path),".text")
    sites = sorted(_trace(code,entry,{entry}).code)
    listing = "".join(f"{p:08x} {code.at(p).bytes.hex()} {code.at(p).mnemonic} {code.at(p).op_str}\n" for p in sites)
    assert len(sites)==31 and sha256(listing.encode()).hexdigest()==COPIES[label]
    selected = dict(address_map={},entries={f"{entry:x}":entry},
                    instruction_map={f"{p:x}":p for p in sites})
    rows=[]
    inputs=((0,0,0,()),(1,0,0,(0x1234,)),(1,0,1,(0,)),(2,1,1,(0x8020,0)),
            (4,0,0,(1,2,3,4)),(4,0,1,(1,2,3,0)),(6,1,1,(1,0)),
            (7,0,0,(0,)),(8,0,1,(0x8000,0)),(10,1,0,(0,)),
            (9,0,0,(0x1234,0xab11,0)))
    for df in (0,0x400):
        for count, s_shift, d_shift, data in inputs:
            rows.append(make_row(profile,len(rows),count,DATA+0x20+s_shift,DESTINATION+d_shift,data,df))
        for gap in (-3,-2,-1,0,1,2,3):
            rows.append(make_row(profile,len(rows),6,DATA+0x40,DATA+0x40+gap,
                                 (0x1234,0x2233,0,0x2345,0x6767,0x8284),df))
    rows.append(make_row(profile,len(rows),0,0,0,(),0x400))
    mutations=[]
    for site,skip,gp,direction in (
        (LOAD,0,[[2,DATA+0x22]],0),
        (STORE,0,[[0,0x11008844],[7,DESTINATION+8]],0),
        (REPEATED_DWORD,1,[[0,0xddccbbaa]],0x400),
        (REPEATED_DWORD,0,[[1,0]],0),
        (REPEATED_WORD,1,[[0,0x3c4d5e6f]],0),
    ):
        row=make_row(profile,len(rows)+len(mutations),8,DATA+0x20,DESTINATION,(1,0),0)
        row["mutation"]=dict(site=site-delta,skip=skip,gp=gp,direction=direction)
        mutations.append(row)
    boundaries=[]
    for site, address, width, write, count, source, destination, data in (
        (LOAD,0,2,False,1,0,DESTINATION,()),
        (STORE,0,2,True,1,DATA+0x20,0,(1,)),
        (STORE,FAULT_PAGE,2,True,1,DATA+0x20,FAULT_PAGE-1,(0x1234,)),
        (REPEATED_DWORD,FAULT_PAGE,4,True,8,DATA+0x20,FAULT_PAGE-6,(0,)),
        (REPEATED_WORD,FAULT_PAGE,2,True,2,DATA+0x20,FAULT_PAGE-2,(0,)),
    ):
        row=make_row(profile,len(rows)+len(mutations)+len(boundaries),count,source,destination,data,0,
                     fault=dict(instruction=site-delta,address=address,width=width,write=write))
        boundaries.append(row)
    for site in (0x32a8f3, 0x32a8f4):
        row=make_row(profile,len(rows)+len(mutations)+len(boundaries),1,DATA+0x20,DESTINATION,(1,),0,
                     fault=dict(instruction=site-delta,address=FAULT_PAGE,width=4,write=True))
        row["mutation"]=dict(site=site-delta,gp=[[4,FAULT_PAGE+4]])
        boundaries.append(row)
    label_in = "1.5" if label=="tu15" else "1.1"
    normal = execute(dict(image=label_in,cases=rows+mutations+boundaries),selected,scratch/"returns")
    prefixes={}
    for observed in normal["cases"][:len(rows)]:
        repetitions={}
        for pc in observed["instructions"]:
            count=repetitions.get(pc,0)
            repetitions[pc]=count+1
            if pc+delta not in (REPEATED_DWORD,REPEATED_WORD) and count:
                continue
            key=(pc,count)
            if key not in prefixes:
                prefixes[key]=dict(rows[observed["id"]],id=len(normal["cases"])+len(prefixes),
                                   exit_entry=pc,before_repeat=count)
    assert {pc for pc,_ in prefixes}==set(sites)
    interrupted=execute(dict(image=label_in,cases=list(prefixes.values())),selected,scratch/"prefixes")
    requests=scratch/"requests.json"
    requests.write_text(json.dumps(rows+mutations+boundaries+list(prefixes.values()),separators=(",",":")))
    corpus=normal["cases"]+interrupted["cases"]
    return requests,corpus,dict(image_sha256=pin,entry=hex(entry),listing_sha256=COPIES[label],
        original_sites=len(sites),returns=len(rows),live_observer_returns=len(mutations),
        physical_faults=len(boundaries),interrupted_prefixes=len(prefixes),
        interrupted_rep_prefixes=sum(pc+delta in (REPEATED_DWORD,REPEATED_WORD) for pc,_ in prefixes),
        native_expected_data_used=False,original_instruction_patches=normal["original_instruction_patches"],
        hardware_steps=normal["single_stepped_original_instructions"]+interrupted["single_stepped_original_instructions"],
        backend=normal["oracle_backend"],generated_tracer_sha256=tracer_sha)


def compare(binary, label, path, corpus):
    output=subprocess.check_output([str(binary),label,str(path)],timeout=120)
    for case, pair in zip(corpus,json.loads(output),strict=True):
        assert pair[0]==pair[1], (label,case["id"],"raw and literal differ")
        actual=pair[0]
        expected_fault=case.get("observed_read_fault")
        if actual["access_fault"]!=expected_fault:
            raise ValueError(f"{label} {case['id']} access fault {actual['access_fault']} != {expected_fault}")
        for key in ("gp","eflags","mxcsr","x87_values","x87_control_word","x87_status","xmm"):
            if actual[key]!=case["exit"][key]:
                raise ValueError(f"{label} case {case['id']} stop {case['exit_entry']:x} {key}: "
                                 f"{actual[key]} != {case['exit'][key]}")
        for key in ("instructions","writes","final_banks"):
            if actual[key]!=case[key]:
                raise ValueError(f"{label} case {case['id']} stop {case['exit_entry']:x} {key}: "
                                 f"{actual[key][-3:]} != {case[key][-3:]}")
    return dict(comparisons=2*len(corpus),stream_sha256=sha256(output).hexdigest())


def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--report",type=Path,required=True)
    ap.add_argument("--compiler",action="append")
    ap.add_argument("--sanitizers",action="store_true")
    args=ap.parse_args()
    scratch=Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    paths=(HEADER,STACK_STORE,DRIVER,Path(__file__),Path(hardware.__file__),
           ROOT/"tools/sandbox_first_person_hardware_trace_tu15.cpp")
    inputs={str(p.relative_to(ROOT)):sha(p) for p in paths}
    report=dict(passed=False,owned_scratch=str(scratch),retained_large_artifacts=[],inputs=inputs,results=[])
    try:
        execute, tracer_sha=hardware_with_input_controls(scratch)
        with ThreadPoolExecutor(max_workers=2) as pool:
            tasks={label:pool.submit(original,label,scratch/label,execute,tracer_sha) for label in PROFILES}
            cases={label:task.result() for label,task in tasks.items()}
        report["original"]={label:info[2] for label,info in cases.items()}
        for compiler in args.compiler or ["g++","clang++"]:
            binary=scratch/("bounded-utf16-"+Path(compiler).name)
            command=[compiler,"-std=c++20","-O2","-fno-fast-math","-ffp-contract=off","-frounding-math",
                     "-DHALO2_TEST_NATIVE_FORMATTER_FLUSH",*[f"-I{ROOT/n}" for n in ("src","include","tests")],
                     str(DRIVER),"-o",str(binary)]
            if args.sanitizers:
                command[1:1]=["-fsanitize=address,undefined","-fno-omit-frame-pointer"]
            build=subprocess.run(command,capture_output=True,text=True,timeout=220)
            if build.returncode:
                raise ValueError(build.stderr[-8000:])
            report["results"].append(dict(compiler=compiler,command=command,profiles={
                label:compare(binary,label,*info[:2]) for label,info in cases.items()}))
        assert all(sha(ROOT/p)==v for p,v in inputs.items())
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
