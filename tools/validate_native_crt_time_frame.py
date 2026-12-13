#!/usr/bin/env python3
"""Compare CRT timestamp conversion with the two unmodified i386 bodies."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import random
import subprocess

from oracle_smg_firing_1_1 import ROOT, Xbe, _Code, _trace
from validate_native_crt_bounded_utf16 import hardware_with_input_controls, word
from validate_native_crt_descriptor_mode import PROFILES, fixture, sha


ENTRY, RETURN, QUOTIENT = 0x32bbae, 0x63000000, 0x32ae00
RESUME, IMPORT, ALTERNATE_IMPORT = 0x32bbbc, 0x80000080, 0x80000140
OUTPUT = 0x61900000
EPOCH = 116444736000000000
TICKS_PER_SECOND = 10_000_000
DRIVER = ROOT / "tests/native_crt_time_frame_tests.cpp"
HEADER = ROOT / "src/physics/runtime/native_crt_time_frame.hpp"
DIVIDER = ROOT / "src/physics/runtime/native_tu15_crt_divide.hpp"
ADDRESSES = {
    "tu15": (0x33a4d3, 0x41b668, (
        "2ea223fbb2ec7aa174c3f68c812a5e5e5c731cc170682270509d9f0adb960955",
        "7816ebd2378e298c0dbe9c24b53adb6d5d89cfb5b69379d8040d157a1e9612c5",
        "74c5131c21078a4b7f9749436040f9e6950a7aa12861ce809cfe2f69b4e5bb6b")),
    "mappack11": (0x336983, 0x417bc8, (
        "15d3e27781f7027d99ade7e1d150192b774ad406399398b63c6144a69830e980",
        "65c4d9dd80fd45d4b21d3cf6c3f8485827c4d9451511992e4803149af04c776d",
        "159cc90c5cf5943c791aaffcebb57ac8d03d93df7581de10a26b90223516d94d")),
}


def authored_cases(profile, tail, cell):
    offset = profile[2]

    def row(index, ticks, destination, target=IMPORT):
        case = fixture(profile, index, 0, 0, True)
        stack = case["entry_abi"]["gp"][4]
        direction = 0x400 if index & 1 else 0
        case["entry_abi"]["eflags"] = (case["entry_abi"]["eflags"] & ~0x400) | direction
        preimage = random.Random(ENTRY + index).randbytes(80)
        case.update(entry=ENTRY - offset, target=target, ticks=ticks, initial_banks=[
            dict(address=stack - 80, hex=(preimage + word(RETURN) + word(destination)).hex()),
            dict(address=cell, hex=word(IMPORT).hex()),
            dict(address=OUTPUT, hex=bytes.fromhex("753192e17e2700a4").hex()),
        ])
        return case

    values = (0, 1, 0xffffffff, 0x100000000, 0x7fffffffffffffff, 0x8000000000000000, 0xffffffffffffffff,
              EPOCH - 1, EPOCH, EPOCH + 1, EPOCH + TICKS_PER_SECOND - 1, EPOCH + TICKS_PER_SECOND,
              EPOCH + TICKS_PER_SECOND + 1, EPOCH + 0x7fffffff * TICKS_PER_SECOND,
              EPOCH + 0x80000000 * TICKS_PER_SECOND, EPOCH + 0x100000000 * TICKS_PER_SECOND)
    returns = [row(index, ticks, destination) for index, (ticks, destination) in
               enumerate((ticks, destination) for ticks in values for destination in (0, OUTPUT, OUTPUT + 1))]
    for site, gp, stack_destination, changed_cell in (
        (tail, [], None, ALTERNATE_IMPORT),
        (0x32bbc4 - offset, [[0, 0]], None, None),
        (0x32bbc4 - offset, [[0, 0xffffffff]], None, None),
        (0x32bbce - offset, [[1, 0x80000000]], None, None),
        (0x32bbdb - offset, [], 0, None),
        (0x32bbe2 - offset, [[1, OUTPUT + 4], [0, 0x121a43de]], None, None),
    ):
        case = row(len(returns), EPOCH + 0x12345678, OUTPUT, target=changed_cell or IMPORT)
        changes = []
        if stack_destination is not None:
            changes.append([case["entry_abi"]["gp"][4] + 4, stack_destination])
        if changed_cell is not None:
            changes.append([cell, changed_cell])
        case["mutation"] = dict(site=site, gp=gp, words=changes)
        returns.append(case)
    return returns


def original(label, directory, execute):
    profile = PROFILES[label]
    image, pin, offset = profile[:3]
    assert sha(image) == pin
    original_image = Xbe(image)
    code = _Code(original_image, ".text")
    tail, cell, listings = ADDRESSES[label]
    root, quotient, resume = ENTRY - offset, QUOTIENT - offset, RESUME - offset
    roots = {root, tail, quotient}
    groups = [sorted(_trace(code, root, roots).code), [tail], sorted(_trace(code, quotient, roots).code)]
    assert [len(group) for group in groups] == [22, 1, 43]
    for sites, expected_pin in zip(groups, listings, strict=True):
        listing = "".join(f"{pc:x} {code.at(pc).bytes.hex()} {code.at(pc).mnemonic} {code.at(pc).op_str}\n"
                          for pc in sites)
        assert sha256(listing.encode()).hexdigest() == expected_pin
    assert original_image.read(cell, 4) == word(IMPORT)
    selected = dict(address_map={}, entries={f"{pc:x}": pc for pc in roots | {resume}},
                    instruction_map={f"{pc:x}": pc for group in groups for pc in group})
    image_name = "1.5" if label == "tu15" else "1.1"

    def physical(rows, phase):
        return execute(dict(image=image_name, cases=rows), selected, directory / phase)

    returns = authored_cases(profile, tail, cell)
    arguments = [dict(case, exit_entry=case["target"]) for case in returns]
    original_import = physical(arguments, "import-boundaries")

    def import_state(case, at_tail):
        gp = at_tail["exit"]["gp"]
        stack_bank = at_tail["final_banks"][0]
        frame = bytes.fromhex(stack_bank["hex"])
        frame_index = gp[4] - stack_bank["address"]
        actual_resume = int.from_bytes(frame[frame_index:frame_index + 4], "little")
        destination = int.from_bytes(frame[frame_index + 4:frame_index + 8], "little")
        assert actual_resume == resume and destination == gp[5] - 8
        return dict(site=tail, target=case["target"], tail=True, gp=gp, eflags=at_tail["exit"]["eflags"],
                    resume=actual_resume, output=destination)

    import_states = [import_state(case, boundary) for case, boundary in zip(returns, original_import["cases"], strict=True)]

    def continuation(case, boundary, after_import):
        source = dict(case)
        change = source.get("mutation", {})
        if change.get("site") == tail:
            del source["mutation"]
        actual = boundary["exit"]
        gp = list(actual["gp"])
        gp[4] += 8
        banks = [dict(bank) for bank in boundary["final_banks"]]
        stack = banks[0]
        contents = bytearray.fromhex(stack["hex"])
        index = after_import["output"] - stack["address"]
        contents[index:index + 8] = word(case["ticks"], 8)
        stack["hex"] = contents.hex()
        source.update(entry=resume, initial_banks=banks,
                      entry_abi=dict(actual, gp=gp, fs_base=case["entry_abi"]["fs_base"]))
        return source

    continued = [continuation(case, prefix, imported) for case, prefix, imported in
                 zip(returns, original_import["cases"], import_states, strict=True)]
    original_return = physical(continued, "returns")

    def combine(result, prefix, imports):
        return dict(result, imports=imports, instructions=prefix["instructions"] + result["instructions"],
                    writes=prefix["writes"] + result["writes"])

    expected = [combine(result, prefix, [imported]) for result, prefix, imported in
                zip(original_return["cases"], original_import["cases"], import_states, strict=True)]
    for case, result in zip(returns, expected, strict=True):
        if "mutation" not in case:
            adjusted_ticks = (case["ticks"] - EPOCH) & ((1 << 64) - 1)
            quotient = adjusted_ticks // TICKS_PER_SECOND
            assert result["exit"]["gp"][:3:2] == [quotient & 0xffffffff, quotient >> 32]

    prefix_rows = [dict(returns[1], id=len(returns) + index, exit_entry=site)
                   for index, site in enumerate((*groups[0][:7], tail, IMPORT))]
    before_clock = physical(prefix_rows, "before-import")
    for case in before_clock["cases"]:
        case["imports"] = [import_states[1]] if case["exit_entry"] == IMPORT else []

    reached = {}
    for case in original_return["cases"][:len(returns) - 6]:
        for site in case["instructions"]:
            reached.setdefault(site, case["id"])
    after_clock = [dict(continued[index], id=len(returns) + len(prefix_rows) + step, exit_entry=site)
                   for step, (site, index) in enumerate(sorted(reached.items()))]
    original_prefixes = physical(after_clock, "after-import")
    native_after = [dict(returns[reached[row["exit_entry"]]], id=row["id"], exit_entry=row["exit_entry"])
                    for row in after_clock]
    for native, prefix in zip(native_after, original_prefixes["cases"], strict=True):
        index = reached[native["exit_entry"]]
        expected.append(combine(prefix, original_import["cases"][index], [import_states[index]]))

    expected[len(returns):len(returns)] = before_clock["cases"]
    requests = directory / "requests.json"
    requests.write_text(json.dumps(returns + prefix_rows + native_after, separators=(",", ":")))
    return requests, expected, dict(original_image=pin, original_instruction_patches=[], original_listings=listings,
        timestamp_sites=len(groups[0]), import_sites=len(groups[1]), quotient_sites=len(groups[2]),
        whole_returns=len(returns), interrupted_prefixes=len(prefix_rows) + len(native_after),
        source_import_frames=len(import_states), execution_backend=original_return["oracle_backend"],
        hardware_steps=sum(run["single_stepped_original_instructions"] for run in (
            original_import, original_return, before_clock, original_prefixes)))


def compare(binary, label, corpus):
    requests, expected, _ = corpus
    output = subprocess.check_output([str(binary), label, str(requests)], timeout=120)
    for row, pair in zip(expected, json.loads(output), strict=True):
        assert pair[0] == pair[1], (label, row["id"], "raw and literal outputs differ")
        actual = pair[0]
        for key in ("gp", "eflags", "mxcsr", "x87_control_word", "x87_status", "x87_values", "xmm"):
            assert actual[key] == row["exit"][key], (label, row["id"], hex(row["exit_entry"]), key,
                                                     actual[key], row["exit"][key])
        for key in ("instructions", "writes", "final_banks", "imports"):
            assert actual[key] == row[key], (label, row["id"], hex(row["exit_entry"]), key, actual[key], row[key])
    return dict(comparisons=2 * len(expected), output_sha256=sha256(output).hexdigest())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report", type=Path, required=True)
    parser.add_argument("--compiler", action="append")
    parser.add_argument("--sanitizers", action="store_true")
    args = parser.parse_args()
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    report = dict(passed=False, scratch=str(scratch), retained_large_artifacts=[], results=[],
                  source_hashes={str(path.relative_to(ROOT)): sha(path) for path in (Path(__file__), DRIVER, HEADER, DIVIDER)})
    try:
        execute, tracer_sha = hardware_with_input_controls(scratch)
        with ThreadPoolExecutor(max_workers=2) as pool:
            pending = {label: pool.submit(original, label, scratch / label, execute) for label in PROFILES}
            corpora = {name: result.result() for name, result in pending.items()}
        report["original"] = {label: dict(corpus[2], tracer_sha256=tracer_sha) for label, corpus in corpora.items()}
        for compiler in args.compiler or ["g++", "clang++"]:
            binary = scratch / ("crt-time-" + Path(compiler).name)
            command = [compiler, "-std=c++20", "-O2", "-fno-fast-math", "-ffp-contract=off", "-frounding-math",
                       *[f"-I{ROOT / directory}" for directory in ("include", "src", "tests")],
                       str(DRIVER), "-o", str(binary)]
            if args.sanitizers:
                command[1:1] = ["-fsanitize=address,undefined", "-fno-omit-frame-pointer", "-no-pie"]
            subprocess.run(command, check=True, timeout=240)
            report["results"].append(dict(compiler=compiler, command=command,
                images={label: compare(binary, label, corpus) for label, corpus in corpora.items()}))
        assert all(sha(ROOT / path) == pin for path, pin in report["source_hashes"].items())
        report["passed"] = True
    except Exception as error:
        report["error"] = repr(error)
        raise
    finally:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2) + "\n")


if __name__ == "__main__":
    main()
