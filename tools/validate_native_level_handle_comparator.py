#!/usr/bin/env python3
"""Compare source scenario-row lookup and its LevelHandles comparator on i386."""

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
from validate_native_crt_short_sort import IMAGES, PROFILES, fixture


HEADER = ROOT / "src/campaign/native_tu15_level_handle_comparator.hpp"
LOOKUP, COMPARE, QSORT, SHORT, RETURN = 0x1A5E30, 0x1A61E0, 0x32B560, 0x32B4F0, 0x63000000
SCENARIO, BLOCK, CAMPAIGN, DATA, GUARD = 0x62101000, 0x62102000, 0x62104000, 0x6210c000, 0x62201000
HANDLES = (0x10001, 0x20001, 0x30001, 0x40001, 0x50001)
ROW_SIZE, RANK = 0xC64, 0xC4C
PINS = {
    "tu15": ("ad162f276b3facdd9b360947723ec1f483f563d9d3434e97a54c8aa6918976d7",
             "0a3b20d3a540658e1006373bbc622789386780382717c21e9b5ecd47b4e415cd"),
    "mappack11": ("ec6540cbf389c04184ecbee0d11e0e8be9725a2014f493335ea28c5df0844532",
                  "683f9de33ef4a6a7c018ccbaf48639cf002c99302723b8411c03ffb6141063ef"),
}


def sha(path):
    return sha256(path.read_bytes()).hexdigest()


def addresses(delta):
    return {LOOKUP: LOOKUP-(0x62B0 if delta else 0), COMPARE: COMPARE-(0x62B0 if delta else 0),
            QSORT: QSORT-delta, SHORT: SHORT-delta}


def requests(profile):
    delta = profile[2]
    installed = addresses(delta)
    scenario_slot = 0x4e791c if delta else 0x4ecc1c
    rows = []

    def add(entry, *, left=HANDLES[0], right=HANDLES[1], ranks=(-3,3,12,-7,2), handles=HANDLES,
            present=1, block=BLOCK, count=None, scenario=SCENARIO, expected=None):
        index = len(rows)
        row = fixture(profile, index, 0, 0, True)
        stack = row["entry_abi"]["gp"][4]
        if entry == QSORT:
            data = b"".join(map(word,left))
            arguments = (DATA,len(left),4,installed[COMPARE])
        else:
            data = word(left)+word(right)
            arguments = (left,) if entry == LOOKUP else (DATA,DATA+4)
        campaign = bytearray(len(handles)*ROW_SIZE)
        for i,(handle,rank) in enumerate(zip(handles,ranks,strict=True)):
            campaign[i*ROW_SIZE:i*ROW_SIZE+4] = word(handle)
            campaign[i*ROW_SIZE+RANK:i*ROW_SIZE+RANK+4] = word(rank)
        rng = random.Random(LOOKUP+index)
        bank = ((stack-0x160,rng.randbytes(0x160)+b"".join(map(word,(RETURN,*arguments)))+bytes(16)),
                (scenario_slot,word(scenario)),(SCENARIO,bytes(0x178)+word(present)+word(block)),
                (BLOCK,bytes(16)+word(len(handles) if count is None else count)+word(CAMPAIGN)),
                (CAMPAIGN,campaign),(DATA,data),(GUARD-32,rng.randbytes(32)))
        row.update(entry=installed[entry], expected=expected,
                   initial_banks=[dict(address=address,hex=raw.hex()) for address,raw in bank])
        rows.append(row)
        return row

    for handle in HANDLES:
        add(LOOKUP,left=handle,expected=CAMPAIGN+HANDLES.index(handle)*ROW_SIZE)
    add(LOOKUP,left=0x60001,expected=0)
    add(LOOKUP,left=HANDLES[0],handles=(HANDLES[0],*HANDLES[:4]),expected=CAMPAIGN)
    add(LOOKUP,present=0,expected=0)
    add(LOOKUP,block=0,expected=0)
    for count in (0,-1,-0x80000000):
        add(LOOKUP,count=count,expected=0)
    extrema = (-0x80000000,-17,0,43,0x7fffffff)
    for left_rank,right_rank in product(extrema,repeat=2):
        add(COMPARE,ranks=(left_rank,right_rank,0,0,0),expected=(left_rank>right_rank)-(left_rank<right_rank))
    add(COMPARE,left=HANDLES[-1],right=HANDLES[-1],expected=0)
    for length in (2,8,9,17):
        add(QSORT,left=tuple(HANDLES[(3*i+1)%5] for i in range(length)))
        add(QSORT,left=(HANDLES[2],)*length)
    ordinary = len(rows)

    row = add(LOOKUP,left=HANDLES[2],expected=CAMPAIGN)
    row["mutation"] = dict(site=installed[LOOKUP]+0x57,gp=[[2,HANDLES[0]]])
    row = add(LOOKUP,left=HANDLES[0],expected=CAMPAIGN+ROW_SIZE)
    row["mutation"] = dict(site=installed[LOOKUP]+0x39,gp=[],words=[[CAMPAIGN,HANDLES[1]],
                                                                          [CAMPAIGN+ROW_SIZE,HANDLES[0]]])
    row = add(COMPARE,expected=1)
    row["mutation"] = dict(site=installed[COMPARE]+0x21,gp=[],words=[[CAMPAIGN+ROW_SIZE+RANK,0xffffff00]])
    row = add(COMPARE,expected=0)
    row["mutation"] = dict(site=installed[COMPARE]+0x15,gp=[[0,HANDLES[0]]])
    mutations = len(rows)-ordinary

    faults = (
        (LOOKUP,0,GUARD,4,True,[[4,GUARD+4]],{}),
        (LOOKUP,7,GUARD,4,False,[[5,GUARD-0x178]],{}),
        (LOOKUP,0x22,GUARD,4,False,[[1,GUARD-0x10]],{}),
        (LOOKUP,0x32,GUARD,4,True,[[4,GUARD+4]],{}),
        (LOOKUP,0x57,0,4,False,[],{}),
        (LOOKUP,0x57,0,4,False,[],{}),
        (LOOKUP,0x57,0,4,False,[],{}),
        (COMPARE,6,GUARD,4,True,[[4,GUARD+4]],{}),
        (COMPARE,8,GUARD,4,True,[[4,GUARD+4]],{}),
        (COMPARE,0x16,GUARD,4,True,[[4,GUARD+4]],{}),
        (COMPARE,0x1b,RANK,4,False,[],dict(left=0xdf000001)),
        (COMPARE,0x21,RANK,4,False,[],dict(right=0xdf000001)),
        (COMPARE,0x1b,GUARD,4,False,[[6,GUARD-RANK]],{}),
    )
    for number,(owner,offset,address,width,write,gp,options) in enumerate(faults):
        site = installed[owner]+offset
        row = add(owner,**options)
        row.update(exit_entry=site,fault=dict(instruction=site,address=address,width=width,write=write),
                   mutation=dict(site=site,gp=gp))
        if number == 4:
            row["mutation"] = dict(site=installed[LOOKUP]+0x35,gp=[[0,0]])
        elif number == 5:
            row["mutation"] = dict(site=installed[LOOKUP]+0x39,gp=[],words=[[SCENARIO+0x17C,0]])
        elif number == 6:
            row["mutation"] = dict(site=installed[LOOKUP]+0x49,gp=[],words=[[BLOCK+0x10,0]])
    return rows,ordinary,mutations


def original(label,folder,execute):
    profile = PROFILES[label]
    path,pin,delta = profile[:3]
    assert sha(path) == pin
    entries = addresses(delta)
    roots = set(entries.values())
    code = _Code(Xbe(path),".text")
    own, all_sites = set(), set()
    for name,count,listing_pin in ((LOOKUP,51,PINS[label][0]),(COMPARE,23,PINS[label][1]),
                                  (QSORT,231,IMAGES[label][QSORT]),(SHORT,50,IMAGES[label][SHORT])):
        sites = set(_trace(code,entries[name],roots).code)
        tape = "".join(f"{pc:08x} {code.at(pc).bytes.hex()} {code.at(pc).mnemonic} {code.at(pc).op_str}\n"
                       for pc in sorted(sites))
        assert len(sites) == count and sha256(tape.encode()).hexdigest() == listing_pin
        all_sites.update(sites)
        if name in (LOOKUP,COMPARE):
            own.update(sites)
    for call_offset in (8,0x16):
        assert code.at(entries[COMPARE]+call_offset).operands[0].imm == entries[LOOKUP]
    selected = dict(address_map={},entries={f"{pc:x}":pc for pc in sorted(roots)},
                    instruction_map={f"{pc:x}":pc for pc in sorted(all_sites)})
    rows,count,mutations = requests(profile)
    image = "1.1" if delta else "1.5"
    returns = execute(dict(image=image,cases=rows),selected,folder/"returns")
    prefixes = {}
    for row,result in zip(rows,returns["cases"],strict=True):
        if row["expected"] is not None:
            assert result["exit"]["gp"][0] == row["expected"] & 0xffffffff, (row["id"],row["expected"],result["exit"]["gp"][0])
        if row["id"] >= count:
            assert row["mutation"]["site"] in result["instructions"], row["mutation"]
        if row["entry"] == entries[QSORT]:
            final = bytes.fromhex(result["final_banks"][5]["hex"])
            before = bytes.fromhex(row["initial_banks"][5]["hex"])
            ranks = dict(zip(HANDLES,(-3,3,12,-7,2),strict=True))
            words = lambda raw: [int.from_bytes(raw[i:i+4],"little") for i in range(0,len(raw),4)]
            assert sorted(words(before)) == sorted(words(final))
            assert list(map(ranks.__getitem__,words(final))) == sorted(map(ranks.__getitem__,words(before)))
        for pc in result["instructions"]:
            if pc in own and pc not in prefixes and ("fault" not in row or row["fault"]["instruction"] != pc):
                prefix = dict(row,id=len(rows)+len(prefixes),exit_entry=pc)
                prefix.pop("fault",None)
                prefixes[pc] = prefix
    assert prefixes.keys() == own, [hex(pc) for pc in sorted(own-prefixes.keys())]
    stops = execute(dict(image=image,cases=list(prefixes.values())),selected,folder/"prefixes")
    request = folder/"requests.json"
    request.write_text(json.dumps([*rows,*prefixes.values()],separators=(",",":")))
    return request,returns["cases"]+stops["cases"],dict(image_sha256=pin, entries={hex(k):hex(v) for k,v in entries.items()},
        lookup_listing_sha256=PINS[label][0],comparison_listing_sha256=PINS[label][1],ordinary=count,
        mutations=mutations,physical_faults=len(rows)-count-mutations,prefixes=len(prefixes),
        original_steps=sum(result["single_stepped_original_instructions"] for result in (returns,stops)),
        original_instruction_patches=returns["original_instruction_patches"])


def make_driver(scratch):
    source = replace_once(DRIVER.read_text(),'#include "native_tu15_frame_misc_harness.hpp"','''
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_level_handle_comparator.hpp"
#include "physics/runtime/native_crt_quick_sort.hpp"
#include "physics/runtime/native_crt_short_sort.hpp"''')
    source = replace_once(source,'native_tu15_crt_string::copy_bounded_bytes<Literal, Image, Stores>(state);','''
        using namespace native_tu15_level_handle_comparator;
        constexpr auto found = lookup_entry<Image>;
        constexpr auto comparator = compare_entry<Image>;
        constexpr auto pc = native_crt_image::Addresses<Image>::crt;
        const auto lookup = [&](WorldState& child, std::uint32_t target, std::uint32_t site) {
            if (target != found || (site != comparator+8u && site != comparator+0x16u) ||
                physics_step_detail::r(child.memory,child.gp[4]) != site+5u)
                throw std::runtime_error("Wrong scenario-row lookup frame");
            find_scenario_row<Literal,Image>(child);
        };
        const auto compare = [&](WorldState& child) { compare_scenario_rows<Literal,Image>(child,lookup); };
        const auto route = [&](WorldState& child,std::uint32_t target,std::uint32_t site) {
            if (target != comparator || (site != pc(0x32b512u) &&
                std::ranges::none_of(native_crt_qsort_detail::cmp_sites,[&](auto edge) { return site == pc(edge.call_pc); })))
                throw std::runtime_error("Wrong scenario-row comparator frame");
            compare(child);
        };
        if (row.at("entry") == found) find_scenario_row<Literal,Image>(state);
        else if (row.at("entry") == comparator) compare(state);
        else native_crt_quick_sort::run<Literal,Image>(state,route,[&](WorldState& child) {
            native_crt_short_sort::run<Literal,Image>(child,route);
        });''')
    path = scratch/"level_handle_comparator_driver.cpp"
    path.write_text(source)
    return path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report",type=Path,required=True)
    parser.add_argument("--compiler",action="append")
    parser.add_argument("--sanitizers",action="store_true")
    args = parser.parse_args()
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    sources = (HEADER,DRIVER,Path(__file__),*(ROOT/name for name in (
        "src/campaign/native_tu15_level_handles_populate_campaign_systems.hpp", "src/physics/runtime/native_crt_quick_sort.hpp",
        "src/physics/runtime/native_crt_short_sort.hpp", "src/physics/runtime/native_crt_stack_store.hpp",
        "tools/validate_native_crt_short_sort.py", "tools/validate_native_crt_bounded_utf16.py",
        "tools/sandbox_first_person_hardware_trace_tu15.cpp")))
    pins = {str(path.relative_to(ROOT)):sha(path) for path in sources}
    report = dict(passed=False,owned_scratch=str(scratch),inputs=pins,retained_large_artifacts=[],results=[])
    try:
        execute,report["tracer_sha256"] = hardware_with_input_controls(scratch)
        driver = make_driver(scratch)
        report["generated_driver_sha256"] = sha(driver)
        with ThreadPoolExecutor(max_workers=2) as pool:
            tasks = {label:pool.submit(original,label,scratch/label,execute) for label in PROFILES}
            data = {label:task.result() for label,task in tasks.items()}
        report["original"] = {label:result[2] for label,result in data.items()}
        for compiler in args.compiler or ["g++","clang++"]:
            binary = scratch/("level-handle-comparator-"+Path(compiler).name)
            command = [compiler,"-std=c++20","-O2","-fno-fast-math","-Isrc","-Iinclude","-Itests",str(driver),"-o",str(binary)]
            if args.sanitizers:
                command += ["-fsanitize=address,undefined","-fno-sanitize-recover=all","-fno-omit-frame-pointer"]
            built = subprocess.run(command,capture_output=True,text=True,timeout=270)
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
