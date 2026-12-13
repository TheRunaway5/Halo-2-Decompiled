#!/usr/bin/env python3
"""Compare the CRT free tail and folded free owner against unchanged i386 code."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import random
import struct
import subprocess

from generate_physics_live_support_tu15 import complete_body
from oracle_sandbox_first_person_hardware_tu15 import execute
from oracle_smg_firing_1_1 import Xbe, _Code
from validate_native_tu15_crt_divide import ABI_KEYS, PROFILES, RETURN, fixture


HEADER = "src/physics/runtime/native_tu15_crt_exit.hpp"
DRIVER = "tests/native_tu15_crt_free_tail_tests.cpp"
LISTING_PINS = {
    "tu15": "15e680027a817140244e36197cc0ce7a10373400aa30f0fe7223b3b45399c323",
    "mappack11": "17486cd24392836eec54b9ed73a631579a95e7a7a122729726c104f9ea91b599",
}


def frozen_input(index, entry, boundary, global_mode, mode, pointer):
    row = fixture(index, entry, pointer, 0xa5c38712)
    rng = random.Random(0x32b479 + index)
    stack = row["entry_abi"]["gp"][4]
    fs = row["entry_abi"]["fs_base"]
    row.update(exit_entry=boundary, mode=mode)
    row["initial_banks"] = [
        dict(address=stack-160, hex=(rng.randbytes(160)+struct.pack("<4I", RETURN, pointer, 11, 17)).hex()),
        dict(address=fs, hex=struct.pack("<I", 0xfedcba98).hex()),
        dict(address=global_mode, hex=struct.pack("<I", mode).hex()),
    ]
    return row


def calls_in(instructions, code):
    return [[pc, int(code.at(pc).op_str, 16), False] for pc in instructions
            if code.at(pc).mnemonic == "call"]


def compare(label, scope, reference, actual, code):
    for row, (raw, literal) in zip(reference, actual, strict=True):
        context = (label, scope, row["id"], hex(row["exit_entry"]))
        assert raw == literal, (context, "callback modes")
        for key in ABI_KEYS:
            assert raw[key] == row["exit"][key], (context, key, raw[key], row["exit"][key])
        for key in ("instructions", "writes", "final_banks"):
            assert raw[key] == row[key], (context, key, raw[key], row[key])
        calls = ([[row["entry"], row["exit_entry"], True]] if row.get("tail_only") and row["instructions"]
                 else calls_in(row["instructions"], code))
        assert raw["calls"] == calls, (context, "route calls", raw["calls"], calls)


def verify(label, binary, directory):
    directory.mkdir()
    path, pin, delta, _ = PROFILES[label]
    assert sha256(path.read_bytes()).hexdigest() == pin
    image = "1.5" if label == "tu15" else "1.1"
    code = _Code(Xbe(path), ".text")
    entry, body = 0x32b479-delta, 0x32ed91-delta
    global_mode = 0x573720 if label == "tu15" else 0x56b800
    heap_handle = 0x2db419-(0 if label == "tu15" else 0x3ab0)
    acquisition = 0x330c90-delta
    resume_acquired = 0x32edb4-delta
    lock_release = 0x32ede0-delta
    i = code.at(entry)
    listing = f"{entry:08x} {i.bytes.hex()} {i.mnemonic} {i.op_str}\n"
    assert i.mnemonic == "jmp" and int(i.op_str, 16) == body
    assert sha256(listing.encode()).hexdigest() == LISTING_PINS[label]
    free_sites = complete_body(code, entry).code
    wrapper_sites = set(free_sites)
    assert len(wrapper_sites) == 25
    frame_sites = set()
    for child in (0x32a6e4-delta, 0x32a71f-delta):
        frame_sites.update(complete_body(code, child).code)

    def hardware(rows, name, sites):
        paired = dict(address_map={}, entries={f"{r['entry']:x}": r["entry"] for r in rows},
                      instruction_map={f"{pc:x}": pc for pc in sorted(sites)})
        return execute(dict(image=image, cases=rows), paired, directory/name)

    def native(rows, name):
        request = directory/f"{name}.json"
        request.write_text(json.dumps(rows, separators=(",", ":")))
        return json.loads(subprocess.check_output([binary, label, request], timeout=90))

    tail = [dict(frozen_input(n, entry, entry if n % 11 == 0 else body, global_mode, n % 5, n * 13),
                 tail_only=True) for n in range(34)]
    tail_mutations = [dict(tail[n], id=34+n, mutation=dict(site=entry, register=0, value=0xdeaf0311+n)) for n in range(1,4)]
    tail_inputs = tail + tail_mutations
    physical_tail = hardware(tail + [dict(row, entry_abi=dict(row["entry_abi"],
        gp=[row["mutation"]["value"], *row["entry_abi"]["gp"][1:]])) for row in tail_mutations], "tail", {entry})
    compare(label, "tail", physical_tail["cases"], native(tail_inputs, "tail-input"), code)

    # The acquisition and XAPI heap handle are genuine entry boundaries. The
    # null pointer path executes the actual exception-frame children and RET.
    folded = []
    for n in range(24):
        pointer = (0, 0x12345ff0, 0x81810011)[n % 3]
        mode = n % 4
        stop = RETURN if not pointer else acquisition if mode == 3 else heap_handle
        folded.append(frozen_input(n, entry, stop, global_mode, mode, pointer))
    physical_folded = hardware(folded, "folded", wrapper_sites | frame_sites)
    compare(label, "folded", physical_folded["cases"], native(folded, "folded-input"), code)

    standalone = [dict(row, entry=body, standalone=True, route_release=False) for row in folded]
    physical_free = hardware(standalone, "standalone", wrapper_sites | frame_sites)
    compare(label, "standalone", physical_free["cases"], native(standalone, "standalone-input"), code)

    before = {}
    for row, result in zip(folded, physical_folded["cases"], strict=True):
        for site in result["instructions"]:
            if site in wrapper_sites and site not in before:
                before[site] = dict(row, id=len(before), exit_entry=site)
    prefix = list(before.values())
    physical_prefix = hardware(prefix, "prefix", wrapper_sites | frame_sites)
    compare(label, "prefix", physical_prefix["cases"], native(prefix, "prefix-input"), code)

    # Resume from the real acquisition call after its declared return. No
    # result from the lock implementation is used by these local instructions.
    post_lock = []
    continued = []
    for row in physical_folded["cases"]:
        if row["exit_entry"] != acquisition:
            continue
        state = dict(row["exit"], gp=list(row["exit"]["gp"]), fs_base=row["entry_abi"]["fs_base"])
        state["gp"][4] += 4
        resumed = dict(row, entry=resume_acquired, exit_entry=lock_release, initial_banks=row["final_banks"], entry_abi=state)
        post_lock.append(resumed)
        fixture_row = dict(folded[row["id"]], completed_children=[acquisition], exit_entry=lock_release)
        continued.append(fixture_row)
    physical_lock = hardware(post_lock, "after-acquisition", wrapper_sites)
    continued_reference = []
    for after in physical_lock["cases"]:
        start = physical_folded["cases"][after["id"]]
        chain = dict(after, entry=entry)
        for key in ("instructions", "writes"):
            chain[key] = start[key]+after[key]
        continued_reference.append(chain)
    compare(label, "routed lock release", continued_reference, native(continued, "lock-release-input"), code)

    # Mutate ESI immediately before a register PUSH. Independently restart
    # unchanged original code at that exact PC with the altered register.
    site = 0x32edcc-delta
    row = next(row for row in folded if row["exit_entry"] == heap_handle)
    reached, = hardware([dict(row, exit_entry=site)], "before-mutation", wrapper_sites | frame_sites)["cases"]
    state = dict(reached["exit"], gp=list(reached["exit"]["gp"]), fs_base=row["entry_abi"]["fs_base"])
    state["gp"][6] = 0xa189bcde
    replay, = hardware([dict(row, entry=site, entry_abi=state, initial_banks=reached["final_banks"])],
                       "after-mutation", wrapper_sites)["cases"]
    for key in ("instructions", "writes"):
        replay[key] = reached[key]+replay[key]
    compare(label, "live operand mutation", [replay], native([dict(row,
        mutation=dict(site=site, register=6, value=0xa189bcde))], "mutation-input"), code)

    return dict(image_sha256=pin, tail_entry=hex(entry), free_entry=hex(body), tail_listing_sha256=LISTING_PINS[label],
        tail_instruction_bytes=i.bytes.hex(), folded_source_sites=len(wrapper_sites),
        tail_boundaries=len(tail_inputs), folded_cases=len(folded), standalone_regression_cases=len(standalone),
        before_instruction_prefixes=len(prefix), routed_lock_release_cases=len(continued),
        live_mutations=len(tail_mutations)+1, original_backend=physical_tail["oracle_backend"],
        original_instruction_patches=physical_tail["original_instruction_patches"],
        native_comparisons_per_callback_mode=len(tail_inputs)+len(folded)+len(standalone)+len(prefix)+len(continued)+1)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", default="g++")
    parser.add_argument("--sanitizers", action="store_true")
    parser.add_argument("--report", required=True, type=Path)
    args = parser.parse_args()
    if "HALO2_TEST_SCRATCH" not in os.environ:
        parser.error("Run through tools/run_test.py")
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"])
    binary = scratch/"native-crt-free-tail"
    command = [args.compiler, "-std=c++20", "-O2", "-fno-fast-math", "-Isrc", "-Iinclude", "-Itests",
               DRIVER, "-o", str(binary)]
    if args.sanitizers:
        command.extend(("-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-fno-omit-frame-pointer"))
    sources = (HEADER, DRIVER, __file__, "include/halo2/detail/native_process_startup.hpp",
               "tools/oracle_sandbox_first_person_hardware_tu15.py", "tests/native_tu15_frame_misc_harness.hpp")
    result = dict(passed=False, compile_command=command, owned_scratch=str(scratch), retained_large_artifacts=[],
                  source_sha256={str(path): sha256(Path(path).read_bytes()).hexdigest() for path in sources})
    args.report.parent.mkdir(parents=True, exist_ok=True)
    try:
        subprocess.run(command, check=True, timeout=180)
        with ThreadPoolExecutor(2) as pool:
            jobs = {label: pool.submit(verify, label, binary, scratch/label) for label in PROFILES}
            result["images"] = {label: job.result() for label, job in jobs.items()}
        result["passed"] = True
    except BaseException as error:
        result["error"] = repr(error)
        raise
    finally:
        args.report.write_text(json.dumps(result, indent=2, sort_keys=True)+"\n")


if __name__ == "__main__":
    main()
