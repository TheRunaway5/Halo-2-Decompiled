#!/usr/bin/env python3
"""Compare the original CRT divide prologue's first stack store on i386."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import subprocess

from generate_physics_live_support_tu15 import complete_body
from oracle_smg_firing_1_1 import ROOT, Xbe, _Code
from validate_native_crt_bounded_string import DRIVER
from validate_native_crt_bounded_utf16 import compare, hardware_with_input_controls, replace_once, word
from validate_native_tu15_crt_divide import HEADER, MULTIPLY_HEADER, MULTIPLY_PINS, PROFILES, SIGNED_HEADER, SIGNED_PINS, fixture


GUARD, REDIRECT = 0x62201000, 0x62200040
HELPERS = {
    "quotient-remainder": (0x3322a0, 0x3322a0, 0x3322a1, 6, 58, HEADER, "divide_unsigned_64"),
    "quotient-only": (0x32ae00, 0x32ae00, 0x32ae01, 3, 43, HEADER, "quotient_unsigned_64"),
    "signed-quotient": (0x32ae70, 0x32ae70, 0x32ae71, 7, 70, SIGNED_HEADER, "quotient_signed_64"),
    "multiply-low": (0x32acd0, 0x32ace9, 0x32acea, 3, 19, MULTIPLY_HEADER, "multiply_low_64"),
}


def sha(path):
    return sha256(path.read_bytes()).hexdigest()


def cases(delta, entry, push, next_site, register):
    entry -= delta
    push -= delta
    rows = []

    def add(name, *, gp=None, fault=None, stop=None):
        row = fixture(len(rows), entry, 0x12345678ab8291, 37)
        row["name"] = name
        row["initial_banks"].append(dict(address=GUARD-32, hex=(b"\x97"*32).hex()))
        if gp is not None:
            row["mutation"] = dict(site=push, gp=gp)
        if stop is not None:
            row.update(exit_entry=stop-delta)
        if fault is not None:
            row.update(exit_entry=push, fault=dict(instruction=push, address=fault, width=4, write=True))
        rows.append(row)
        return row

    add("normal return")
    add("first push save", stop=next_site)
    for pointer in (GUARD+4, GUARD+1):
        add("unmapped page" if pointer == GUARD+4 else "cross-page store", gp=[[4, pointer]], fault=GUARD)
    row = add("redirected successful save", gp=[[4, REDIRECT+4], [register, 0xabcdf742]], stop=next_site)
    row["initial_banks"].append(dict(address=REDIRECT, hex=word(0x12349876).hex()))
    return rows


def physical(label, folder, execute, helper):
    path, pin, delta, listing_pins = PROFILES[label]
    source_entry, push, next_site, register, site_count, _, _ = HELPERS[helper]
    listing_pin = {"multiply-low": MULTIPLY_PINS, "signed-quotient": SIGNED_PINS}.get(helper)
    listing_pin = listing_pin[label] if listing_pin else listing_pins[helper == "quotient-only"]
    assert sha(path) == pin
    entry = source_entry-delta
    code = _Code(Xbe(path), ".text")
    sites = sorted(complete_body(code, entry).code)
    listing = "".join(f"{pc:08x} {code.at(pc).bytes.hex()} {code.at(pc).mnemonic} {code.at(pc).op_str}\n"
                      for pc in sites)
    assert len(sites) == site_count and sha256(listing.encode()).hexdigest() == listing_pin
    assert code.at(push-delta).bytes == bytes([0x50+register])
    selected = dict(address_map={}, entries={f"{entry:x}": entry}, instruction_map={f"{pc:x}": pc for pc in sites})
    rows = cases(delta, source_entry, push, next_site, register)
    original = execute(dict(image="1.1" if delta else "1.5", cases=rows), selected, folder / "original")
    for row, result in zip(rows, original["cases"], strict=True):
        if "fault" in row:
            assert result["exit"]["gp"][4] == row["mutation"]["gp"][0][1]
            assert result["writes"] == [] and result["final_banks"] == row["initial_banks"]
    expected = original["cases"][-1]
    assert expected["exit"]["gp"][4] == REDIRECT and expected["writes"] == [dict(
        instruction=push-delta, address=REDIRECT, before=word(0x12349876).hex(), written=word(0xabcdf742).hex())]
    requests = folder / "requests.json"
    requests.write_text(json.dumps(rows, separators=(",", ":")))
    return requests, original["cases"], dict(image_sha256=pin, listing_sha256=listing_pin,
        original_instruction_patches=original["original_instruction_patches"], page_faults=2, redirected_successes=1)


def make_driver(scratch, header, kernel):
    source = replace_once(DRIVER.read_text(), '#include "native_tu15_frame_misc_harness.hpp"', f'''
#include "native_tu15_frame_misc_harness.hpp"
#include "{header.removeprefix('src/')}"''')
    source = replace_once(source, 'native_tu15_crt_string::copy_bounded_bytes<Literal, Image, Stores>(state);',
                          f'native_tu15_crt_integer::{kernel}<Literal, Image>(state);')
    path = scratch / "divide_stack_driver.cpp"
    path.write_text(source)
    return path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report", type=Path, required=True)
    parser.add_argument("--compiler", action="append")
    parser.add_argument("--sanitizers", action="store_true")
    parser.add_argument("--helper", choices=HELPERS, default="quotient-remainder")
    args = parser.parse_args()
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    header, kernel = HELPERS[args.helper][-2:]
    sources = (ROOT / HEADER, ROOT / header, Path(__file__), DRIVER, ROOT / "src/physics/runtime/native_crt_stack_store.hpp",
               ROOT / "tools/validate_native_crt_bounded_utf16.py", ROOT / "tools/validate_native_tu15_crt_divide.py")
    pins = {str(path.relative_to(ROOT)): sha(path) for path in sources}
    report = dict(passed=False, helper=args.helper, source_sha256=pins, results=[], owned_scratch=str(scratch),
                  retained_large_artifacts=[])
    try:
        execute, report["generated_tracer_sha256"] = hardware_with_input_controls(scratch)
        driver = make_driver(scratch, header, kernel)
        report["generated_driver_sha256"] = sha(driver)
        with ThreadPoolExecutor(max_workers=2) as pool:
            work = {label: pool.submit(physical, label, scratch / label, execute, args.helper) for label in PROFILES}
            corpus = {label: task.result() for label, task in work.items()}
        report["original"] = {label: data[2] for label, data in corpus.items()}
        for compiler in args.compiler or ["g++", "clang++"]:
            binary = scratch / ("divide-stack-" + Path(compiler).name)
            command = [compiler, "-std=c++20", "-O2", "-fno-fast-math", "-Isrc", "-Iinclude", "-Itests", str(driver),
                       "-o", str(binary)]
            if args.sanitizers:
                command += ["-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-fno-omit-frame-pointer"]
            subprocess.run(command, check=True, capture_output=True, text=True, timeout=210)
            report["results"].append(dict(compiler=compiler, command=command,
                profiles={label: compare(binary, label, *data[:2]) for label, data in corpus.items()}))
        assert all(sha(ROOT / path) == pin for path, pin in pins.items())
        report["passed"] = True
    except Exception as error:
        report["error"] = repr(error)
        if isinstance(error, subprocess.CalledProcessError) and error.stderr:
            report["diagnostics"] = error.stderr[-4000:]
        raise
    finally:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2, sort_keys=True) + "\n")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
