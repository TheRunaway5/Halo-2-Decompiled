#!/usr/bin/env python3
"""Check the signed row comparator directly and through both CRT sort roots."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
from itertools import product
import json
import os
from pathlib import Path
import subprocess

from oracle_smg_firing_1_1 import ROOT, Xbe, _Code, _trace
from validate_native_crt_bounded_string import DRIVER
from validate_native_crt_bounded_utf16 import compare, hardware_with_input_controls, replace_once, word
from validate_native_crt_short_sort import COMPARATOR, COMPARATOR_SHA, IMAGES, PROFILES, fixture


HEADER = ROOT / "src/physics/runtime/native_tu15_crt_signed_row_comparator.hpp"
QSORT, SHORT, RETURN = 0x32B560, 0x32B4F0, 0x63000000
DATA, GUARD = 0x62102000, 0x62201000


def sha(path):
    return sha256(path.read_bytes()).hexdigest()


def requests(profile, target):
    delta = profile[2]
    rows = []

    def add(entry, keys, *, skew=0):
        row = fixture(profile, len(rows), 0, 0, True)
        stack = row["entry_abi"]["gp"][4]
        low = DATA + 16 + skew
        data = b"".join(word(index ^ 0x1234cafe)+word(key,2)+word(index ^ 0xfedc,2)
                        for index,key in enumerate(keys))
        args = (low, low+8) if entry == target else (low, len(keys), 8, target)
        row.update(entry=entry, keys=list(keys), initial_banks=[dict(address=address, hex=raw.hex())
            for address,raw in ((stack-0x160,bytes(0x160)+b"".join(map(word,(RETURN,*args)))+bytes(16)),
                                (low,data),(GUARD-32,bytes(32)))])
        rows.append(row)
        return row

    values = (-32768, -32000, -1, 0, 1, 32766, 32767)
    for index, keys in enumerate(product(values, repeat=2)):
        add(target, keys, skew=index % 4)
    for count in (2, 8, 9, 15, 21):
        add(QSORT-delta, tuple((2*n+5)%11-5 for n in range(count)))
        add(QSORT-delta, (3,)*count)
    normal = len(rows)

    row = add(target, (7,-8))
    row["mutation"] = dict(site=target+4, gp=[[0,DATA+24]])
    row = add(target, (1,2))
    row["mutation"] = dict(site=target+0xe, gp=[[1,0xabcd8000]])
    row = add(target, (-1,0))
    row["mutation"] = dict(site=target+0x15, gp=[[0,0x80000002]])
    row = add(QSORT-delta, (4,-2,3))
    row["mutation"] = dict(site=target+4, gp=[[0,DATA+16]])
    mutations = len(rows)-normal

    for entry, count, site, reg, value, size, write in (
        (target, 2, target, 4, GUARD-4, 4, False),
        (target, 2, target+4, 0, GUARD-5, 2, False),
        (target, 2, target+8, 4, GUARD-8, 4, False),
        (target, 2, target+0xe, 2, GUARD-4, 2, False),
        (target, 2, target+0x19, 4, GUARD, 4, False),
        (QSORT-delta, 3, 0x32B510-delta, 4, GUARD+4, 4, True),
        (QSORT-delta, 9, 0x32B5F8-delta, 4, GUARD+4, 4, True),
        (QSORT-delta, 9, target+4, 0, GUARD-4, 2, False),
    ):
        row = add(entry, tuple(range(count,0,-1)))
        row.update(exit_entry=site, fault=dict(instruction=site,address=GUARD,width=size,write=write),
                   mutation=dict(site=site,gp=[[reg,value]]))
    return rows, normal, mutations


def original(label, folder, execute):
    profile = PROFILES[label]
    path, pin, delta = profile[:3]
    assert sha(path) == pin
    target = COMPARATOR[label]
    code = _Code(Xbe(path), ".text")
    roots = {target,QSORT-delta,SHORT-delta}
    own = set(_trace(code,target,roots).code)
    assert len(own) == 8 and sha256(b"".join(code.at(pc).bytes for pc in sorted(own))).hexdigest() == COMPARATOR_SHA
    sites = set(own)
    for canonical, count in ((QSORT,231),(SHORT,50)):
        child = set(_trace(code,canonical-delta,roots).code)
        listing = "".join(f"{pc:08x} {code.at(pc).bytes.hex()} {code.at(pc).mnemonic} {code.at(pc).op_str}\n"
                          for pc in sorted(child))
        assert len(child) == count and sha256(listing.encode()).hexdigest() == IMAGES[label][canonical]
        sites.update(child)
    selected = dict(address_map={}, entries={f"{pc:x}":pc for pc in roots},
                    instruction_map={f"{pc:x}":pc for pc in sorted(sites)})
    rows, normal, mutations = requests(profile,target)
    image = "1.1" if delta else "1.5"
    returns = execute(dict(image=image,cases=rows),selected,folder/"returns")
    prefixes = {}
    for row, result in zip(rows[:normal+mutations],returns["cases"][:normal+mutations],strict=True):
        if row["id"] >= normal:
            assert row["mutation"]["site"] in result["instructions"]
        elif row["entry"] == target:
            left,right = row["keys"]
            assert result["exit"]["gp"][0] == (1 if left < right else 0xffffffff)
        for pc in result["instructions"]:
            if pc in own and pc not in prefixes:
                prefixes[pc] = dict(row, id=len(rows)+len(prefixes), exit_entry=pc)
    assert prefixes.keys() == own
    interrupted = execute(dict(image=image,cases=list(prefixes.values())),selected,folder/"prefixes")
    request = folder/"requests.json"
    request.write_text(json.dumps([*rows,*prefixes.values()],separators=(",",":")))
    return request, returns["cases"]+interrupted["cases"], dict(image_sha256=pin, entry=hex(target),
        original_body_sha256=COMPARATOR_SHA, prefixes=len(prefixes), ordinary_rows=normal, mutations=mutations,
        real_read_faults=6, real_caller_push_faults=2, hardware_steps=sum(report["single_stepped_original_instructions"]
            for report in (returns,interrupted)), original_instruction_patches=returns["original_instruction_patches"])


def make_driver(scratch):
    source = replace_once(DRIVER.read_text(), '#include "native_tu15_frame_misc_harness.hpp"', '''
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/runtime/native_crt_quick_sort.hpp"
#include "physics/runtime/native_crt_short_sort.hpp"
#include "physics/runtime/native_tu15_crt_signed_row_comparator.hpp"''')
    source = replace_once(source, "native_tu15_crt_string::copy_bounded_bytes<Literal, Image, Stores>(state);", '''
        constexpr auto expected = Image == SourcePhysicsContactImage::TitleUpdate15 ? 0x26cf00u : 0x269460u;
        constexpr auto pc = native_crt_image::Addresses<Image>::crt;
        const auto compare = [](WorldState& child) { native_tu15_crt_signed_row_comparator::run<Literal, Image>(child); };
        const auto route = [&](WorldState& child, std::uint32_t target, std::uint32_t site) {
            if (target != expected || (site != pc(0x32b512u) &&
                std::ranges::none_of(native_crt_qsort_detail::cmp_sites, [&](auto edge) { return site == pc(edge.call_pc); })))
                throw std::runtime_error("Unexpected signed row comparator frame");
            compare(child);
        };
        if (row.at("entry") == expected) compare(state);
        else native_crt_quick_sort::run<Literal, Image>(state,route,[&](WorldState& child) {
            native_crt_short_sort::run<Literal, Image>(child,route);
        });''')
    driver = scratch/"signed_row_comparator_driver.cpp"
    driver.write_text(source)
    return driver


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report", type=Path, required=True)
    parser.add_argument("--compiler", action="append")
    parser.add_argument("--sanitizers", action="store_true")
    args = parser.parse_args()
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    inputs = (HEADER, Path(__file__), DRIVER, *(ROOT / name for name in (
        "src/physics/runtime/native_crt_quick_sort.hpp", "src/physics/runtime/native_crt_short_sort.hpp",
        "src/physics/runtime/native_crt_stack_store.hpp", "tools/validate_native_crt_bounded_utf16.py",
        "tools/validate_native_crt_short_sort.py", "tools/sandbox_first_person_hardware_trace_tu15.cpp")))
    pins = {str(path.relative_to(ROOT)):sha(path) for path in inputs}
    report = dict(passed=False,owned_scratch=str(scratch),inputs=pins,results=[],retained_large_artifacts=[])
    try:
        execute, report["generated_tracer_sha256"] = hardware_with_input_controls(scratch)
        driver = make_driver(scratch)
        report["generated_driver_sha256"] = sha(driver)
        with ThreadPoolExecutor(max_workers=2) as pool:
            futures = {label:pool.submit(original,label,scratch/label,execute) for label in PROFILES}
            corpus = {label:task.result() for label,task in futures.items()}
        report["original"] = {label:data[2] for label,data in corpus.items()}
        for compiler in args.compiler or ["g++","clang++"]:
            binary = scratch/("signed-comparator-"+Path(compiler).name)
            command = [compiler,"-std=c++20","-O2","-fno-fast-math","-Isrc","-Iinclude","-Itests",str(driver),"-o",str(binary)]
            if args.sanitizers:
                command += ["-fsanitize=address,undefined","-fno-sanitize-recover=all","-fno-omit-frame-pointer"]
            compiled = subprocess.run(command,capture_output=True,text=True,timeout=250)
            if compiled.returncode:
                raise ValueError(compiled.stderr[-6000:])
            report["results"].append(dict(compiler=compiler,command=command,
                profiles={label:compare(binary,label,*data[:2]) for label,data in corpus.items()}))
        assert all(sha(ROOT/path) == pin for path,pin in pins.items())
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
