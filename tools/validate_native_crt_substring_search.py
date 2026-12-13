#!/usr/bin/env python3
"""Compare original substring search and its shared single-byte scan on i386."""

import argparse
from concurrent.futures import ThreadPoolExecutor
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
from validate_native_crt_short_sort import PROFILES, fixture


HEADER = ROOT / "src/physics/runtime/native_crt_substring_search.hpp"
PROVIDER = ROOT / "src/gameplay/multiplayer/source_multiplayer_engines_tu15_generated.cpp"
ENTRY, RETURN, DATA, NEEDLE, GUARD = 0x32B8C0,0x63000000,0x62102000,0x62103000,0x62201000
RAW_PIN = "98d82683bbadb1bab4d3cb6a72ba72bf5be7cd4bb745027067bda9365c897e47"
PINS = {"tu15": "65c43a9827b407aa8fdbb9e67e70ad4af9380a4177d528b346325cbd5e66388a",
        "mappack11": "af098e07661e9a1b4976c25fcfb4efb69edbd809870a809568a0746d81fe5907"}


def sha(path):
    return sha256(path.read_bytes()).hexdigest()


def source_pins():
    source = PROVIDER.read_text()
    prepared,_ = specialize(source)
    original,selected = (body(text,"32b8c0",complete_cfg=True) for text in (source,prepared))
    assert digest(original) == RAW_PIN
    assert len(set(re.findall(r"instruction\(0x([0-9a-f]+)u\)",original[0]))) == 153
    assert source.count("case 0x32b8c0u:run_32b8c0(s);break;") == 1
    assert source.count("run_32b8c0(s);") == 3
    return dict(provider_sha256=sha(PROVIDER),raw_body_sha256=RAW_PIN,
                prepared_body_sha256=digest(selected),prepared_provider_sha256=sha256(prepared.encode()).hexdigest())


def fixtures(profile):
    delta = profile[2]
    rows = []

    def add(haystack, needle, *, skew=0, pointer=None, second=None, expected=None):
        index = len(rows)
        row = fixture(profile,index,0,0,True)
        stack = row["entry_abi"]["gp"][4]
        rng = random.Random(ENTRY+index)
        first = DATA+skew if pointer is None else pointer
        second = NEEDLE if second is None else second
        if expected is None:
            at = haystack.split(b"\0",1)[0].find(needle.split(b"\0",1)[0])
            expected = first+at if at >= 0 else 0
        banks = [(stack-96,rng.randbytes(96)+b"".join(map(word,(RETURN,first,second)))+bytes(16)),
                 (first,haystack+bytes(1)+rng.randbytes(7)),(second,needle+bytes(4)),
                 (GUARD-64,rng.randbytes(64))]
        row.update(entry=ENTRY-delta,expected=expected,initial_banks=[dict(address=at,hex=bank.hex()) for at,bank in banks])
        rows.append(row)
        return row

    for skew in range(4):
        for index in range(17):
            add(b"~"*index+b"q"+b"~"*(17-index),b"q",skew=skew)
            add(b"~"*index+b"\0q"+b"~"*(16-index),b"q",skew=skew)
            add(b"~"*index+b"\0\x80"+b"~"*(16-index),b"\x80",skew=skew)
        for hay,needle in ((b"",b""),(b"x",b""),(b"",b"a"),(b"",b"aa"),(b"z",b"y"),(b"z",b"za"),
                           (b"ab",b"ab"),(b"abc",b"abc"),(b"abcd",b"abce"),(b"abceabcd",b"abcd"),
                           (b"aaaaaaab",b"aaab"),(b"abababab",b"ababab"),(b"abxabc",b"abc"),
                           (b"aab",b"ab"),(b"azab",b"ab"),(b"zzabxyzabc",b"abc"),
                           (b"xxxabcdabc",b"abcdabc"),(b"\x80\x81\xff\x80",b"\x81\xff"),
                           (b"aaa\x80\x80\xff",b"q"),(b"\x80~~~\x80~~~\x80~~~",b"\x01"),
                           (b"~q~\xf1~~\x90",b"q"),(b"~~~\xf1~~~\x80~q",b"q")):
            add(hay,needle,skew=skew)
    rng = random.Random(0x32b8c0)
    alphabet = (1,2,7,17,33,93,127,128,129,255)
    for index in range(60):
        hay = bytes(rng.choice(alphabet) for _ in range(3+rng.randrange(62)))
        if index % 2:
            needle = bytes(rng.choice(alphabet) for _ in range(rng.randrange(8)))
        else:
            start = rng.randrange(len(hay))
            needle = hay[start:start+1+rng.randrange(9)]
        add(hay,needle,skew=index%4)
    normal = len(rows)

    for hay, needle, site, gp in (
        (b"abcabcd",b"abcd",0x32B90A,[[1,NEEDLE+1]]),
        (b"xxabc",b"abc",0x32B8E3,[[0,ord('a')]]),
        (b"q000",b"q",0x32BB6A,[[2,DATA+8]]),
        (b"q000",b"q",0x32BB6D,[[0,ord('d')]]),
        (b"a",b"q",0x32BB4C,[[0,0x81010100]]),
        (b"qq",b"q",0x32BAF6,[[0,ord('r')]]),
    ):
        row = add(hay,needle)
        row.update(expected=None,mutation=dict(site=site-delta,gp=gp))

    # The carry-bit detector can nominate a word with no match or NUL after
    # live mutation of the word. Retain safe continuation bytes too.
    row = add(b"qaabzaaa",b"q")
    row.update(expected=DATA+4,mutation=dict(site=0x32BB6A-delta,gp=[],words=[[DATA,0x6c626363],[DATA+4,0x61616171]]))
    row = add(b"aaaa",b"q")
    row.update(expected=None,mutation=dict(site=0x32BB53-delta,gp=[]),exit_entry=0x32BB55-delta)
    mutations = len(rows)-normal

    for hay,needle,site,address,width,write,gp in (
        (b"a",b"",0x32B8C0,GUARD,4,False,[[4,GUARD-8]]),
        (b"a",b"a",0x32B8C4,GUARD,4,True,[[4,GUARD+4]]),
        (b"ab",b"ab",0x32B8C7,GUARD,1,False,[[1,GUARD]]),
        (b"ab",b"ab",0x32B8D1,GUARD,1,False,[[1,GUARD-1]]),
        (b"ab",b"ab",0x32B8DE,GUARD,1,False,[[7,GUARD]]),
        (b"ab",b"ab",0x32B8FE,GUARD,1,False,[[6,GUARD]]),
        (b"abc",b"abc",0x32B90A,GUARD,1,False,[[1,GUARD-2]]),
        (b"abcd",b"abcd",0x32B921,GUARD,1,False,[[6,GUARD+1]]),
        (b"q",b"q",0x32BAF6,GUARD,4,True,[[4,GUARD+4]]),
        (b"q",b"q",0x32BB28,GUARD,4,False,[[2,GUARD-2]]),
        (b"q",b"q",0x32BB6A,GUARD,4,False,[[2,GUARD+4]]),
    ):
        row = add(hay,needle)
        row.update(exit_entry=site-delta,fault=dict(instruction=site-delta,address=address,width=width,write=write),
                   mutation=dict(site=site-delta,gp=gp))
    return rows,normal,mutations


def physical(label, folder, execute):
    profile = PROFILES[label]
    path,pin,delta = profile[:3]
    assert sha(path) == pin
    root = ENTRY-delta
    code = _Code(Xbe(path),".text")
    sites = set(_trace(code,root,{root}).code)
    tape = "".join(f"{pc:08x} {code.at(pc).bytes.hex()} {code.at(pc).mnemonic} {code.at(pc).op_str}\n"
                   for pc in sorted(sites))
    assert len(sites) == 153 and sha256(tape.encode()).hexdigest() == PINS[label]
    assert code.at(0x32B934-delta).operands[0].imm == 0x32BAF6-delta
    selected = dict(address_map={},entries={f"{root:x}":root},instruction_map={f"{pc:x}":pc for pc in sorted(sites)})
    rows,normal,mutations = fixtures(profile)
    image = "1.5" if label == "tu15" else "1.1"
    original = execute(dict(image=image,cases=rows),selected,folder/"returns")
    prefixes = {}
    for row,result in zip(rows[:normal+mutations],original["cases"][:normal+mutations],strict=True):
        if row["expected"] is not None:
            assert result["exit"]["gp"][0] == row["expected"], (row["id"],row["expected"],result["exit"]["gp"][0])
        if row["id"] >= normal:
            assert row["mutation"]["site"] in result["instructions"], (row["id"],row["mutation"])
        for pc in result["instructions"]:
            if pc not in prefixes:
                prefixes[pc] = dict(row,id=len(rows)+len(prefixes),exit_entry=pc)
    assert prefixes.keys() == sites, [hex(pc+delta) for pc in sorted(sites-prefixes.keys())]
    stopped = execute(dict(image=image,cases=list(prefixes.values())),selected,folder/"prefixes")
    request = folder/"requests.json"
    request.write_text(json.dumps([*rows,*prefixes.values()],separators=(",",":")))
    return request,original["cases"]+stopped["cases"],dict(image_sha256=pin,entry=hex(root),
        listing_sha256=PINS[label],ordinary=normal,mutations=mutations,genuine_page_faults=len(rows)-normal-mutations,
        interrupted_prefixes=len(prefixes),original_instruction_patches=original["original_instruction_patches"],
        original_steps=sum(run["single_stepped_original_instructions"] for run in (original,stopped)))


def make_driver(scratch):
    text = replace_once(DRIVER.read_text(),'#include "native_tu15_frame_misc_harness.hpp"','''
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/runtime/native_crt_substring_search.hpp"''')
    text = replace_once(text,'native_tu15_crt_string::copy_bounded_bytes<Literal, Image, Stores>(state);',
                        'native_crt_substring_search::run<Literal, Image>(state);')
    path = scratch/"substring_search_driver.cpp"
    path.write_text(text)
    return path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report",type=Path,required=True)
    parser.add_argument("--compiler",action="append")
    parser.add_argument("--sanitizers",action="store_true")
    args = parser.parse_args()
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    inputs = (HEADER,PROVIDER,DRIVER,Path(__file__),*(ROOT/name for name in (
        "src/physics/runtime/native_crt_stack_store.hpp", "src/physics/runtime/native_tu15_object_tick.hpp",
        "tools/validate_native_crt_short_sort.py", "tools/validate_native_crt_bounded_utf16.py",
        "tools/sandbox_first_person_hardware_trace_tu15.cpp")))
    pins = {str(path.relative_to(ROOT)):sha(path) for path in inputs}
    report = dict(passed=False,owned_scratch=str(scratch),inputs=pins,retained_large_artifacts=[],results=[])
    try:
        report["binding_pins"] = source_pins()
        execute,report["tracer_sha256"] = hardware_with_input_controls(scratch)
        driver = make_driver(scratch)
        report["generated_driver_sha256"] = sha(driver)
        with ThreadPoolExecutor(max_workers=2) as pool:
            work = {label:pool.submit(physical,label,scratch/label,execute) for label in PROFILES}
            data = {label:task.result() for label,task in work.items()}
        report["original"] = {label:result[2] for label,result in data.items()}
        for compiler in args.compiler or ["g++","clang++"]:
            binary = scratch/("substring-search-"+Path(compiler).name)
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
