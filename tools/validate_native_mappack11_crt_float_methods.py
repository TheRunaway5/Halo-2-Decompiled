#!/usr/bin/env python3
"""Qualify the registered decimal punctuation, trimming and sign methods against i386."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import random
import struct
import subprocess

from oracle_smg_firing_1_1 import ROOT, Xbe, _Code, _trace
from oracle_sandbox_first_person_hardware_tu15 import execute
from validate_native_crt_descriptor_mode import PROFILES, fixture, sha
from validate_native_mappack11_crt_float_registration import ABI, DRIVER, RETURN


TU_ROOTS = (0x331A65, 0x331ABD, 0x331B08, 0x32B98D, 0x32F05C)
CODE_PINS = {
    "mappack11": (
        "c028278ea5cc39c4b304f580456a5d2ede407d30bed5054cd9a0497f3eac8b16",
        "7ecc861b61c1e1460fbe7de97352adddf16224d7c7478559d8d616a310321b51",
        "19ba3a995edf99afc279eb7ef451be9bff089bd383a9641af19ad55f52da1233",
        "a7b6e36cd26d8859d0d7d02e421bf2840d72e6a73a0e284048d729214f1cd002",
        "1adef9aa0e88a9bbde9e178b11d624a3dcea2b9d5e67101a20d1982d676ad41f"),
    "tu15": (
        "304873651582c11f355300a25c4e6e97f7e07c648895b8f3cf260feb2ce1d62d",
        "9fe3c816fb7a627cf6e9918c0d7839060edfa8ec3d2a28f96dfdbb15b3852006",
        "d5ee66d982beb51b3a2e7cb8b7d5f4f59ec31dd6cc7dcce52a27524232c08f55",
        "7e9b675e407db2806b649195fa97e0e7d2ac3198d34d9fc0705c9577b64dcea6",
        "b3b7bca2bffc04a26bef651d8f0ac2e6c366ce7b914550919a4ee51e8a992500"),
}
DATA = 0x61400030
FLOAT_VALUES = (0, 0x8000000000000000, 1, 0x8000000000000001, 0x000FFFFFFFFFFFFF,
                0x800FFFFFFFFFFFFF, 0x0010000000000000, 0x8010000000000000, 0x3FF0000000000000,
                0xBFF0000000000000, 0x7FEFFFFFFFFFFFFF, 0xFFEFFFFFFFFFFFFF, 0x7FF0000000000000,
                0xFFF0000000000000, 0x7FF8000000000001, 0xFFF8000000000001, 0x7FF0000000000001,
                0xFFF0000000000001)


def collect(label, scratch):
    profile = PROFILES[label]
    path, pin, delta, *_ = profile
    assert sha(path) == pin
    image = Xbe(path)
    code = _Code(image, ".text")
    legacy = label == "mappack11"
    roots = [pc - delta for pc in TU_ROOTS]
    locale, zero = (0x469820, 0x465050) if legacy else (0x46E8E0, 0x46A0F0)
    locale_raw = image.read(locale, 16)
    table, = struct.unpack_from("<I", locale_raw)
    table_raw = image.read(table - 4, 516)
    zero_raw = image.read(zero, 8)
    assert hashlib.sha256(table_raw).hexdigest() == "368d1b56b03730f2affd4e8c1c9f95f206955e3512da5efd549638c4839cea4d"
    assert zero_raw == bytes(8)
    selected, listing_pins = {}, {}
    for entry, count, expected in zip(roots, (36,38,11,19,10), CODE_PINS[label], strict=True):
        instructions = [code.at(pc) for pc in sorted(_trace(code, entry, set(roots)).code)]
        listing = [[f"{ins.address:06x}", ins.bytes.hex(), ins.mnemonic, ins.op_str] for ins in instructions]
        actual = hashlib.sha256(json.dumps(listing).encode()).hexdigest()
        assert len(listing) == count and actual == expected, (label, hex(entry), actual)
        listing_pins[f"{entry:x}"] = actual
        selected.update({f"{ins.address:x}": ins.address for ins in instructions})

    rows = []
    next_id = 0

    def add(group, contents, *, separator=b".", width=1):
        nonlocal next_id
        n = next_id
        next_id += 1
        row = fixture(profile, n, 0, 0, True)
        row.update(entry=roots[group], tu15=not legacy)
        abi = row["entry_abi"]
        abi["gp"][4] += n & 3
        abi["x87_status"] |= (0x0535, 0x4300, 0x4709, 0x0020)[n % 4]
        abi["x87_control_word"] = (0x037F, 0x027F, 0x047F, 0x0C7F)[n % 4]
        stack = abi["gp"][4]
        random_stack = random.Random(n).randbytes(64) + struct.pack("<II", RETURN, DATA)
        if group == 2:
            banks = [(DATA, contents), (zero, zero_raw)]
        else:
            if group == 0:
                contents = contents + b"\0\0"
            else:
                contents = contents + b"\0"
            locale_case = locale_raw[:8] + struct.pack("<I", width) + separator + locale_raw[13:]
            banks = [(DATA-1, b"^" + contents + b"\xcd\xab"),
                     (locale, locale_case), (table-4, table_raw)]
        banks.append((stack-64, random_stack))
        row["initial_banks"] = [dict(address=address, hex=data.hex()) for address,data in banks]
        rows.append(row)

    for separator, width in ((b".",1), (b",",2), (b";",0)):
        for text in (b"e+03", b"E+03", b"12e+03", b"-123E+08", b"678", b"0", b"9E0", b"0?abc"):
            add(0,text,separator=separator,width=width)
    add(0,b"\x80123",separator=b",",width=2)
    add(0,b"1\xff00",separator=b",",width=2)
    for separator in (b".", b","):
        for text in (b"", b"12", b"12.x", b"12.000", b"0.01000", b"12.300e+000",
                     b"-34.000E-008", b"98.0000e9", b"98.405", b"98.", b"00.9e+1"):
            add(1,text.replace(b".",separator),separator=separator)
    for value in FLOAT_VALUES:
        add(2,struct.pack("<Q",value))
    selector = dict(address_map={}, entries={f"{entry:x}":entry for entry in roots}, instruction_map=selected)

    def run(requests, name):
        return execute(dict(image="1.1" if legacy else "1.5", cases=requests), selector, scratch/name)

    complete = run(rows, "complete")
    prefixes = {}
    for case in complete["cases"]:
        for pc in case["instructions"]:
            if pc not in prefixes:
                prefixes[pc] = dict(rows[case["id"]], id=next_id, exit_entry=pc)
                next_id += 1
    assert set(prefixes) == set(selected.values()), [hex(pc) for pc in set(selected.values())-set(prefixes)]
    interrupted = run(list(prefixes.values()), "prefixes")
    return rows + list(prefixes.values()), complete["cases"] + interrupted["cases"], dict(
        original_image_sha256=pin, listing_sha256=listing_pins, original_sites=len(selected),
        native_leaf_sites=85, real_character_child_sites=29, complete_returns=len(rows),
        before_instruction_prefixes=len(prefixes), comparison_inputs=len(rows)+len(prefixes),
        original_steps=complete["single_stepped_original_instructions"]+interrupted["single_stepped_original_instructions"],
        original_instruction_patches=complete["original_instruction_patches"])


def check(label, expected, native):
    delta = PROFILES[label][2]
    dispatch = {0x331A6E-delta:(0x32B98D-delta,0x331A73-delta),
                0x331A89-delta:(0x32F05C-delta,0x331A8E-delta)}
    for case, result in zip(expected,native,strict=True):
        children = [dict(site=pc,target=dispatch[pc][0],return_address=dispatch[pc][1])
                    for pc in case["instructions"] if pc in dispatch]
        values = {key:case["exit"][key] for key in ABI}
        values.update({key:case[key] for key in ("instructions","writes","final_banks")})
        values.update(children=children,faulted=False)
        for key, value in values.items():
            if result[key] != value:
                raise ValueError(f"{label} {case['id']} {case['entry']:x}/{case['exit_entry']:x} {key}: "
                                 f"{result[key]} != {value}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report",type=Path,required=True)
    parser.add_argument("--compiler",default="g++")
    parser.add_argument("--sanitizers",action="store_true")
    args = parser.parse_args()
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    report = dict(passed=False,owned_scratch=str(scratch),retained_large_artifacts=[],profiles={})
    paths = [DRIVER, Path(__file__), ROOT/"src/platform/native_tu15_crt_float_formatters.hpp",
             ROOT/"src/platform/native_tu15_crt_character.hpp",
             ROOT/"tools/oracle_sandbox_first_person_hardware_tu15.py",
             ROOT/"tools/sandbox_first_person_hardware_trace_tu15.cpp"]
    report["inputs"] = {str(path.relative_to(ROOT)):sha(path) for path in paths}
    try:
        binary = scratch/"native-methods"
        command = [args.compiler,"-std=c++20","-fno-fast-math","-O2","-Isrc","-Iinclude","-Itests",
                   str(DRIVER),"-o",str(binary)]
        if args.sanitizers:
            command[1:1] = ["-fsanitize=address,undefined","-fno-sanitize-recover=all","-fno-omit-frame-pointer"]
        report["compile_command"] = command
        subprocess.run(command,check=True,capture_output=True,text=True,timeout=120)
        for label in PROFILES:
            profile_scratch = scratch/label
            profile_scratch.mkdir()
            inputs,expected,metrics = collect(label,profile_scratch)
            fixture_path = profile_scratch/"native-inputs.json"
            fixture_path.write_text(json.dumps(inputs))
            output = subprocess.run([str(binary),str(fixture_path)],check=True,capture_output=True,timeout=120)
            check(label,expected,json.loads(output.stdout))
            report["profiles"][label] = dict(metrics,native_output_sha256=hashlib.sha256(output.stdout).hexdigest())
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
