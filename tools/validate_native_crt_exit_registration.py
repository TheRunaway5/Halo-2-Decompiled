#!/usr/bin/env python3
"""Qualify the CRT atexit status wrapper and the fixed MapPack11 linked path."""

import argparse
from hashlib import sha256
import json
import os
from pathlib import Path
import struct
import subprocess

from generate_physics_live_support_tu15 import complete_body
from oracle_sandbox_first_person_hardware_tu15 import execute
from oracle_smg_firing_1_1 import Xbe, _Code
from validate_native_crt_lock_finalizer import compare, words
from validate_native_tu15_crt_divide import ABI_KEYS, PROFILES, fixture


HEADER = "src/physics/runtime/native_crt_exit_registration.hpp"
DRIVER = "tests/native_crt_exit_registration_tests.cpp"
WRAPPER_PINS = {
    "tu15": "faee22d7a9b2998e47ddcbc7eef23955567b44b58aa43677182b1f925555068e",
    "mappack11": "26fc23adbe5eddfee92a734b19255b1c7018e91fd5d789942014f66732629c31",
}
MAP_PACK_CHILD_PINS = {
    0x32750C: "9af640a5431720870a3ee510020fa5086bee4af70d0b5225845699c5de8261ea",
    0x327464: "76022818fe70641e435a1a3012503c0bd3079ef67ea5442695659f22d8d4f7cf",
    0x32A948: "1c9eff0c07e488def974329db5332d970170f1f3790f60fffe4d37c12ad20d88",
    0x2DA2BC: "cb223c7d247494c720c30828726dccda4dab6b98a4bc61716b36cad3274a0167",
    0x326B74: "de879d31578b5e3d1306de253b7b5471563e5252c7a803b5d4f7bd82de599d06",
    0x326BAF: "f7f7fd4e60d63d2357925da07a6624b6ce476edba022cb219e35ac5b77c59d8f",
    0x32A866: "7da136c8346b9fee7d68ae865ee3928d692534a3bcc8a0374c1af52637be63cc",
    0x32A86F: "3c052dec031c666d07fcd1ba5e3fa2bdf5dd237b9f681449a262b0b746359870",
    0x32D120: "7d7629f4667747318decbca0f071e7afa400b178caec7e496b61542dcf83d4a7",
    0x32D06E: "39eee50034c6ce38a425b5fa5253e57f458a4f492bb9672df318dc8d61a228f0",
    0x32753E: "a3ea3db46942eb3f38092e151619e13d190c21a3dfc509b9a48f4035bff97bbb",
    0x2D7969: "f22810682db9356f60013328805420ef408505f46acd61eb5ade0811e9f363c6",
}


def verify_sites(code, entry, pin):
    sites = sorted(complete_body(code, entry).code)
    listing = "".join(f"{pc:08x} {code.at(pc).bytes.hex()} {code.at(pc).mnemonic} {code.at(pc).op_str}\n"
                      for pc in sites)
    assert sha256(listing.encode()).hexdigest() == pin
    return sites


def native(directory, label, rows, name, binary):
    request = directory / f"{name}.json"
    result = directory / f"{name}-results.json"
    request.write_text(json.dumps(rows))
    subprocess.run([str(binary), label, str(request), str(result)], check=True, capture_output=True, text=True, timeout=30)
    return json.loads(result.read_text())


def reference(label, directory, sites):
    def trace(rows, name):
        paired = dict(address_map={}, entries={f"{r['entry']:x}": r["entry"] for r in rows},
                      instruction_map={f"{pc:x}": pc for pc in sorted(sites)})
        return execute(dict(image="1.1" if label == "mappack11" else "1.5", cases=rows), paired, directory/name)["cases"]
    return trace


def physical(label, directory, binary, installed=None):
    path, pin, delta, _ = PROFILES[label]
    assert sha256(path.read_bytes()).hexdigest() == pin
    code = _Code(Xbe(path), ".text")
    entry, child, resumed = (address-delta for address in (0x32B0B4, 0x32B07C, 0x32B0BD))
    sites = verify_sites(code, entry, WRAPPER_PINS[label])
    assert len(sites) == 8
    trace = reference(label, directory, sites)
    callbacks = (0x37fee0, 0x346596, 0x80000000, 0, 1)
    statuses = (0, 1, 0x80000000, 0xffffffff, 0x80000001, 0x7fffffff, 0x37fee0)
    rows = [dict(fixture(n, entry, callbacks[n % len(callbacks)], 0), watch=sites,
                 child_result=result, callback=callbacks[n % len(callbacks)])
            for n, result in enumerate(statuses*3)]
    pending = [dict(row, exit_entry=child) for row in rows]
    arrivals = trace(pending, "child")
    compare(label, "original child boundary", arrivals, native(directory, label, pending, "child", binary), code)
    continued = []
    for seed, arrival in zip(rows, arrivals, strict=True):
        state = dict(arrival["exit"], gp=list(arrival["exit"]["gp"]), fs_base=seed["entry_abi"]["fs_base"])
        state["gp"][0] = seed["child_result"]
        state["gp"][4] += 4
        continued.append(dict(seed, entry=resumed, entry_abi=state, initial_banks=arrival["final_banks"]))

    def combine(row, prefix):
        return dict(row, entry=entry, instructions=prefix["instructions"]+row["instructions"],
                    writes=prefix["writes"]+row["writes"])

    returns = [combine(row, arrival) for row, arrival in zip(trace(continued, "returns"), arrivals, strict=True)]
    compare(label, "returned status", returns, native(directory, label, rows, "returns", binary), code)
    early = [dict(rows[0], id=100+n, exit_entry=pc) for n, pc in enumerate(sites[:2])]
    late = [dict(rows[1], id=200+n, exit_entry=pc) for n, pc in enumerate(sites[2:])]
    late_inputs = [dict(continued[1], id=row["id"], exit_entry=row["exit_entry"]) for row in late]
    prefixes = trace(early, "early-prefixes")+[combine(row, arrivals[1]) for row in trace(late_inputs, "late-prefixes")]
    compare(label, "observed instruction prefixes", prefixes, native(directory, label, early+late, "prefixes", binary), code)
    installed_cases = qualify_installed(directory, installed, label, code, entry, sites) if installed and delta else 0
    return dict(image_sha256=pin, original_wrapper_listing_sha256=WRAPPER_PINS[label], wrapper_sites=len(sites),
                child_boundaries=len(arrivals), wrapper_returns=len(returns), prefixes=len(prefixes),
                native_installed_full_registration_calls=installed_cases)


def qualify_installed(directory, binary, label, code, entry, wrapper):
    sites = set(wrapper)
    for address, pin in MAP_PACK_CHILD_PINS.items():
        sites.update(verify_sites(code, address, pin))
    trace = reference(label, directory, sites)
    enter_import, leave_import = 0x80000115, 0x80000126
    lock, table = 0x61900000, 0x61904010

    def seed(index):
        callback = 0 if index % 4 == 0 else 0x37FEE0 + index*16
        row = dict(fixture(index, entry, callback, 0), watch=sorted(sites), installed=True, callback=callback)
        row["entry_abi"]["eflags"] &= ~0x400
        stack = row["initial_banks"][0]
        stack["address"] -= 256
        stack["hex"] = "00"*256 + stack["hex"]
        header = bytearray(16)
        header[:2] = struct.pack("<H", 8)
        header[5] = 1
        cells = ((0x56B92C, words(table+4*index, table)),
                 (0x56B800, words(0)),
                 (0x566F08, words(0x61908000)),
                 (0x469AC0, words(lock, 1)),
                 (0x417BDC, words(leave_import, enter_import)),
                 (lock, words(1, 0, 0, 0, 0xffffffff, 0, 0)),
                 (table-16, header.hex()+"00"*128),
                 (row["entry_abi"]["fs_base"], words(0xffffffff)))
        row["initial_banks"].extend(dict(address=addr, hex=data) for addr, data in cells)
        return row

    def continue_at(seed, gate, resume, next_stop, critical_section):
        state = dict(gate["exit"], gp=list(gate["exit"]["gp"]), fs_base=seed["entry_abi"]["fs_base"])
        address = state["gp"][4]
        stack = gate["final_banks"][0]
        offset = (address-stack["address"])*2
        assert stack["hex"][offset:offset+16] == words(resume, lock)
        state["gp"][4] += 8
        banks = [dict(bank, hex=critical_section if bank["address"] == lock else bank["hex"])
                 for bank in gate["final_banks"]]
        return dict(seed, entry=resume, exit_entry=next_stop, entry_abi=state, initial_banks=banks)

    rows = [seed(index) for index in range(12)]
    acquire = trace([dict(row, exit_entry=enter_import) for row in rows], "installed-before-enter")
    held = words(1, 0, 0, 0, 0, 1, 0x27)
    release = trace([continue_at(row, result, 0x32D14C, leave_import, held)
                     for row, result in zip(rows, acquire, strict=True)], "installed-before-leave")
    released = words(1, 0, 0, 0, 0xffffffff, 0, 0)
    final = trace([continue_at(row, result, 0x32D07F, row["return_address"], released)
                   for row, result in zip(rows, release, strict=True)], "installed-return")
    actual = native(directory, label, rows, "installed-returns", binary)
    for seed, before, middle, after, (raw, literal) in zip(rows, acquire, release, final, actual, strict=True):
        assert raw == literal
        assert raw["calls"] == [[0x32D146, enter_import, False], [0x32D079, leave_import, False]]
        for key in ABI_KEYS:
            assert raw[key] == after["exit"][key], (seed["id"], key, raw[key], after["exit"][key])
        for key in ("instructions", "writes"):
            assert raw[key] == before[key]+middle[key]+after[key], (seed["id"], key, raw[key], before[key]+middle[key]+after[key])
        assert raw["final_banks"] == after["final_banks"]
        assert raw["gp"][0] == (0 if seed["callback"] else 0xffffffff)
        assert next(bank["hex"] for bank in raw["final_banks"] if bank["address"] == lock) == released
    return len(actual)


def main():
    args = argparse.ArgumentParser(description=__doc__)
    args.add_argument("--compiler", default="g++")
    args.add_argument("--sanitizers", action="store_true")
    args.add_argument("--installed-binary", type=Path)
    args.add_argument("--report", type=Path, required=True)
    args = args.parse_args()
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    binary = scratch/"native-crt-exit-registration"
    command = [args.compiler, "-std=c++20", "-O2", "-fno-fast-math", "-Iinclude", "-Isrc", "-Itests", DRIVER, "-o", str(binary)]
    if args.sanitizers:
        command += ["-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-fno-omit-frame-pointer"]
    files = (HEADER, DRIVER, str(Path(__file__).relative_to(Path.cwd())))
    report = dict(passed=False, owned_scratch=str(scratch), retained_large_artifacts=[], command=command,
                  inputs={file: sha256(Path(file).read_bytes()).hexdigest() for file in files}, profiles={})
    try:
        subprocess.run(command, check=True, capture_output=True, text=True, timeout=120)
        for label in PROFILES:
            folder = scratch/label
            folder.mkdir()
            report["profiles"][label] = physical(label, folder, binary, args.installed_binary)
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
