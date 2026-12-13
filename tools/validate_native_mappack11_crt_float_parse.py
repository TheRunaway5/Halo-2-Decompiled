#!/usr/bin/env python3
"""Compare native registered decimal parse and binary encoding with original i386."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import random
import struct
import subprocess

from generate_crt_float_tu15 import CHARACTER_ENTRIES, ENTRIES
from oracle_sandbox_first_person_hardware_tu15 import execute
from oracle_smg_firing_1_1 import ROOT, Xbe, _Code, _trace
from validate_native_crt_descriptor_mode import PROFILES, fixture, sha
from validate_native_mappack11_crt_float_registration import ABI, DRIVER, RETURN


ENTRY = 0x331B22
DATA, RESULT = 0x61400020, 0x61500030
ENTRY_PINS = {
    "tu15": "5f87882f9cf9264b0359023ecdbfb4021440d1d8803076d784d5336db7691ff9",
    "mappack11": "d817e4d13e3719d84c51e4cb6d4f9369f03e69a66759144ae85d0bd697ad9936",
}
CLASSIFIER_CALLS = (0x332FBE, 0x33302D, 0x33308C, 0x333170, 0x3331B8)
VALUES = (
    b"", b" ", b"\t +009.500rest", b"+0", b"-0", b"00", b"00005", b".5", b"-.05", b".0000000005", b".0",
    b"1.", b"9.9999", b"1.50E+03", b"1e-03", b"1D-03", b"-1d+77", b"0e+2", b"1e000009", b"1e-0009",
    b"1e-0000", b"2e", b"2e+", b"2e-", b"2eX", b"1_0500", b"12,34000", b"99.99999999999999999999999999999999999",
    b"1.000000059604644775390625", b"1.000000059604644775390624", b"1.000000059604644775390626",
    b"1.00000000000000011102230246251565404", b"1.000000000000000111023", b"16777217", b"9007199254740993",
    b"9e99999", b"9e-99999", b"0e+99999", b"1e-5100", b"1e5100", b"1e309", b"-1e309", b"1e-325", b"5e-324",
    b"2.2250738585072014e-308", b"2.22507385850720e-308", b"-2.22507385850721e-308", b"1.7976931348623157e308",
    b"1.7976931348623159e308", b"1.17549435e-38", b"1.1754942e-38", b"1.401298464324817e-45", b"2.80259693e-45",
    b"3.4028234663852886e38", b"3.402823566e38", b"-3.4028237e38", b"nan", b"inf", b"-infinity", b"+garbage",
    b"1e\xff", b"1\xfe.4", b"\xff23", b"+x", b"1.\x80x",
)


def compare_profile(label, scratch, binary):
    profile = PROFILES[label]
    path, pin, delta, *_ = profile
    assert sha(path) == pin
    image = Xbe(path)
    code = _Code(image, ".text")
    entry = ENTRY - delta
    universe = {pc-delta for pc in ENTRIES+tuple(CHARACTER_ENTRIES)}
    closures = {}
    pending = [entry]
    while pending:
        address = pending.pop()
        if address in closures:
            continue
        traced = closures[address] = _trace(code,address,universe)
        pending.extend(target for _,target,_ in traced.sites)
        assert set(pending) <= universe
    sites = {pc for body in closures.values() for pc in body.code}
    assert len(sites) == 1226 and len(closures) == 21
    listing = {}
    for address, body in sorted(closures.items()):
        rows = [[f"{pc:06x}", code.at(pc).bytes.hex(), code.at(pc).mnemonic, code.at(pc).op_str]
                for pc in sorted(body.code)]
        listing[f"{address:x}"] = hashlib.sha256(json.dumps(rows).encode()).hexdigest()
    assert listing[f"{entry:x}"] == ENTRY_PINS[label]
    selector = dict(address_map={}, entries={f"{entry:x}":entry},instruction_map={f"{pc:x}":pc for pc in sites})
    locale, descriptors = (0x469820,0x469E6C) if delta else (0x46E8E0,0x46EF2C)
    locale_data = image.read(locale,16)
    classes, = struct.unpack_from("<I",locale_data)
    table_data = image.read(classes-4,516)
    phases = 0x3332CC-delta
    phase_data = image.read(phases,48)
    assert len(set(struct.unpack("<12I",phase_data))) == 12
    original_banks = [(classes-4,table_data),(descriptors,image.read(descriptors,0x328)),(phases,phase_data)]

    def make(n, width, value, separator, mb_width):
        row = fixture(profile,n,0,0,True)
        row.update(entry=entry,tu15=not delta,width_argument=width)
        abi = row["entry_abi"]
        abi["gp"][4] += n & 3
        abi["eflags"] &= ~0x400
        abi["x87_status"] |= (0x0535,0x4300,0x4709,0x0020)[n % 4]
        stack = abi["gp"][4]
        rng = random.Random(n)
        stack_data = rng.randbytes(0x300) + struct.pack("<4I",RETURN,width,RESULT,DATA)
        locale_case = locale_data[:8] + struct.pack("<I",mb_width) + separator + locale_data[13:]
        banks = [(stack-0x300,stack_data),(DATA-1,b"^"+value+b"\0\0\xcd\xab"),
                 (RESULT-8,rng.randbytes(24)),(locale,locale_case),*original_banks]
        row["initial_banks"] = [dict(address=address,hex=raw.hex()) for address,raw in banks]
        return row

    cases = []
    for width in (0,1):
        for i,value in enumerate(VALUES):
            cases.append(make(len(cases),width,value,b".",1 if i%3==0 else 2))
    for width in (0,0xFFFFFFFF,0x80000000):
        for value in (b"-0,150e+4",b"00,125",b"1.5",b",2E3",b"1,00\xff",b"8,5E-400"):
            cases.append(make(len(cases),width,value,b",",2))

    def run(rows, name):
        return execute(dict(image="1.1" if delta else "1.5",cases=rows),selector,scratch/name)

    completed = run(cases,"returns")
    stops = set(closures) | set(closures[entry].code)
    prefixes, observed = {}, set()
    for case in completed["cases"]:
        observed.update(case["instructions"])
        for pc in case["instructions"]:
            if pc in stops and pc not in prefixes:
                prefixes[pc] = dict(cases[case["id"]],id=len(cases)+len(prefixes),exit_entry=pc)
    assert set(closures[entry].code) <= prefixes.keys()
    interrupted = run(list(prefixes.values()),"prefixes")
    inputs = scratch/"native-inputs.json"
    inputs.write_text(json.dumps(cases+list(prefixes.values())))
    native = subprocess.run([str(binary),str(inputs)],check=True,capture_output=True,timeout=120)
    for case,actual in zip(completed["cases"]+interrupted["cases"],json.loads(native.stdout),strict=True):
        expected = {key:case["exit"][key] for key in ABI}
        expected.update({key:case[key] for key in ("instructions","writes","final_banks")})
        expected.update(faulted=False,children=[dict(site=pc,target=0x32F05C-delta,return_address=pc+5)
            for pc in case["instructions"] if pc+delta in CLASSIFIER_CALLS])
        for key,value in expected.items():
            if actual[key] != value:
                if key in ("instructions","writes","final_banks"):
                    mismatch = next(((i,b,a) for i,(b,a) in enumerate(zip(actual[key],value)) if b!=a),None)
                    if mismatch:
                        value,actual[key]=(len(value),mismatch[0],str(mismatch[2])[:250]), (len(actual[key]),mismatch[0],str(mismatch[1])[:250])
                    else:
                        value,actual[key]=(len(value),value[-3:]), (len(actual[key]),actual[key][-3:])
                raise ValueError(f"{label} {case['id']} stop {case['exit_entry']:x} {key}: {actual[key]} != {value}")
    return dict(original_image_sha256=pin, source_entry=f"{entry:x}", original_functions=len(closures),
                total_original_sites=len(sites), observed_sites=len(observed), complete_returns=len(cases),
                binary32_returns=sum(case["width_argument"]==0 for case in cases),
                binary64_returns=sum(case["width_argument"]!=0 for case in cases),
                exact_root_and_child_prefixes=len(prefixes), missing_child_entries=[f"{pc:x}" for pc in sorted(stops-prefixes.keys())],
                genuine_classifier_calls=sum(pc+delta in CLASSIFIER_CALLS for case in completed["cases"] for pc in case["instructions"]),
                original_steps=completed["single_stepped_original_instructions"]+interrupted["single_stepped_original_instructions"],
                listing_sha256=listing, original_instruction_patches=completed["original_instruction_patches"],
                unvisited_addresses=[f"{pc:x}" for pc in sorted(sites-observed)],
                native_output_sha256=hashlib.sha256(native.stdout).hexdigest())


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--report",type=Path,required=True)
    p.add_argument("--compiler",default="g++")
    p.add_argument("--sanitizers",action="store_true")
    args = p.parse_args()
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    report = dict(passed=False,owned_scratch=str(scratch),retained_large_artifacts=[],profiles={})
    paths = [DRIVER,Path(__file__),ROOT/"src/platform/native_mappack11_crt_float_parse.hpp",
             ROOT/"src/platform/native_tu15_crt_character.hpp",*sorted((ROOT/"src/platform").glob("native_tu15_crt_float_*.hpp"))]
    report["inputs"] = {str(path.relative_to(ROOT)):sha(path) for path in paths}
    try:
        binary = scratch/"native-parse"
        command = [args.compiler,"-std=c++20","-fno-fast-math","-O2","-Isrc","-Iinclude","-Itests",str(DRIVER),"-o",str(binary)]
        if args.sanitizers:
            command[1:1] = ["-fsanitize=address,undefined","-fno-sanitize-recover=all","-fno-omit-frame-pointer"]
        report["compile_command"]=command
        subprocess.run(command,check=True,capture_output=True,text=True,timeout=120)
        for label in ("mappack11","tu15"):
            folder = scratch/label
            folder.mkdir()
            report["profiles"][label] = compare_profile(label,folder,binary)
        assert report["inputs"] == {str(path.relative_to(ROOT)):sha(path) for path in paths}
        report["passed"] = True
    except Exception as failure:
        report["error"] = str(failure)
        if getattr(failure,"stderr",None):
            stderr = failure.stderr if isinstance(failure.stderr,str) else failure.stderr.decode(errors="replace")
            report["stderr"] = stderr[-12000:]
        raise
    finally:
        args.report.parent.mkdir(parents=True,exist_ok=True)
        args.report.write_text(json.dumps(report,indent=2)+"\n")


if __name__ == "__main__":
    main()
