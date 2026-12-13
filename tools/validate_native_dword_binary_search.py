#!/usr/bin/env python3
"""Compare the fixed-DWORD search and LevelHandles subtract callback with i386."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
from itertools import product
import json
import os
from pathlib import Path
import random
import subprocess

from oracle_smg_firing_1_1 import ROOT, Xbe, _Code, _trace
from validate_native_crt_bounded_string import DRIVER
from validate_native_crt_bounded_utf16 import compare, hardware_with_input_controls, replace_once, word
from validate_native_crt_short_sort import PROFILES, fixture


HEADER = ROOT / "src/campaign/native_tu15_dword_binary_search.hpp"
DATA, GUARD, RETURN = 0x62102000,0x62201000,0x63000000
BODY_PINS = ("1652603dbcda3810ce2c6d841e513289fef83c507c4edfc785c5f4ec01dcc4f3",
             "6e45b31f00a094a5c03b23e624fee04366aac72633771d7359fdfa6dee608bd7")
LISTING_PINS = {
    "tu15": ("e486665e6bafe820c266c03241721b5fa2b2df049e9bc1318026a76a505dfc01",
             "f0c3c83fe7ccdcb7aacec0391ebe86285eee654421299b959e782b75e18fb696"),
    "mappack11": ("afb193dc99b32cee74693bee20505d8cad6febe09dcd84ec15f0a94bb85d1e16",
                  "b925ddfb6fbc7c15c1d3de448b65ba62f6b932e8529239f9744c5fa32d1d6b2e"),
}
ENTRIES = {"tu15": (0x140850,0x1A6010,0x1A6199,0x1A618A),"mappack11": (0x13F4E0,0x19FD60,0x19FEE9,0x19FEDA)}


def sha(path):
    return sha256(path.read_bytes()).hexdigest()


def fixtures(profile,search,subtract):
    rows = []

    def add(values, key, *, count=None, ctx=None, expected=None, base=DATA, entry=None, rhs=0):
        row = fixture(profile,len(rows),0,0,True)
        rng = random.Random(search+len(rows))
        stack = row["entry_abi"]["gp"][4]
        row["entry_abi"]["gp"][0] = len(values) if count is None else count & 0xffffffff
        context = rng.getrandbits(32) if ctx is None else ctx
        entry = entry or search
        arguments = (key,base,subtract,context) if entry == search else (key,rhs,context)
        if values:
            data = b"".join(map(word,values))
        else:
            data = bytes(4)
        banks = ((stack-64,rng.randbytes(64)+b"".join(map(word,(RETURN,*arguments)))+bytes(16)),
                 (DATA,data),(GUARD-48,rng.randbytes(48)))
        row.update(entry=entry,expected=expected,count=len(values) if count is None else count,
                   values=list(values),key=key,context=context,initial_banks=[dict(address=p,hex=data.hex()) for p,data in banks])
        rows.append(row)
        return row

    add((),1,base=0,expected=-1)
    add((7,),7,expected=0)
    add((7,),-1,expected=-1)
    add((7,),10,expected=-1)
    for length in (2,3,4,7,8,9,15,16,17,29):
        values = tuple(3*i-19 for i in range(length))
        for index,value in enumerate(values):
            add(values,value,expected=index)
        for absent in (values[0]-9,values[0]+1,values[-1]+12):
            add(values,absent,expected=-1)
    for length in (3,6,11,15):
        add((7,)*length,7,expected=length//2)
        values = tuple(i//3 for i in range(length))
        add(values,1,expected=None if 1 in values else -1)
    for left,right in product((-0x80000000,-1,0,1,0x7fffffff),repeat=2):
        add((),left,entry=subtract,rhs=right,expected=left-right)
    # Deliberately malformed count still uses arithmetic shifts. An
    # admitted stop before comparison avoids claiming a successful search.
    row = add((7,),7,count=-1,base=DATA+4)
    row["exit_entry"] = search+0x20
    ordinary = len(rows)

    row = add((7,10,99),7)
    row["mutation"] = dict(site=search+0x1a,gp=[[0,0]])
    row = add((7,10,99),7,expected=1)
    row["mutation"] = dict(site=search+0x21,gp=[[1,7]])
    row = add((5,6,7,8),7,expected=2)
    row["mutation"] = dict(site=search+0x20,gp=[[5,0x23459876]])
    row = add((7,10,99),10,expected=0)
    row["mutation"] = dict(site=search+0x41,gp=[],words=[[row["entry_abi"]["gp"][4]+8,DATA+4]])
    row = add((7,10,99),10,expected=-1)
    row["mutation"] = dict(site=search+0x46,gp=[[6,DATA-4]])
    row = add((7,10,99),10,expected=1)
    row["mutation"] = dict(site=subtract+4,gp=[[0,10]])
    mutations = len(rows)-ordinary

    for site,address,width,write,gp in (
        (search,GUARD,4,True,[[4,GUARD+4]]),
        (search+0x12,GUARD,4,False,[[4,GUARD-0x14]]),
        (search+0x1a,GUARD,4,False,[[3,GUARD-5]]),
        (search+0x20,GUARD,4,True,[[4,GUARD+4]]),
        (search+0x22,GUARD,4,True,[[4,GUARD+4]]),
        (search+0x23,GUARD,4,False,[[4,GUARD-0x28]]),
        (search+0x23,GUARD+0x2ffc,4,True,[[4,GUARD+0x3000]]),
        (subtract,GUARD,4,False,[[4,GUARD-4]]),
        (subtract+4,GUARD,4,False,[[4,GUARD-8]]),
        (subtract+8,GUARD,4,False,[[4,GUARD]]),
        (search+0x41,GUARD,4,False,[[4,GUARD-0x18]]),
    ):
        row = add((7,10,99),10)
        row.update(exit_entry=site,fault=dict(instruction=site,address=address,width=width,write=write),
                   mutation=dict(site=site,gp=gp))
        if site == search+0x23 and not write:
            row["initial_banks"].append(dict(address=GUARD-0x2c,hex=word(0xfed14324).hex()))
        if site == search+0x23 and write:
            row["initial_banks"].append(dict(address=GUARD+0x3028,hex=word(subtract).hex()))
    return rows,ordinary,mutations


def original(label,folder,execute):
    profile = PROFILES[label]
    path,pin = profile[:2]
    assert sha(path) == pin
    search,subtract,caller,push = ENTRIES[label]
    code = _Code(Xbe(path),".text")
    assert code.at(caller).operands[0].imm == search and code.at(push).operands[0].imm == subtract
    roots = {search,subtract}
    all_sites = set()
    for i,(entry,count) in enumerate(((search,41),(subtract,3))):
        sites = sorted(_trace(code,entry,roots).code)
        tape = "".join(f"{pc:08x} {code.at(pc).bytes.hex()} {code.at(pc).mnemonic} {code.at(pc).op_str}\n"
                       for pc in sites)
        assert len(sites) == count and sha256(tape.encode()).hexdigest() == LISTING_PINS[label][i]
        assert sha256(b"".join(code.at(pc).bytes for pc in sites)).hexdigest() == BODY_PINS[i]
        all_sites.update(sites)
    selected = dict(address_map={},entries={f"{pc:x}":pc for pc in sorted(roots)},
                    instruction_map={f"{pc:x}":pc for pc in sorted(all_sites)})
    rows,count,mutations = fixtures(profile,search,subtract)
    image = "1.5" if label == "tu15" else "1.1"
    returns = execute(dict(image=image,cases=rows),selected,folder/"returns")
    prefixes = {}
    for row,result in zip(rows,returns["cases"],strict=True):
        if row["expected"] is not None:
            assert result["exit"]["gp"][0] == row["expected"] & 0xffffffff, (row["id"],row["expected"],result["exit"]["gp"][0])
        if row["id"] >= count:
            assert row["mutation"]["site"] in result["instructions"]
        if row["id"] < count and row["entry"] == search and row["exit_entry"] == RETURN and row["expected"] is None:
            assert row["values"][result["exit"]["gp"][0]] == row["key"]
        for pc in result["instructions"]:
            if pc not in prefixes and ("fault" not in row or pc != row["fault"]["instruction"]):
                prefix = dict(row,id=len(rows)+len(prefixes),exit_entry=pc)
                prefix.pop("fault",None)
                prefixes[pc] = prefix
    assert prefixes.keys() == all_sites, sorted(all_sites-prefixes.keys())
    stops = execute(dict(image=image,cases=list(prefixes.values())),selected,folder/"prefixes")
    request = folder/"requests.json"
    request.write_text(json.dumps([*rows,*prefixes.values()],separators=(",",":")))
    return request,returns["cases"]+stops["cases"],dict(image_sha256=pin, search=hex(search),subtract=hex(subtract),
        caller=hex(caller),cmp_operand=hex(push),listing_pins=LISTING_PINS[label],ordinary_rows=count,
        observer_mutations=mutations,real_page_faults=len(rows)-count-mutations,prefixes=len(prefixes),
        original_steps=sum(report["single_stepped_original_instructions"] for report in (returns,stops)),
        original_instruction_patches=returns["original_instruction_patches"])


def make_driver(scratch):
    source = replace_once(DRIVER.read_text(),'#include "native_tu15_frame_misc_harness.hpp"','''
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_dword_binary_search.hpp"''')
    source = replace_once(source,'native_tu15_crt_string::copy_bounded_bytes<Literal, Image, Stores>(state);','''
        using namespace native_tu15_dword_binary_search;
        constexpr auto cmp = subtract_entry<Image>;
        constexpr auto root = search_entry<Image>;
        const auto compare = [](WorldState& child) { subtract_values<Literal,Image>(child); };
        const auto route = [&](WorldState& child,std::uint32_t target,std::uint32_t site) {
            if (target != cmp || site != root+0x23u ||
                physics_step_detail::r(child.memory,child.gp[4]) != root+0x27u)
                throw std::runtime_error("Wrong DWORD search comparator call frame");
            compare(child);
        };
        if (row.at("entry") == cmp) compare(state);
        else search<Literal,Image>(state,route);''')
    path = scratch/"dword_search_driver.cpp"
    path.write_text(source)
    return path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report",type=Path,required=True)
    parser.add_argument("--compiler",action="append")
    parser.add_argument("--sanitizers",action="store_true")
    args = parser.parse_args()
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    inputs = (HEADER,DRIVER,Path(__file__),*(ROOT/name for name in (
        "src/physics/runtime/native_crt_stack_store.hpp", "src/physics/runtime/native_tu15_object_tick.hpp",
        "tools/validate_native_crt_short_sort.py", "tools/validate_native_crt_bounded_utf16.py",
        "tools/sandbox_first_person_hardware_trace_tu15.cpp")))
    pins = {str(path.relative_to(ROOT)):sha(path) for path in inputs}
    report = dict(passed=False,owned_scratch=str(scratch),inputs=pins,body_pins=BODY_PINS,
                  retained_large_artifacts=[],results=[])
    try:
        def allow_unretired_call(tracer,script):
            return replace_once(tracer,'allow_read_fault&&stores.empty()','allow_read_fault'),script

        execute,report["tracer_sha256"] = hardware_with_input_controls(scratch,customize=allow_unretired_call)
        driver = make_driver(scratch)
        report["generated_driver_sha256"] = sha(driver)
        with ThreadPoolExecutor(max_workers=2) as pool:
            work = {label:pool.submit(original,label,scratch/label,execute) for label in PROFILES}
            data = {label:task.result() for label,task in work.items()}
        report["original"] = {label:result[2] for label,result in data.items()}
        for compiler in args.compiler or ["g++","clang++"]:
            binary = scratch/("dword-search-"+Path(compiler).name)
            command = [compiler,"-std=c++20","-O2","-fno-fast-math","-Isrc","-Iinclude","-Itests",str(driver),"-o",str(binary)]
            if args.sanitizers:
                command += ["-fsanitize=address,undefined","-fno-sanitize-recover=all","-fno-omit-frame-pointer"]
            built = subprocess.run(command,capture_output=True,text=True,timeout=260)
            if built.returncode:
                raise ValueError(built.stderr[-6000:])
            report["results"].append(dict(compiler=compiler,command=command,
                profiles={label:compare(binary,label,*result[:2]) for label,result in data.items()}))
        assert all(sha(ROOT/path)==pin for path,pin in pins.items())
        report["passed"] = True
    except Exception as error:
        report["error"] = repr(error)
        raise
    finally:
        args.report.parent.mkdir(parents=True,exist_ok=True)
        args.report.write_text(json.dumps(report,indent=2,sort_keys=True)+"\n")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
