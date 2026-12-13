#!/usr/bin/env python3
"""Compare the native CRT random frame against both physical i386 images."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
import os
from pathlib import Path
import subprocess

from oracle_sandbox_first_person_hardware_tu15 import execute
from oracle_smg_firing_1_1 import PIN, ROOT, Xbe, _Code, _trace
from research_mp_sandbox_update_functions import NEW_DEFAULT, NEW_PIN
from validate_native_crt_descriptor_mode import fixture


PROFILES = {
    "tu15": (NEW_DEFAULT, NEW_PIN, 0, 0x573740, 0x573840, 0x48C920,
             "9cbfb422a5348feb88e7d9b5cacafdd91ae94a38e0118f628a9737e0c65de676"),
    "mappack11": (ROOT / "assets/multiplayer-map-pack/demos/update/Updates/default.xbe.03",
                  PIN, 0x3B70, 0x56B820, 0x56B920, 0x487620,
                  "41dbbd604f0ee1be0d0796ef4d8a58f1931572bb32a00d2b1602513bfe84626b"),
}
SEEDS = (0, 1, 2, 0xffff, 0x10000, 0x7fffffff, 0x80000000, 0xffffffff,
         0x12345678, 0xfedcba98, *(1 << bit for bit in range(32)),
         *(0xffffffff ^ (1 << bit) for bit in range(32)))
SEED_ADDRESSES = (0x61204014, 0x61207014)
DRIVER = ROOT / "tests/native_crt_random_frame_tests.cpp"
RETURN = 0x63000000


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def original_cases(label, directory):
    profile = PROFILES[label]
    original, image_pin, offset, *_, listing_pin = profile
    assert digest(original) == image_pin
    code = _Code(Xbe(original), ".text")
    entry, context = 0x32C075 - offset, 0x330179 - offset
    entries = {entry, context}
    owners = {start: _trace(code, start, entries).code for start in entries}
    listing = "".join(
        f"{pc:x} {code.at(pc).bytes.hex()} {code.at(pc).mnemonic} {code.at(pc).op_str}\n"
        for pc in sorted(owners[entry])
    )
    assert len(owners[entry]) == 9 and hashlib.sha256(listing.encode()).hexdigest() == listing_pin
    sites = owners[entry] | owners[context]
    paired = dict(address_map={}, entries={f"{pc:x}": pc for pc in sites},
                  instruction_map={f"{pc:x}": pc for pc in sites})
    image = "1.5" if label == "tu15" else "1.1"

    def physical(rows, name):
        return execute(dict(image=image, cases=rows), paired, directory / name)

    def make(index, seed):
        row = fixture(profile, index, 0, 0, True)
        row.update(id=index, entry=entry, exit_entry=RETURN)
        for address, value in zip(SEED_ADDRESSES, (seed, seed ^ 0x2561aba0), strict=True):
            row["initial_banks"].append(dict(address=address, hex=value.to_bytes(4, "little").hex()))
        return row

    draws = [make(index, seed) for index, seed in enumerate(seed for seed in SEEDS for _ in range(2))]
    completed = physical(draws, "returns")
    interrupted = []
    for row in draws:
        for site in sorted(owners[entry]):
            interrupted.append(dict(row, id=len(draws) + len(interrupted), exit_entry=site))
    interrupted_result = physical(interrupted, "prefixes")

    changes = (
        (0x32c07a, 0, SEED_ADDRESSES[1] - 0x14),
        (0x32c07d, 1, 0x80000001),
        (0x32c083, 1, 0xfffffff0),
        (0x32c089, 0, SEED_ADDRESSES[1] - 0x14),
        (0x32c089, 1, 0x9001a551),
        (0x32c08c, 1, 0x111feab3),
        (0x32c08e, 0, 0x81019205),
        (0x32c091, 0, 0xf0000000),
    )
    feedback_rows, segments, prefixes = [], [], []
    for index, (canonical, register, value) in enumerate(changes):
        site = canonical - offset
        for original_row in draws[index*2:index*2+2]:
            row = dict(original_row, id=len(draws) + len(interrupted) + len(feedback_rows),
                       feedback=dict(instruction=site, register=register, value=value))
            prefix = next(case for case in interrupted_result["cases"]
                          if case["exit_entry"] == site and case["id"] in range(
                              len(draws) + original_row["id"] * 9, len(draws) + (original_row["id"] + 1) * 9))
            incoming = {**prefix["exit"], "fs_base": row["entry_abi"]["fs_base"]}
            incoming["gp"] = list(incoming["gp"])
            incoming["gp"][register] = value
            segments.append(dict(row, entry=site, initial_banks=prefix["final_banks"], entry_abi=incoming))
            prefixes.append(prefix)
            feedback_rows.append(row)
    continuations = physical(segments, "callback-continuations")
    for prefix, case in zip(prefixes, continuations["cases"], strict=True):
        for key in ("instructions", "writes"):
            case[key] = prefix[key] + case[key]

    request = directory / "requests.json"
    request.write_text(json.dumps(draws + interrupted + feedback_rows, separators=(",", ":")))
    authority = dict(image_sha256=image_pin, listing_sha256=listing_pin, root_sites=len(owners[entry]),
                     returns=len(draws), interrupted_prefixes=len(interrupted), feedback_returns=len(feedback_rows),
                     original_instruction_patches=[], original_instruction_count=sum(
                         round_["single_stepped_original_instructions"]
                         for round_ in (completed, interrupted_result, continuations)),
                     oracle_backend=completed["oracle_backend"],
                     feedback_policy="Resume unchanged original instructions with the declared register change at the exact observed boundary")
    return request, completed["cases"] + interrupted_result["cases"] + continuations["cases"], authority


def compare(binary, label, original):
    request, expected, _ = original
    output = subprocess.check_output([str(binary), label, str(request)], timeout=180)
    for case, pair in zip(expected, json.loads(output), strict=True):
        if pair[0] != pair[1]:
            raise ValueError(f"{label} case {case['id']} raw and literal results differ")
        actual = pair[0]
        for key in ("gp", "eflags", "mxcsr", "x87_control_word", "x87_status", "x87_values", "xmm"):
            if actual[key] != case["exit"][key]:
                raise ValueError(f"{label} case {case['id']} stop {case['exit_entry']:x} {key}: "
                                 f"native {actual[key]} != original {case['exit'][key]}")
        for key in ("instructions", "writes", "final_banks"):
            if actual[key] != case[key]:
                raise ValueError(f"{label} case {case['id']} {key} differs")
    return dict(comparisons=2 * len(expected), output_sha256=hashlib.sha256(output).hexdigest())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report", type=Path, required=True)
    parser.add_argument("--compiler", action="append")
    parser.add_argument("--sanitizers", action="store_true")
    args = parser.parse_args()
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"])
    evidence = (DRIVER, Path(__file__), ROOT / "src/physics/runtime/native_tu15_crt_random_frame.hpp",
                ROOT / "src/physics/runtime/native_tu15_crt_thread.hpp", ROOT / "include/halo2/detail/native_crt_random_seed.hpp")
    report = dict(passed=False, scratch=str(scratch), results=[],
                  source_hashes={str(path.relative_to(ROOT)): digest(path) for path in evidence})
    try:
        with ThreadPoolExecutor(max_workers=2) as pool:
            pending = {image: pool.submit(original_cases, image, scratch / image) for image in PROFILES}
            original = {image: test.result() for image, test in pending.items()}
        report["original"] = {name: result[2] for name, result in original.items()}
        for compiler in args.compiler or ["g++", "clang++"]:
            binary = scratch / ("crt-random-" + Path(compiler).name)
            command = [compiler, "-std=c++20", "-O2", "-fno-fast-math", "-ffp-contract=off", "-frounding-math",
                       f"-I{ROOT / 'include'}", f"-I{ROOT / 'src'}", str(DRIVER), "-o", str(binary)]
            if args.sanitizers:
                command[1:1] = ["-fsanitize=address,undefined", "-fno-omit-frame-pointer", "-no-pie"]
            subprocess.run(command, check=True, timeout=180)
            report["results"].append(dict(compiler=compiler, command=command,
                                          images={image: compare(binary, image, row) for image, row in original.items()}))
        assert all(digest(ROOT / name) == sha for name, sha in report["source_hashes"].items())
        report["passed"] = True
    except Exception as error:
        report["error"] = str(error)
        raise
    finally:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2) + "\n")


if __name__ == "__main__":
    main()
