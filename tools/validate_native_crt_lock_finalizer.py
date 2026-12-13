#!/usr/bin/env python3
"""Qualify the fixed CRT lock finalizer through its real import boundary."""

import argparse
from hashlib import sha256
import json
import os
from pathlib import Path
import struct
import subprocess

from generate_physics_live_support_tu15 import complete_body
from oracle_sandbox_first_person_hardware_tu15 import execute
from oracle_smg_firing_1_1 import ROOT, Xbe, _Code
from validate_native_tu15_crt_divide import ABI_KEYS, PROFILES, fixture
from validate_native_tu15_crt_free_tail import DRIVER


IMPORT = 0x80000126
LISTINGS = {
    "tu15": (
        "752337f670d70ccb211dd13710dd9c1e1fa5e9a5670107bed5b3846b952c6ef1",
        "76fff26a381eb75c3b4d0e563cd1c14f17f6cf520ad6af4fd64382eae56ef3b5",
        "586de5164ca1642092bffa887de524b4ddef0bb21b3c40006ee80a299727f4aa",
    ),
    "mappack11": (
        "a3ea3db46942eb3f38092e151619e13d190c21a3dfc509b9a48f4035bff97bbb",
        "3c052dec031c666d07fcd1ba5e3fa2bdf5dd237b9f681449a262b0b746359870",
        "39eee50034c6ce38a425b5fa5253e57f458a4f492bb9672df318dc8d61a228f0",
    ),
}


def words(*values):
    return struct.pack("<" + "I" * len(values), *values).hex()


def compare(label, scope, reference, actual, code):
    for row, (raw, literal) in zip(reference, actual, strict=True):
        context = (label, scope, row["id"], hex(row["exit_entry"]))
        assert raw == literal, (context, "callback modes")
        for key in ABI_KEYS:
            assert raw[key] == row["exit"][key], (context, key, raw[key], row["exit"][key])
        for key in ("instructions", "writes", "final_banks"):
            assert raw[key] == row[key], (context, key, raw[key], row[key])
        calls = []
        for pc in row["instructions"]:
            instruction = code.at(pc)
            if instruction.mnemonic == "call":
                target = IMPORT if instruction.op_str.startswith("dword ptr [") else int(instruction.op_str, 16)
                calls.append([pc, target, False])
        assert raw["calls"] == calls, (context, "route calls", raw["calls"], calls)


def physical(label, directory, binary, installed_binary=None):
    path, pin, delta, _ = PROFILES[label]
    assert sha256(path.read_bytes()).hexdigest() == pin
    code = _Code(Xbe(path), ".text")
    roots = [address-delta for address in (0x32b0ae, 0x32e3df, 0x330bde)]
    sites = set()
    for entry, expected in zip(roots, LISTINGS[label], strict=True):
        body = sorted(complete_body(code, entry).code)
        listing = "".join(f"{pc:08x} {code.at(pc).bytes.hex()} {code.at(pc).mnemonic} {code.at(pc).op_str}\n"
                          for pc in body)
        assert sha256(listing.encode()).hexdigest() == expected
        sites.update(body)
    assert len(sites) == 10
    start, release_index, release_lock = roots
    resume = 0x330bef-delta
    slot = (0x469a80 if delta else 0x46eb40)+8*8
    cell = 0x417bdc if delta else 0x41b67c

    def seed(n):
        row = dict(fixture(n, start, 0, 0), lock_finalizer=True)
        pointer = 0x61900400 + n * 0x80
        depth, count = ((1, 0), (2, 1), (1, 3))[n % 3]
        row["lock_record"] = pointer
        for address, hex_bytes in ((slot, words(pointer, 1)), (cell, words(IMPORT)),
                                   (pointer, words(1, 0, 0, 0, count, depth, 0x27))):
            row["initial_banks"].append(dict(address=address, hex=hex_bytes))
        return row

    def hardware(rows, name):
        return execute(dict(image="1.1" if delta else "1.5", cases=rows), dict(
            address_map={}, entries={f"{r['entry']:x}": r["entry"] for r in rows},
            instruction_map={f"{pc:x}": pc for pc in sorted(sites)}),
            directory / name)["cases"]

    def native(rows, name, runner=binary):
        file = directory / f"{name}.json"
        output = directory / f"{name}-result.json"
        file.write_text(json.dumps(rows))
        subprocess.run([runner, label, file, output], check=True, timeout=30, capture_output=True, text=True)
        return json.loads(output.read_text())

    complete = [seed(n) for n in range(15)]
    early = [dict(row, exit_entry=IMPORT) for row in complete]
    entered = hardware(early, "at-import")
    for source, result in zip(complete, entered, strict=True):
        stack = result["exit"]["gp"][4]
        stack_bank = result["final_banks"][0]
        offset = (stack-stack_bank["address"])*2
        assert stack_bank["hex"][offset:offset+16] == words(resume, source["lock_record"])

    def continuation(source, observed):
        state = dict(observed["exit"], gp=list(observed["exit"]["gp"]), fs_base=source["entry_abi"]["fs_base"])
        state["gp"][4] += 8
        return dict(source, entry=resume, entry_abi=state, initial_banks=observed["final_banks"])

    def combine(result, before):
        return dict(result, entry=start, instructions=before["instructions"]+result["instructions"],
                    writes=before["writes"]+result["writes"])

    resumed = [continuation(source, result) for source, result in zip(complete, entered, strict=True)]
    returns = [combine(result, before) for result, before in zip(hardware(resumed, "return"), entered, strict=True)]
    compare(label, "import boundary", entered, native(early, "request-boundaries"), code)
    compare(label, "return", returns, native(complete, "request-returns"), code)
    visited_early = set(entered[0]["instructions"])
    late = sorted(sites-visited_early)
    start_prefixes = [dict(complete[0], id=100+n, exit_entry=pc) for n, pc in enumerate(sorted(visited_early))]
    late_prefixes = [dict(complete[0], id=200+n, exit_entry=pc) for n, pc in enumerate(late)]
    late_original = [dict(resumed[0], id=row["id"], exit_entry=row["exit_entry"]) for row in late_prefixes]
    physical_late = [combine(result, entered[0]) for result in hardware(late_original, "late-prefixes")]
    prefixes = hardware(start_prefixes, "early-prefixes") + physical_late
    compare(label, "all before-instruction prefixes", prefixes,
            native(start_prefixes+late_prefixes, "request-prefixes"), code)

    def expected_host_result(reference, row, pair):
        reference = dict(reference, final_banks=list(reference["final_banks"]))
        pointer = row["lock_record"]
        bank = reference["final_banks"][-1]
        assert bank["address"] == pointer
        record = list(struct.unpack("<7I", bytes.fromhex(bank["hex"])))
        changes = []
        def store(index, value):
            changes.append(dict(address=pointer+4*index, before=words(record[index]), written=words(value)))
            record[index] = value
        store(5, record[5]-1)
        store(4, (record[4]-1)&0xffffffff)
        if record[5] == 0:
            store(6, 0)
        wakes = [pointer] if record[5] == 0 and record[4] < 0x80000000 else []
        reference["final_banks"][-1] = dict(bank, hex=words(*record))
        for result in pair:
            assert result["lock_writes"] == changes and result["wakes"] == wakes
        return reference

    host = [dict(row, host_release=True) for row in complete]
    host_result = native(host, "request-host")
    host_references = [expected_host_result(reference, row, pair)
                       for reference, row, pair in zip(returns, host, host_result, strict=True)]
    compare(label, "actual native lock release", host_references, host_result, code)

    installed = 0
    if installed_binary and delta:
        installed_inputs = [dict(row, installed_finalizer=True) for row in host]
        installed_results = native(installed_inputs, "request-installed", installed_binary)
        for previous, current in zip(host_result, installed_results, strict=True):
            # The production internal direct calls have no separate route callback.
            for expected, actual in zip(previous, current, strict=True):
                assert {**expected, "calls": expected["calls"][-1:]} == actual
        installed = len(installed_results)
    return dict(image_sha256=pin, original_listing_sha256=LISTINGS[label],
                watched_instructions=len(sites), import_boundaries=len(entered), complete_returns=len(returns),
                before_instruction_prefixes=len(prefixes), actual_host_release_cases=len(host_result),
                configured_death_startup_returns=installed, child_entries=[hex(release_index), hex(release_lock)])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report", required=True, type=Path)
    parser.add_argument("--compiler", default="g++")
    parser.add_argument("--sanitizers", action="store_true")
    parser.add_argument("--installed-binary", type=Path)
    args = parser.parse_args()
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    binary = scratch / "native-crt-lock-finalizer"
    sources = [DRIVER, "src/physics/physics_platform_call.cpp", "src/physics/physics_platform_locks.cpp"]
    command = [args.compiler, "-std=c++20", "-O2", "-fno-fast-math", "-ffunction-sections", "-fdata-sections",
               "-Wl,--gc-sections", "-Isrc", "-Iinclude", "-Itests", "-DHALO2_CRT_LOCK_FINALIZER_FIXTURE",
               *sources, "-o", str(binary)]
    if args.sanitizers:
        command += ["-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-fno-omit-frame-pointer"]
    files = [*sources, "src/physics/runtime/native_tu15_crt_lock_cleanup.hpp",
             "src/physics/runtime/native_tu15_crt_exit.hpp", str(Path(__file__).relative_to(ROOT))]
    def pins():
        return {path: sha256((ROOT / path).read_bytes()).hexdigest() for path in files}
    report = dict(passed=False, owned_scratch=str(scratch), retained_large_artifacts=[], command=command,
                  source_sha256=pins(), profiles={})
    try:
        subprocess.run(command, cwd=ROOT, check=True, timeout=120, capture_output=True, text=True)
        for label in PROFILES:
            directory = scratch / label
            directory.mkdir()
            report["profiles"][label] = physical(label, directory, binary, args.installed_binary)
        assert pins() == report["source_sha256"]
        report["passed"] = True
    except Exception as exc:
        report["error"] = repr(exc)
        report["diagnostics"] = (getattr(exc, "stderr", "") or "")[-5000:]
        raise
    finally:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2)+"\n")


if __name__ == "__main__":
    main()
