#!/usr/bin/env python3
"""Compare MapPack11 float registration and the complete constructor with unchanged i386."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import random
import struct
import subprocess

from oracle_smg_firing_1_1 import ROOT, Xbe, _Code, _trace
from validate_native_crt_bounded_utf16 import hardware_with_input_controls
from validate_native_crt_descriptor_mode import PROFILES, fixture, sha


REGISTER, CONSTRUCT, FINISH, INITIALIZE = 0x329050, 0x329088, 0x329099, 0x32B1F3
RETURN = 0x63000000
SLOTS = 0x469BC0
METHODS = (0x32E2A0, 0x32DF4D, 0x32DFB2, 0x32DEF5, 0x32DF98, 0x32E2A0)
LISTINGS = {
    REGISTER: (8, "a9d524f14a8a1b90718335c8cc0c6d1b6ce08bf8d5301fbc6f49512e0fdacf43"),
    CONSTRUCT: (6, "8519ef2fe5d8d9f3c4ed9ae0c1a9d0c7238507e268d2eb726ced8b8ca026de9a"),
    INITIALIZE: (6, "61df32c6ff584b84cec78fcd2f0e7cc45ac6419419c23114576b6ca358aec240"),
    0x327898: (8, "3ef14aba4a5ef0c6082788f7c50bdf83d291d41e3c4395c47555e5245f933410"),
    0x327866: (22, "2f74f8faf86930f04ee4bba59793de3716fdae272fea125c37f8845785cf74a6"),
    0x3276FC: (55, "879561a5fc07a5c69e9291a4d20eb82714fbb1512f149721eba404b6e2d32049"),
    0x32778E: (49, "247e5e0263af33566a8835bf431db984e5d94596abdd6681fbfbfbfdd98b1dba"),
}
DRIVER = ROOT / "tests/native_mappack11_crt_float_registration_tests.cpp"
ABI = ("gp", "eflags", "mxcsr", "x87_values", "x87_control_word", "x87_status", "xmm")


def collect_original(scratch):
    profile = PROFILES["mappack11"]
    path, pin, *_ = profile
    assert sha(path) == pin
    image = Xbe(path)
    code = _Code(image, ".text")
    sites = {}
    for entry, (count, expected_hash) in LISTINGS.items():
        instructions = [code.at(pc) for pc in sorted(_trace(code, entry, set(LISTINGS)).code)]
        listing = [[f"{ins.address:06x}", ins.bytes.hex(), ins.mnemonic, ins.op_str] for ins in instructions]
        assert len(listing) == count and hashlib.sha256(json.dumps(listing).encode()).hexdigest() == expected_hash
        sites.update({f"{ins.address:x}": ins.address for ins in instructions})
    selected = dict(address_map={}, entries={f"{entry:x}": entry for entry in LISTINGS}, instruction_map=sites)
    original_data = image.read(SLOTS - 8, 40)
    cold = struct.unpack_from("<6I", original_data, 8)
    assert cold == (0x32F977,) * 6
    warm = original_data[:8] + struct.pack("<6I", *METHODS) + original_data[32:]
    next_id = 0

    def row(entry, stop=RETURN, *, argument=0, repeat=False, mutation=None, fault=None):
        nonlocal next_id
        n = next_id
        next_id += 1
        result = fixture(profile, n, 0, 0, True)
        result.update(entry=entry, exit_entry=stop, native_initialize=True)
        abi = result["entry_abi"]
        abi["gp"][4] += n & 3
        # Include real sticky exceptions, condition bits and live x87 lanes.
        abi["x87_status"] |= (0x0535, 0x4300, 0x4709, 0x0020)[n % 4]
        abi["x87_control_word"] = (0x037F, 0x027F, 0x047F, 0x0C7F)[n % 4]
        abi["mxcsr"] |= n & 0x3F
        stack = abi["gp"][4]
        bank = random.Random(n).randbytes(64) + struct.pack("<II", RETURN, argument)
        result["initial_banks"] = [dict(address=stack-64,hex=bank.hex()),
            dict(address=SLOTS-8,hex=(warm if repeat else original_data).hex())]
        if mutation:
            result["mutation"] = mutation
        if fault:
            result["fault"] = fault
        return result

    def memory_fault(entry, pc, sp, address, write):
        return row(entry, pc, mutation=dict(site=pc, gp=[[4,sp]]),
                   fault=dict(instruction=pc,address=address,width=4,write=write))

    entries = [row(REGISTER, repeat=i % 2 == 1) for i in range(12)]
    skipped = [row(CONSTRUCT, repeat=i % 2 == 1) for i in range(12)]
    taken = [row(CONSTRUCT, INITIALIZE, argument=value) for value in (1,2,0x80000000,0xFFFFFFFF)]
    live_eax = [row(REGISTER, mutation=dict(site=pc,gp=[[0,value]]))
                for pc,value in ((0x329055,0x12345678),(0x329082,0xFEDCBA98))]
    faults = [memory_fault(REGISTER,0x329087,4,4,False),
              memory_fault(CONSTRUCT,CONSTRUCT,4,0,True),
              memory_fault(CONSTRUCT,0x32908D,0,4,False),
              memory_fault(CONSTRUCT,0x32909B,4,4,False)]
    faults.append(row(CONSTRUCT, 0x329094, argument=1,
                      mutation=dict(site=0x329094,gp=[[4,4]]),
                      fault=dict(instruction=0x329094,address=0,width=4,write=True)))
    child = [row(CONSTRUCT, FINISH, argument=value) for value in (1,2,0x80000000,0xFFFFFFFF)]
    completed_child = []
    for request in child:
        completed_child.append(dict(request,id=next_id,exit_entry=RETURN))
        next_id += 1
    # Walk the optional branch across all rounding and precision selections.
    for rounding in range(4):
        for precision in range(4):
            for infinity in (0,0x1000):
                request = row(CONSTRUCT,argument=0x100 + rounding * 4 + precision)
                request["entry_abi"]["x87_control_word"] = 0x7f | rounding<<10 | precision<<8 | infinity
                completed_child.append(request)
    direct_decoders = []
    for mode in (0,0x3f,0x137f,0x127f,0x187f,0x1c7f,0x1f7f,0x1471,0x1805,0x0c06):
        request = row(0x3276FC)
        request["entry_abi"]["gp"][3] = 0xA1950000 | mode
        direct_decoders.append(request)
    direct_encoders = []
    for mode in (0,0x1f,0x80000,0xc0101,0x70207,0x5031f,0x3021f,0x20102,0x00203):
        request = row(0x32778E)
        request["entry_abi"]["gp"][3] = mode
        direct_encoders.append(request)
    guarded = []
    assert image.read(0x469448,4) == struct.pack("<I",CONSTRUCT)
    for argument in (0,1):
        request = row(CONSTRUCT,argument=argument)
        request.update(guarded_constructor=True)
        request["initial_banks"].append(dict(address=0x469448,hex=image.read(0x469448,4).hex()))
        guarded.append(request)
    execute, tracer_hash = hardware_with_input_controls(scratch)

    def physical(rows, name):
        return execute(dict(image="1.1",cases=rows),selected,scratch/name)

    requested = entries + skipped + taken + live_eax + faults + child
    returns = requested + completed_child + direct_decoders + direct_encoders + guarded
    original = physical(returns, "original-returns")
    originals = original["cases"][:len(requested)]
    prefixes = {}
    requests_by_id = {request["id"]:request for request in returns}
    native_pcs = set(sites.values())
    for case in original["cases"]:
        if "fault" in case or "mutation" in case:
            continue
        for pc in case["instructions"]:
            key = (case["entry"] if pc >= REGISTER else 0),pc
            if pc in native_pcs and key not in prefixes:
                prefixes[key] = dict(requests_by_id[case["id"]], id=next_id, exit_entry=pc)
                next_id += 1
    assert {pc for _,pc in prefixes} == native_pcs, [hex(pc) for pc in sorted(native_pcs - {pc for _,pc in prefixes})]
    prefixes = list(prefixes.values())

    child_by_id = {case["id"]: case for case in originals if case["id"] in {row["id"] for row in child}}
    suffixes = []
    for case in child_by_id.values():
        assert INITIALIZE in case["instructions"] and case["exit_entry"] == FINISH
        # Resume a genuine original child exit with its complete ABI and bank.
        tail = dict(case, id=next_id, entry=FINISH, exit_entry=RETURN, entry_abi=dict(case["exit"],
                    fs_base=case["entry_abi"]["fs_base"]), initial_banks=case["final_banks"])
        next_id += 1
        suffixes.append(tail)
    assert any(case["exit"]["x87_control_word"] != case["entry_abi"]["x87_control_word"]
               for case in child_by_id.values())
    interrupted = physical(prefixes + suffixes, "original-prefixes-and-suffixes")
    for child_exit, suffix, full in zip(child_by_id.values(), interrupted["cases"][len(prefixes):],
                                        original["cases"][len(requested):len(requested)+len(child)], strict=True):
        assert child_exit["instructions"] + suffix["instructions"] == full["instructions"]
        assert child_exit["writes"] + suffix["writes"] == full["writes"]
        assert suffix["exit"] == full["exit"] and suffix["final_banks"] == full["final_banks"]

    expected = original["cases"] + interrupted["cases"]
    native_inputs = returns + prefixes + suffixes
    assert len(expected) == len(native_inputs)
    native_fixture = scratch / "native-inputs.json"
    native_fixture.write_text(json.dumps(native_inputs))
    metrics = dict(original_image_sha256=pin, original_sites=len(native_pcs),
        registrations=len(entries), original_cold_registrations=len(entries)//2,
        idempotent_registrations=len(entries)//2, zero_argument_constructors=len(skipped),
        nonzero_initializer_entries=len(taken), genuine_original_initializer_returns=len(child_by_id),
        full_original_nonzero_constructors=len(completed_child),
        full_native_nonzero_constructors=len(completed_child), direct_control_decodes=len(direct_decoders),
        direct_control_encodes=len(direct_encoders), guarded_cold_constructors=len(guarded), optional_initializer_sites=140,
        native_continuations_from_original_initializer=len(suffixes), live_eax_mutations=len(live_eax),
        physical_access_faults=len(faults), before_instruction_prefixes=len(prefixes),
        original_steps=original["single_stepped_original_instructions"] + interrupted["single_stepped_original_instructions"],
        expected_initializer_return_cw=sorted({case["exit"]["x87_control_word"] for case in child_by_id.values()}),
        original_instruction_patches=original["original_instruction_patches"], tracer_sha256=tracer_hash,
        listing_sha256={f"{entry:x}": value[1] for entry,value in LISTINGS.items()})
    return native_fixture, expected, metrics


def compare(binary, fixture_path, expected):
    output = subprocess.run([str(binary), str(fixture_path)], capture_output=True, check=True, timeout=120)
    for case, result in zip(expected, json.loads(output.stdout), strict=True):
        expected_children = []
        if 0x329094 in case["instructions"] and not case.get("guarded_constructor") and not ("fault" in case and case["exit_entry"] == 0x329094):
            expected_children = [dict(target=INITIALIZE, site=0x329094, return_address=FINISH)]
        comparisons = {key:case["exit"][key] for key in ABI}
        comparisons.update({key:case[key] for key in ("instructions", "writes", "final_banks")})
        comparisons.update(children=expected_children, faulted="observed_read_fault" in case)
        for key, value in comparisons.items():
            if result[key] != value:
                raise ValueError(f"case {case['id']} {case['entry']:x}/{case['exit_entry']:x} {key}: "
                                 f"{result[key]} != {value}")
    return dict(comparisons=len(expected), native_output_sha256=hashlib.sha256(output.stdout).hexdigest())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report",type=Path,required=True)
    parser.add_argument("--compiler",default="g++")
    parser.add_argument("--sanitizers",action="store_true")
    args = parser.parse_args()
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    report = dict(passed=False,owned_scratch=str(scratch),retained_large_artifacts=[],
                  production_dispatch_changed=False,initializer_is_native=True)
    paths = [DRIVER, Path(__file__), ROOT/"src/platform/native_mappack11_crt_float_registration.hpp",
             ROOT/"src/platform/native_mappack11_crt_float_initialize.hpp",
             ROOT/"src/physics/runtime/native_crt_stack_store.hpp",
             ROOT/"tests/native_tu15_frame_misc_harness.hpp",
             ROOT/"tools/validate_native_crt_bounded_utf16.py",
             ROOT/"tools/oracle_sandbox_first_person_hardware_tu15.py",
             ROOT/"tools/sandbox_first_person_hardware_trace_tu15.cpp"]
    report["inputs"] = {str(path.relative_to(ROOT)): sha(path) for path in paths}
    try:
        native_inputs, expected, metrics = collect_original(scratch)
        report["original"] = metrics
        binary = scratch / "native-crt-registration"
        command = [args.compiler,"-std=c++20","-fno-fast-math","-O2","-Isrc","-Iinclude","-Itests",
                   str(DRIVER),"-o",str(binary)]
        if args.sanitizers:
            command[1:1] = ["-fsanitize=address,undefined","-fno-sanitize-recover=all","-fno-omit-frame-pointer"]
        report["compile_command"] = command
        subprocess.run(command, check=True, capture_output=True, text=True, timeout=120)
        report["native"] = compare(binary, native_inputs, expected)
        assert report["inputs"] == {str(path.relative_to(ROOT)): sha(path) for path in paths}
        report["passed"] = True
    except Exception as failure:
        report["error"] = str(failure)
        if getattr(failure,"stderr",None):
            stderr = failure.stderr if isinstance(failure.stderr,str) else failure.stderr.decode(errors="replace")
            report["stderr"] = stderr[-16000:]
        raise
    finally:
        args.report.parent.mkdir(parents=True,exist_ok=True)
        args.report.write_text(json.dumps(report,indent=2)+"\n")


if __name__ == "__main__":
    main()
