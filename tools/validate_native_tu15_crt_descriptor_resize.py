#!/usr/bin/env python3
"""Compare the native CRT descriptor resize and XAPI frames with physical i386."""

import argparse
from collections import Counter
from hashlib import sha256
from itertools import groupby
import json
import os
from pathlib import Path
import struct
import subprocess

from capstone import x86_const
from generate_physics_live_support_tu15 import complete_body
from oracle_sandbox_first_person_hardware_tu15 import execute
from oracle_smg_firing_1_1 import PIN, Xbe, _Code
from research_mp_sandbox_update_functions import NEW_DEFAULT, NEW_PIN

ROOT = Path(__file__).resolve().parents[1]
TARGETS = {
    "tu15": ((0x3335cd, 103, "19ae9ad0b863314d196e725b64c472dda689f737f0732346f4b4e1f1be5f66e8"),
             (0x2dc2f4, 56, "d946a4be49eca02a5ba1dee6e16b2a8fd890ce4b4dd9f76680840216d18d30b5"),
             (0x333da7, 34, "89d6e6ecbf41179ddfb58ab01f4d905b3294bd7526843278e05a4553ac30d80f"),
             (0x32a660, 27, "bfe304b3bf8124958b671db4d7e9b850a7c094febf788f083a6f2166d75a6157")),
    "mappack11": ((0x32fa5d, 103, "9679d67b118605d1ed75aeeee04e5a27fe9d73fcfa9fb7c8c5484d2cd15584dc"),
                 (0x2d8844, 56, "75e53d56e1a6c78f371aae4a33582394e7f780e2989297e3419a9ea93dc4eca7"),
                 (0x330237, 34, "a95d5e36d618f5d4edf1532f5b7ba854389fcebc71717e5eb0121a88d9fce078"),
                 (0x326af0, 27, "85622455a515858fba4f8f29ab4b97b1f63a185f2874c55f5b679bba7778fd56")),
}
HEADER = "src/physics/runtime/native_tu15_crt_descriptor_resize.hpp"
DRIVER = "tests/native_tu15_crt_descriptor_resize_tests.cpp"


def sha(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def parse_segments(records):
    cursor = 0

    def take(size):
        nonlocal cursor
        result = records[cursor:cursor + size]
        cursor += size
        if len(result) != size:
            raise ValueError("Short native resize comparison stream")
        return result

    def unpack(fmt):
        return struct.unpack(fmt, take(struct.calcsize(fmt)))

    def count():
        return unpack("<I")[0]

    def abi():
        gp, flags = list(unpack("<8I")), count()
        xmm = [f"{int.from_bytes(take(16), 'little'):032x}" for _ in range(8)]
        cw, sw, mxcsr = unpack("<HHI")
        return dict(gp=gp, eflags=flags, xmm=xmm, mxcsr=mxcsr, fs_base=0x61211000,
                    x87_control_word=cw, x87_status=sw, x87_tag=0xffff, x87_values=[])

    while cursor < len(records):
        case, entry, exit_address = unpack("<III")
        before, after = abi(), abi()
        sites = list(unpack(f"<{count()}I"))
        stores = []
        for _ in range(count()):
            pc, address, width = unpack("<III")
            stores.append(dict(instruction=pc, address=address,
                               before=take(width).hex(), written=take(width).hex()))
        initial, final = [], []
        for _ in range(count()):
            address = count()
            initial.append(dict(address=address, hex=take(4096).hex()))
            final.append(dict(address=address, hex=take(4096).hex()))
        yield (dict(id=cursor, entry=entry, exit_entry=exit_address, return_address=0x63000000,
                    exit={}, entry_abi=before, initial_banks=initial),
               dict(case=case, abi=after, sites=sites, stores=stores, banks=final))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--image", choices=TARGETS, required=True)
    parser.add_argument("--compiler", default="g++")
    parser.add_argument("--literal", action="store_true")
    parser.add_argument("--sanitizers", action="store_true")
    parser.add_argument("--report", type=Path, required=True)
    args = parser.parse_args()
    if not os.environ.get("HALO2_TEST_SCRATCH"):
        parser.error("Run through tools/run_test.py")
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    legacy = args.image == "mappack11"
    path = ROOT/"assets/multiplayer-map-pack/demos/update/Updates/default.xbe.03" if legacy else NEW_DEFAULT
    report = dict(passed=False, image=args.image, compiler=args.compiler, literal=args.literal,
                  sanitizers=args.sanitizers, owned_scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    try:
        image_hash = sha(path)
        if image_hash != (PIN if legacy else NEW_PIN):
            raise ValueError("Original CRT resize source image pin changed")
        report["original_image_sha256"] = image_hash
        code = _Code(Xbe(path), ".text")
        effects, listings, entry_sites = {}, {}, {}
        for entry, count, pin in TARGETS[args.image]:
            sites = sorted(complete_body(code, entry).code)
            instructions = [code.at(site) for site in sites]
            listing = "".join(f"{i.address:08x} {i.bytes.hex()} {i.mnemonic} {i.op_str}\n"
                              for i in instructions)
            actual = sha256(listing.encode()).hexdigest()
            if len(sites) != count or actual != pin:
                raise ValueError(f"Original resize body changed at {entry:x}: {len(sites)} {actual}")
            for i in instructions:
                effects[i.address] = i.eflags
            entry_sites[hex(entry)] = set(sites)
            listings[hex(entry)] = dict(sites=count, listing_sha256=actual)
        report["listings"] = listings
        report["source_sha256"] = {p: sha(ROOT/p) for p in (
            HEADER, DRIVER, "src/physics/runtime/native_tu15_crt_descriptor_mode.hpp",
            "src/physics/runtime/native_tu15_stack_probe_abi.hpp", "tools/validate_native_tu15_crt_descriptor_resize.py",
            "tools/oracle_sandbox_first_person_hardware_tu15.py", "tests/native_tu15_frame_misc_harness.hpp")}
        binary = scratch/"resize"
        command = [args.compiler, "-std=c++20", "-O2", "-fno-fast-math",
                   *("-I"+str(ROOT/dir) for dir in ("src", "include", "tests")),
                   str(ROOT/DRIVER), "-o", str(binary)]
        if legacy:
            command += ["-DHALO2_CRT_RESIZE_LEGACY"]
        if args.literal:
            command += ["-DHALO2_CRT_RESIZE_LITERAL"]
        if args.sanitizers:
            command += ["-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-fno-omit-frame-pointer"]
        report["compile_command"] = command
        subprocess.run(command, check=True, timeout=300)
        pairs = list(parse_segments(subprocess.check_output([binary], timeout=90)))
        cases = [case for case, _ in pairs]
        original = execute(dict(image="1.1" if legacy else "1.5", cases=cases),
                           dict(entries={f"{row['entry']:x}": row["entry"] for row in cases},
                                address_map={}, instruction_map={f"{pc:x}": pc for pc in effects}),
                           scratch/"original")
        flags = []
        for flag, mask in (("CF",1),("PF",4),("AF",16),("ZF",64),("SF",128),("DF",1024),("OF",2048)):
            flags.append((mask, getattr(x86_const, f"X86_EFLAGS_UNDEFINED_{flag}", 0),
                          sum(getattr(x86_const, f"X86_EFLAGS_{mode}_{flag}", 0)
                              for mode in ("MODIFY", "SET", "RESET"))))
        observed, calls, completed = set(), Counter(), Counter()
        writes = repeated_steps = observed_probes = unobserved_probes = 0
        composed_probe_sites = set()
        probe_entry = TARGETS[args.image][3][0]
        probe_sites = entry_sites[hex(probe_entry)]
        rep_zero = 0x32fabf if legacy else 0x33362f
        for actual, (case, native) in zip(original["cases"], pairs, strict=True):
            standalone_probe = native["case"] >= 96
            unobserved_probe = standalone_probe and native["case"] < 112
            if standalone_probe and case["entry"] != probe_entry:
                raise ValueError("Standalone stack probe lost its original entry")
            if unobserved_probe:
                if native["sites"]:
                    raise ValueError("Unobserved probe unexpectedly published callbacks")
                unobserved_probes += 1
            elif standalone_probe:
                observed_probes += 1
            else:
                composed_probe_sites.update(probe_sites.intersection(native["sites"]))
            exact_flags = 0xcd5
            for pc in actual["instructions"] if unobserved_probe else native["sites"]:
                for mask, undefined, defined in flags:
                    if effects[pc]&undefined:
                        exact_flags &= ~mask
                    elif effects[pc]&defined:
                        exact_flags |= mask
            ended = actual["exit"]
            context = native["case"], hex(case["entry"]), hex(case["exit_entry"])
            for field in ("gp", "xmm", "mxcsr", "x87_control_word", "x87_status", "x87_values"):
                if ended[field] != native["abi"][field]:
                    raise ValueError((context, field, ended[field], native["abi"][field]))
            if (ended["eflags"]^native["abi"]["eflags"]) & exact_flags:
                raise ValueError((context, "eflags", hex(ended["eflags"]), hex(native["abi"]["eflags"])))
            # The source publishes one callback for REP STOSD. Physical
            # single-step reports each iteration plus the final retirement.
            actual_sites = []
            for pc, group in groupby(actual["instructions"]):
                repetitions = len(list(group))
                if pc == rep_zero:
                    if repetitions != 1025:
                        raise ValueError((context, "REP STOSD steps", repetitions))
                    repeated_steps += repetitions - 1
                    actual_sites.append(pc)
                else:
                    actual_sites.extend([pc]*repetitions)
            for actual_rows, native_rows, label in (
                    ([] if unobserved_probe else actual_sites, native["sites"], "sites"),
                    (actual["writes"], native["stores"], "stores"),
                    (actual["final_banks"], native["banks"], "banks")):
                if actual_rows != native_rows:
                    raise ValueError((context, label, len(actual_rows), len(native_rows),
                                      next((i for i,(a,b) in enumerate(zip(actual_rows,native_rows)) if a!=b), None)))
            observed.update(native["sites"])
            writes += len(native["stores"])
            if case["exit_entry"] == 0x63000000:
                completed[native["case"]] += 1
            elif not standalone_probe:
                calls[hex(case["exit_entry"])] += 1
        root_sites = set().union(*(entry_sites[hex(entry)] for entry, _, _ in TARGETS[args.image][:2]))
        mode_sites = entry_sites[hex(TARGETS[args.image][2][0])]
        missing = {hex(pc) for pc in root_sites-observed}
        if (len(completed) != 96 or max(completed.values()) != 1 or missing or unobserved_probes != 16
                or observed_probes != 16 or len(composed_probe_sites) != 19 or not probe_sites <= observed):
            raise ValueError(f"Resize coverage incomplete: {len(completed)} roots, missing {sorted(missing)}")
        report.update(passed=True, original_returns=len(completed), compared_segments=len(pairs),
                      ordered_stores=writes, rep_zero_iterations=repeated_steps,
                      sites=len(observed), resize_sites=len(observed&root_sites),
                      mode_sites=len(observed & mode_sites), observed_stack_probe_sites=len(observed & probe_sites),
                      composed_stack_probe_sites=len(composed_probe_sites), observed_stack_probe_cases=observed_probes,
                      unobserved_stack_probe_cases=unobserved_probes, external_boundaries=dict(calls))
    except BaseException as error:
        report["error"] = repr(error)
        raise
    finally:
        args.report.write_text(json.dumps(report, indent=2, sort_keys=True)+"\n")


if __name__ == "__main__":
    main()
