#!/usr/bin/env python3
"""Compare the original UTF-16 length scan and all interruption boundaries."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import random
import re
import subprocess

from oracle_smg_firing_1_1 import ROOT, Xbe, _Code, _trace
from validate_native_crt_bounded_utf16 import compare, hardware_with_input_controls, word
from validate_native_crt_descriptor_mode import PROFILES, fixture, sha
from validate_native_crt_formatter_output import DRIVER

HEADER = ROOT / "src/physics/runtime/native_tu15_crt_utf16_length.hpp"
ENTRY, RETURN, DATA = 0x32a970, 0x63000000, 0x61500000
EDGE_PAGE = 0x61601000
LISTING_PINS = {
    "tu15":"6bf3ae7d58ee7a0790e83f14b0e0862652db4409f770c2f4ee07c5d000b58e6b",
    "mappack11":"55e68557d6ab04b80d86597dc12ec490ed2ab8a8a3734b568e54f5737b3f30c7",
}
PROVIDERS = (
    "src/runtime/source_map_world_support_tu15_generated.cpp",
    "src/gameplay/units/source_combat_action_tu15_generated.cpp",
)


def row(profile,index,source,contents,direction=0):
    data=fixture(profile,index,0,0,True)
    data["entry"]=ENTRY-profile[2]
    abi=data["entry_abi"]
    abi["eflags"]=(abi["eflags"]&~0x400)|direction
    sp=abi["gp"][4]
    rng=random.Random(ENTRY+index)
    banks=[(sp-16,rng.randbytes(16)+word(RETURN)+word(source))]
    banks.extend(contents)
    data["initial_banks"]=[dict(address=p,hex=b.hex()) for p,b in banks]
    return data


def make_fixtures(profile):
    delta=profile[2]
    rows=[]
    for direction in (0,0x400):
        for skew in (0,1):
            for text in ((),(0x8001,),(0x41,0xd800,0x1234,0x80),(0xffff,)*17,(0x7a7a,)*33):
                data=b"".join(word(c,2) for c in (*text,0,0x7777))
                rows.append(row(profile,len(rows),DATA+skew,[(DATA+skew,data)],direction))
    changed=[]
    for pc,skip,gp,stack_change in (
        (0x32a974,0,[[0,DATA+2]],None),
        (0x32a974,1,[[0,DATA+4]],None),
        (0x32a97e,0,[],DATA+4),
        (0x32a97e,0,[],DATA+5),
        (0x32a97e,0,[],DATA+8),
        (0x32a982,0,[[0,0x80000001]],None),
        (0x32a982,0,[[0,0x80000000]],None),
    ):
        data=row(profile,len(rows)+len(changed),DATA,[(DATA,bytes.fromhex("0100ffff40000000"))])
        sp=data["entry_abi"]["gp"][4]
        data["mutation"]=dict(site=pc-delta,skip=skip,gp=gp,
                              words=[] if stack_change is None else [[sp+4,stack_change]])
        changed.append(data)
    faults=[]
    for address,bank,expected_address in (
        (0,[],0),
        (EDGE_PAGE-1,[(EDGE_PAGE-1,b"\x41")],EDGE_PAGE),
        (EDGE_PAGE-2,[(EDGE_PAGE-2,b"A\0")],EDGE_PAGE),
    ):
        data=row(profile,len(rows)+len(changed)+len(faults),address,bank)
        data.update(exit_entry=0x32a974-delta,fault=dict(
            instruction=0x32a974-delta,address=expected_address,width=2,write=False))
        faults.append(data)
    return rows,changed,faults


def physical(label,folder,execute,trace_sha):
    path,pin,delta,*_=PROFILES[label]
    assert sha(path)==pin
    decoder=_Code(Xbe(path),".text")
    entry=ENTRY-delta
    body=sorted(_trace(decoder,entry,{entry}).code)
    listing="".join(f"{p:08x} {decoder.at(p).bytes.hex()} {decoder.at(p).mnemonic} {decoder.at(p).op_str}\n"
                    for p in body)
    assert len(body)==10 and sha256(listing.encode()).hexdigest()==LISTING_PINS[label]
    selected=dict(address_map={},entries={f"{entry:x}":entry},
                  instruction_map={f"{site:x}":site for site in body})
    normal,changed,faults=make_fixtures(PROFILES[label])
    rows=normal+changed+faults
    image="1.5" if label=="tu15" else "1.1"
    completed=execute(dict(image=image,cases=rows),selected,folder/"returns")
    prefixes={}
    for case in completed["cases"][:len(normal)]:
        counts={}
        for pc in case["instructions"]:
            count=counts.get(pc,0)
            counts[pc]=count+1
            # Compare the entry boundary and an interrupted longer scan
            # without repeating the same stopping state thirty times.
            if count in (0,1,5,17) and (pc,count) not in prefixes:
                prefixes[pc,count]=dict(rows[case["id"]],id=len(rows)+len(prefixes),
                                        exit_entry=pc,before_repeat=count)
    assert {pc for pc,_ in prefixes}==set(body)
    interrupted=execute(dict(image=image,cases=list(prefixes.values())),selected,folder/"prefixes")
    requests=folder/"requests.json"
    requests.write_text(json.dumps(rows+list(prefixes.values()),separators=(",",":")))
    return requests,completed["cases"]+interrupted["cases"],dict(
        entry=hex(entry),image_sha256=pin,listing_sha256=LISTING_PINS[label],original_sites=len(body),
        returns=len(normal),live_observer_returns=len(changed),physical_read_faults=len(faults),
        interrupted_prefixes=len(prefixes),original_instruction_patches=completed["original_instruction_patches"],
        hardware_steps=completed["single_stepped_original_instructions"]+interrupted["single_stepped_original_instructions"],
        reference_backend=completed["oracle_backend"],generated_tracer_sha256=trace_sha)


def authenticate_callers():
    decoder=_Code(Xbe(PROFILES["tu15"][0]),".text")
    rows={}
    for provider in PROVIDERS:
        path=ROOT/provider
        text=path.read_text()
        direct=re.findall(r"s.push\(0x([0-9a-f]+)u,selected\(0x([0-9a-f]+)u,s.image\)\);run_32a970\(s\)",text)
        for pc,resume in direct:
            call=decoder.at(int(pc,16))
            assert call.mnemonic=="call" and call.operands[0].imm==ENTRY
            assert call.address+call.size==int(resume,16)
        assert text.count("case 0x32a970u:run_32a970(s);break;")==1
        rows[provider]=dict(canonical_sha256=sha(path),calls=direct)
    assert [len(row["calls"]) for row in rows.values()]==[1,8]
    return rows


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report",type=Path,required=True)
    parser.add_argument("--compiler",action="append")
    parser.add_argument("--sanitizers",action="store_true")
    args=parser.parse_args()
    scratch=Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    inputs={str(p.relative_to(ROOT)):sha(p) for p in (
        HEADER,DRIVER,Path(__file__),Path(__file__).with_name("validate_native_crt_bounded_utf16.py"))}
    report=dict(passed=False,owned_scratch=str(scratch),retained_large_artifacts=[],input_sha256=inputs,results=[])
    try:
        report["providers"]=authenticate_callers()
        execute,tracer_sha=hardware_with_input_controls(scratch)
        with ThreadPoolExecutor(max_workers=2) as pool:
            tasks={label:pool.submit(physical,label,scratch/label,execute,tracer_sha) for label in PROFILES}
            corpora={label:task.result() for label,task in tasks.items()}
        report["original"]={label:cases[2] for label,cases in corpora.items()}
        for compiler in args.compiler or ["g++","clang++"]:
            binary=scratch/("utf16-length-"+Path(compiler).name)
            command=[compiler,"-std=c++20","-O2","-fno-fast-math","-ffp-contract=off","-frounding-math",
                     "-DHALO2_TEST_NATIVE_FORMATTER_FLUSH",*[f"-I{ROOT/p}" for p in ("src","include","tests")],
                     str(DRIVER),"-o",str(binary)]
            if args.sanitizers:
                command[1:1]=["-fsanitize=address,undefined","-fno-omit-frame-pointer"]
            build=subprocess.run(command,capture_output=True,text=True,timeout=240)
            if build.returncode:
                raise ValueError(build.stderr[-8000:])
            report["results"].append(dict(compiler=compiler,command=command,profiles={
                label:compare(binary,label,*cases[:2]) for label,cases in corpora.items()}))
        assert all(sha(ROOT/p)==value for p,value in inputs.items())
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
