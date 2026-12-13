#!/usr/bin/env python3
"""Replay the three wide CRT emitters and their original writer on i386."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import random
import subprocess

from oracle_smg_firing_1_1 import ROOT, Xbe, _Code, _trace
from validate_native_crt_bounded_string import DRIVER
from validate_native_crt_bounded_utf16 import compare, hardware_with_input_controls, replace_once, word
from validate_native_crt_bounded_wide_formatter import ORIGINAL_PINS, PROVIDER, extract_children
from validate_native_crt_descriptor_mode import PROFILES, fixture, sha


HEADER = ROOT / "src/physics/runtime/native_tu15_crt_wide_output.hpp"
CHAR, REPEAT, SPAN = 0x32DA9E, 0x32DAC3, 0x32DAE8
WRITE, WIDE_FLUSH = 0x32BF34, 0x330491
RETURN, STREAM, COUNT, DATA, TEXT, GUARD = 0x63000000, 0x62002000, 0x62003000, 0x62004000, 0x62005000, 0x62201000


def fixtures(profile):
    delta = profile[2]
    rows = []

    def add(entry, remaining, number, *, base=DATA, text=TEXT, value=0xAA0083AB, count=2):
        index = len(rows)
        row = fixture(profile, index, 0, 0, True)
        abi = row["entry_abi"]
        stack = abi["gp"][4]
        rng = random.Random(entry + index)
        abi["gp"][0] = STREAM if entry == CHAR else COUNT
        abi["gp"][1] = text
        abi["gp"][6] = COUNT
        abi["gp"][7] = STREAM
        arguments = (value, number, STREAM) if entry != SPAN else (number,)
        banks = [(stack - 160, rng.randbytes(160) + b"".join(map(word, (RETURN, *arguments))) + bytes(24)),
                 (STREAM, b"".join(map(word, (DATA, remaining, base, 0x42, 0xffffffff))) + bytes(12)),
                 (COUNT, word(count) + rng.randbytes(20)), (DATA, rng.randbytes(48)),
                 (TEXT, bytes.fromhex("220080d7ffffccaa22dd99000000")), (GUARD - 64, rng.randbytes(64))]
        row.update(entry=entry - delta, initial_banks=[dict(address=at, hex=bank.hex()) for at, bank in banks])
        rows.append(row)
        return row

    for entry in (CHAR, REPEAT, SPAN):
        for capacity in (0, 1, 2, 3, 4, 8, 16):
            for count in (0, 1, 4, 0xffffffff):
                add(entry, capacity, count, value=0xABCDBEEF)
                add(entry, capacity, count, base=0, text=0)
    for entry in (CHAR, REPEAT):
        add(entry, 8, 2, value=0x1234ffff)
    add(SPAN, 12, 4, text=TEXT + 1)
    add(SPAN, 0, 0x80000001, base=0, text=0, count=0x7ffffffc)
    add(CHAR, 0, 0, base=0, count=0x7fffffff)
    normal = len(rows)

    for entry, site, registers, writes in (
        (CHAR, 0x32DA9E, [[0, STREAM]], [(STREAM + 8, 0)]),
        (CHAR, 0x32DAC0, [[6, COUNT + 4]], [(COUNT + 4, 47)]),
        (CHAR, 0x32DAB4, [[0, 0x8bcfffff]], []),
        (REPEAT, 0x32DACB, [], []),
        (SPAN, 0x32DB08, [[3, TEXT + 2]], []),
        (SPAN, 0x32DB0B, [[0, 0x07b0d802]], []),
        (SPAN, 0x32DAFE, [[0, 17]], []),
    ):
        row = add(entry, 12, 3, base=0 if site == 0x32DAFE else DATA)
        if entry == REPEAT:
            writes = [(row["entry_abi"]["gp"][4] + 4, 0x89ABC123)]
        row["mutation"] = dict(site=site - delta, gp=registers, words=writes)
    mutations = len(rows) - normal

    for entry, site, address, width, write, registers in (
        (CHAR, 0x32DA9E, GUARD, 1, False, [[0, GUARD - 12]]),
        (CHAR, 0x32DAC0, GUARD, 4, False, [[6, GUARD]]),
        (CHAR, 0x32DAAF, GUARD, 4, True, [[4, GUARD + 4]]),
        (REPEAT, 0x32DAD1, GUARD, 4, False, [[5, GUARD - 12]]),
        (SPAN, 0x32DB08, GUARD, 2, False, [[3, GUARD - 1]]),
        (SPAN, 0x32DB0B, GUARD, 4, True, [[4, GUARD + 4]]),
    ):
        row = add(entry, 12, 3)
        row.update(exit_entry=site - delta, fault=dict(instruction=site - delta, address=address, width=width, write=write),
                   mutation=dict(site=site - delta, gp=registers))
    return rows, normal, mutations


def physical(label, folder, execute, tracer_sha):
    profile = PROFILES[label]
    path, pin, delta = profile[:3]
    assert sha(path) == pin
    code = _Code(Xbe(path), ".text")
    starts = {entry - delta for entry in (CHAR, REPEAT, SPAN, WRITE, WIDE_FLUSH)}
    local, all_sites, listings = set(), set(), {}
    for entry in (CHAR, REPEAT, SPAN, WRITE, WIDE_FLUSH):
        current = sorted(_trace(code, entry - delta, starts).code)
        count, *pins = ORIGINAL_PINS[entry]
        listing = "".join(f"{pc:08x} {code.at(pc).bytes.hex()} {code.at(pc).mnemonic} {code.at(pc).op_str}\n"
                          for pc in current)
        assert len(current) == count and sha256(listing.encode()).hexdigest() == pins[bool(delta)]
        listings[hex(entry - delta)] = dict(sites=count, listing_sha256=pins[bool(delta)])
        if entry in (CHAR, REPEAT, SPAN):
            local.update(current)
        all_sites.update(current)
    selected = dict(address_map={}, entries={f"{pc:x}": pc for pc in starts},
                    instruction_map={f"{pc:x}": pc for pc in sorted(all_sites)})
    rows, normal, mutations = fixtures(profile)
    image = "1.5" if label == "tu15" else "1.1"
    original = execute(dict(image=image, cases=rows), selected, folder / "returns")
    for row, expected in zip(rows[normal:normal+mutations], original["cases"][normal:normal+mutations], strict=True):
        assert row["mutation"]["site"] in expected["instructions"], row["mutation"]
    prefixes = {}
    for observed in original["cases"][:normal]:
        hits = {}
        for pc in observed["instructions"]:
            count = hits.get(pc, 0)
            hits[pc] = count + 1
            if pc in local and count in (0, 1, 2) and (pc, count) not in prefixes:
                prefixes[pc, count] = dict(rows[observed["id"]], exit_entry=pc, before_repeat=count,
                                           id=len(rows) + len(prefixes))
    assert {pc for pc, _ in prefixes} == local, sorted(local - {pc for pc, _ in prefixes})
    interrupted = execute(dict(image=image, cases=list(prefixes.values())), selected, folder / "prefixes")
    request = folder / "requests.json"
    request.write_text(json.dumps(rows + list(prefixes.values()), separators=(",", ":")))
    return request, original["cases"] + interrupted["cases"], dict(image_sha256=pin, roots=listings, returns=normal,
        observer_mutations=mutations, hardware_faults=len(rows)-normal-mutations, interrupted_prefixes=len(prefixes),
        hardware_steps=sum(run["single_stepped_original_instructions"] for run in (original, interrupted)),
        generated_tracer_sha256=tracer_sha, original_instruction_patches=original["original_instruction_patches"])


def driver(scratch):
    extract_children(scratch)
    harness = DRIVER.read_text()
    harness = replace_once(harness, '#include "native_tu15_frame_misc_harness.hpp"', '''#include "native_tu15_frame_misc_harness.hpp"
#include "physics/runtime/native_tu15_crt_wide_output.hpp"
#include "physics/runtime/native_tu15_crt_divide.hpp"
#include "physics/runtime/native_crt_single_byte_widen.hpp"''')
    harness = replace_once(harness, 'using Json = nlohmann::json;', '''using Json = nlohmann::json;
template<SourcePhysicsContactImage Image> void flush_wide_fixture(WorldState&) {
    throw std::runtime_error("Wide output fixture unexpectedly reached byte flush");
}
using namespace halo2::native_tu15_crt_wide_output;
std::uint32_t sign_extend(std::uint32_t value, unsigned width) {
    return frame_misc_harness::sign_extend(value, width);
}
#include "original_wide_formatter_children.inc"''')
    harness = replace_once(harness, 'native_tu15_crt_string::copy_bounded_bytes<Literal, Image, Stores>(state);', '''
        constexpr auto pc = native_crt_image::Addresses<Image>::crt;
        const auto character = [](WorldState& child) { emit_character<Literal, Image>(child, run_wide_fixture_32bf34<Image>); };
        const auto entry = row.at("entry").get<std::uint32_t>();
        if (entry == pc(0x32da9eu)) character(state);
        else if (entry == pc(0x32dac3u)) emit_repeat<Literal, Image>(state, character);
        else if (entry == pc(0x32dae8u)) emit_span<Literal, Image>(state, character);
        else throw std::runtime_error("Unexpected wide output fixture entry");''')
    path = scratch / "wide_output_driver.cpp"
    path.write_text(harness)
    return path


def rmw_oracle(tracer, script):
    # An unmapped read-modify-write operand prevents both halves from
    # retiring, even when Capstone lists a read and a write at that address.
    tracer = replace_once(tracer, 'if(declared(p,w.width,true)){expected_operand=true;continue;}',
        'if(declared(p,w.width,true) || (expected_operand && declared(p,w.width,false)))'
        '{expected_operand=true;continue;}')
    return tracer, script


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report", type=Path, required=True)
    parser.add_argument("--compiler", action="append")
    parser.add_argument("--sanitizers", action="store_true")
    args = parser.parse_args()
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    paths = (HEADER, Path(__file__), DRIVER, PROVIDER, ROOT / "src/physics/runtime/native_crt_stack_store.hpp",
             ROOT / "tools/validate_native_crt_bounded_wide_formatter.py", ROOT / "tools/validate_native_crt_bounded_utf16.py")
    inputs = {str(path.relative_to(ROOT)): sha(path) for path in paths}
    report = dict(passed=False, inputs=inputs, results=[], owned_scratch=str(scratch), retained_large_artifacts=[])
    try:
        execute, tracer_sha = hardware_with_input_controls(scratch, customize=rmw_oracle)
        native = driver(scratch)
        report["generated_driver_sha256"] = sha(native)
        report["translated_child_fixture_sha256"] = sha(scratch / "original_wide_formatter_children.inc")
        with ThreadPoolExecutor(max_workers=2) as pool:
            tasks = {label: pool.submit(physical, label, scratch / label, execute, tracer_sha) for label in PROFILES}
            corpus = {label: task.result() for label, task in tasks.items()}
        report["original"] = {label: data[2] for label, data in corpus.items()}
        for compiler in args.compiler or ["g++", "clang++"]:
            binary = scratch / ("wide-output-" + Path(compiler).name)
            command = [compiler, "-std=c++20", "-O2", "-fno-fast-math", "-ffp-contract=off", "-frounding-math",
                       *[f"-I{ROOT/p}" for p in ("src", "include", "tests")], str(native), "-o", str(binary)]
            if args.sanitizers:
                command[1:1] = ["-fsanitize=address,undefined", "-fno-omit-frame-pointer"]
            build = subprocess.run(command, capture_output=True, text=True, timeout=220)
            if build.returncode:
                raise ValueError(build.stderr[-7600:])
            report["results"].append(dict(compiler=compiler, command=command, profiles={
                label: compare(binary, label, *data[:2]) for label, data in corpus.items()}))
        assert all(sha(ROOT / path) == expected for path, expected in inputs.items())
        report["passed"] = True
    except Exception as error:
        report["error"] = str(error)
        raise
    finally:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2, sort_keys=True) + "\n")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
