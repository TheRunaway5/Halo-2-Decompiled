#!/usr/bin/env python3
"""Compare both CRT lock-table cleanup entries with physical i386."""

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
from validate_native_tu15_crt_divide import PROFILES, RETURN, fixture
from validate_native_tu15_crt_free_tail import DRIVER, compare


HEADER = "src/physics/runtime/native_tu15_crt_lock_cleanup.hpp"
PINS = {
    "tu15": "fe7143659a75dd53f0ac3ed37b6b3290284757615686b3faa8a118e3a7fe640a",
    "mappack11": "427fb04db6c6be2cc7eee28dd60799c2b9f811f1242cd63d5bbfe8ef0ea838cf",
}


def physical(label, owned, binary):
    path, pin, delta, _ = PROFILES[label]
    assert sha256(path.read_bytes()).hexdigest() == pin
    code = _Code(Xbe(path), ".text")
    entry, callee, resume = (pc - delta for pc in (0x330bb5, 0x32ed91, 0x330bcd))
    table = 0x469a80 if delta else 0x46eb40
    sites = sorted(complete_body(code, entry).code)
    listing = "".join(f"{pc:08x} {code.at(pc).bytes.hex()} {code.at(pc).mnemonic} {code.at(pc).op_str}\n"
                      for pc in sites)
    assert len(sites) == 16 and sha256(listing.encode()).hexdigest() == PINS[label]
    assert code.at(0x330bc8-delta).operands[0].imm == callee

    def seed(index, live, phase):
        row = dict(fixture(index, entry, 0, 0), cleanup=True)
        slots = [(0x62000000 + i * 32, 1) if (i + phase) % 3 else (0, 0) for i in range(36)]
        if live is not None:
            slots[live] = (0x6200fe00 + live * 32, phase & 2)
        row["initial_banks"].append(dict(address=table, hex=b"".join(
            struct.pack("<2I", *slot) for slot in slots).hex()))
        return row

    image = "1.1" if delta else "1.5"

    def hardware(rows, name):
        selected = dict(address_map={}, entries={f"{entry:x}": entry},
                        instruction_map={f"{pc:x}": pc for pc in sites})
        return execute(dict(image=image, cases=rows), selected, owned / name)["cases"]

    no_free = [seed(n, None, n) for n in range(12)]
    free_boundaries = [dict(seed(n+12, n*5 % 36, n), exit_entry=callee) for n in range(12)]
    returns = hardware(no_free, "cold")
    arrivals = hardware(free_boundaries, "before-free")
    prefixes = {}
    for row, observation in zip(no_free+free_boundaries, returns+arrivals, strict=True):
        for pc in observation["instructions"]:
            prefixes.setdefault(pc, dict(row, id=100 + len(prefixes), exit_entry=pc))
    continued = []
    continuation_ids = []
    for i, arrival in enumerate(arrivals):
        state = dict(arrival["exit"], gp=list(arrival["exit"]["gp"]), fs_base=arrival["entry_abi"]["fs_base"])
        stack_bank = arrival["final_banks"][0]
        offset = state["gp"][4] - stack_bank["address"]
        assert bytes.fromhex(stack_bank["hex"])[offset:offset+4] == struct.pack("<I", resume)
        state["gp"][4] += 4
        resumed_row = dict(arrival, id=200+i, entry=resume, exit_entry=RETURN, entry_abi=state,
                           initial_banks=arrival["final_banks"])
        continued.append(resumed_row)
        continuation_ids.append(dict(free_boundaries[i], id=200+i, exit_entry=RETURN, completed_children=[callee]))
    after_free = hardware(continued, "after-declared-free")
    for i, after in enumerate(after_free):
        before = arrivals[i]
        after["entry"] = entry
        for key in ("instructions", "writes"):
            after[key] = before[key] + after[key]
        for pc in after["instructions"]:
            prefixes.setdefault(pc, dict(continuation_ids[i], id=100 + len(prefixes), exit_entry=pc))
    assert set(prefixes) == set(sites)
    before_prefix = [row for row in prefixes.values() if not row.get("completed_children")]
    after_prefix = [row for row in prefixes.values() if row.get("completed_children")]
    before_steps = hardware(before_prefix, "ordinary-prefix")
    late_original_inputs = []
    for request in after_prefix:
        index = next(i for i, row in enumerate(free_boundaries) if row["initial_banks"] == request["initial_banks"])
        late_original_inputs.append(dict(continued[index], id=request["id"], exit_entry=request["exit_entry"]))
    late_steps = hardware(late_original_inputs, "after-free-prefix")
    for request, after in zip(late_original_inputs, late_steps, strict=True):
        before = next(x for x in arrivals if x["final_banks"] == request["initial_banks"])
        after["entry"] = entry
        for key in ("instructions", "writes"):
            after[key] = before[key] + after[key]
    input_file = owned / "requests.json"
    input_file.write_text(json.dumps(no_free+free_boundaries+continuation_ids+before_prefix+after_prefix))
    native = json.loads(subprocess.check_output([binary, label, input_file], timeout=120))
    compare(label, "cleanup", returns+arrivals+after_free+before_steps+late_steps, native, code)
    return dict(image_sha256=pin, original_listing_sha256=PINS[label], sites=len(sites),
                no_free_returns=len(returns), genuine_free_arrivals=len(arrivals), resumed_returns=len(after_free),
                all_prefixes=len(prefixes), comparisons_per_callback_mode=len(native),
                child_scope="Genuine original call and return continuation with a declared frame-only free result")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report", type=Path, required=True)
    parser.add_argument("--compiler", default="g++")
    parser.add_argument("--sanitizers", action="store_true")
    args = parser.parse_args()
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    binary = scratch / "native-crt-cleanup"
    command = [args.compiler, "-std=c++20", "-O2", "-fno-fast-math", "-Isrc", "-Iinclude", "-Itests", DRIVER,
               "-o", str(binary)]
    if args.sanitizers:
        command += ["-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-fno-omit-frame-pointer"]
    files = [HEADER, DRIVER, str(Path(__file__).relative_to(ROOT)), "tools/validate_native_tu15_crt_free_tail.py"]
    report = dict(passed=False, command=command, owned_scratch=str(scratch), retained_large_artifacts=[],
                  source_sha256={file: sha256((ROOT/file).read_bytes()).hexdigest() for file in files})
    try:
        subprocess.run(command, cwd=ROOT, check=True, timeout=180, capture_output=True, text=True)
        report["images"] = {}
        for label in PROFILES:
            owned = scratch / label
            owned.mkdir()
            report["images"][label] = physical(label, owned, binary)
        report["passed"] = True
    except Exception as exc:
        report["error"] = repr(exc)
        report["diagnostics"] = (getattr(exc, "stderr", "") or "")[-4000:]
        raise
    finally:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2, sort_keys=True)+"\n")


if __name__ == "__main__":
    main()
