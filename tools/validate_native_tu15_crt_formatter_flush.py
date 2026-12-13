#!/usr/bin/env python3
"""Compare the native CRT formatter flush and device flag with original i386."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import random
import subprocess

from generate_physics_live_support_tu15 import complete_body
from oracle_sandbox_first_person_hardware_tu15 import execute
from oracle_smg_firing_1_1 import PIN, ROOT, Xbe, _Code
from research_mp_sandbox_update_functions import NEW_DEFAULT, NEW_PIN

HEADER = "src/physics/runtime/native_tu15_crt_formatter_flush.hpp"
DRIVER = "tests/native_tu15_crt_formatter_flush_tests.cpp"
RETURN = 0x63000000
STREAM, BUFFER, RECORDS = 0x61301000, 0x61302000, 0x61303000
FLUSH, DEVICE, ALLOCATE = (0x32d0b1, 0x332274, 0x3305e4)
PROFILES = {
    "tu15": (NEW_DEFAULT, NEW_PIN, 0, 0x46e680, 0x46e6a0, 0x46ea60, 0x573740, 0x48d540,
        ("0130253ac6995fd878cd707262c6c87c34ffe20428a09f84658142f693b27850",
         "d49c977779d21ac35fef5806fc2140a830a39f9a31d5578a9b144c2a93e1d36b",
         "588c24d7c8963b4f5d24ebe62857aae15b5f632dda22a31d577cc68757b6ccc8")),
    "mappack11": (ROOT / "assets/multiplayer-map-pack/demos/update/Updates/default.xbe.03", PIN,
        0x3b70, 0x4695c0, 0x4695e0, 0x4699a0, 0x56b820, 0x488240,
        ("0932bb72ce4cb83f62d9ae3d7a3265fcdeca6c2f0738ea5b069ef641ba0a20e5",
         "d2f3277915e7fc4e54efb52c299c01154818a600e84f4ff02da4e2e8900f0ef0",
         "ed5a7514c8eef1c66122b38785243deaa715d11cbd25b19967846c12060db335")),
}


def word(value):
    return value & 0xffffffff


def words(*values):
    return b"".join(word(value).to_bytes(4, "little") for value in values)


def fixture(profile, index, *, entry=FLUSH, stream=STREAM, flags=0xa, pending=0, descriptor=3,
            max_descriptor=64, device_flags=0, allocate=False, write=0, seek=41, fail=False):
    _, _, delta, _, _, invalid, table, counter, _ = profile
    rng = random.Random(0x32d0b1 + index)
    stack = 0x61200800 + 4 * (index % 8)
    regs = [rng.getrandbits(32) for _ in range(8)]
    regs[4] = stack
    depth = index % 3
    ch = (rng.getrandbits(24) << 8) | (0, 0x7f, 0x80, 0xff)[index % 4]
    rows = [(stack - 0x100, rng.randbytes(0x100)), (stack, words(RETURN, ch, stream)),
            (stream, words(BUFFER + pending, -1, BUFFER, flags, descriptor, 0, 8)),
            (BUFFER, rng.randbytes(16)), (invalid + 4, bytes([device_flags])),
            (counter, words(0xffffffff if index % 2 else rng.getrandbits(32))),
            (table - 0x1c, words(max_descriptor))]
    if entry == DEVICE:
        rows[1] = (stack, words(RETURN, descriptor))
    # The table index uses signed SAR even if an unsigned descriptor passes
    # the range test. A deliberately high limit reaches that signed index.
    signed_descriptor = word(descriptor) - (1 << 32 if word(descriptor) & 0x80000000 else 0)
    if signed_descriptor != -1 or (entry == DEVICE and word(descriptor) < max_descriptor):
        slot = word(table + (signed_descriptor >> 5) * 4)
        if slot != table - 0x1c:
            rows.append((slot, words(RECORDS)))
        rows.append((RECORDS + (descriptor & 0x1f) * 40 + 4, bytes([device_flags])))
    expected = (device_flags & 0x40 if word(descriptor) < max_descriptor else 0) if entry == DEVICE else (
        0xffffffff if fail else ch & 0xff)
    return dict(id=index, entry=entry-delta, exit_entry=RETURN, return_address=RETURN, exit={},
        stream=stream, descriptor=word(descriptor), buffer=BUFFER, pending=word(pending),
        allocation=BUFFER if allocate else 0, write=write, seek=word(seek), character=ch, result=expected,
        initial_banks=[dict(address=address, hex=data.hex()) for address, data in rows],
        entry_abi=dict(gp=regs, eflags=0x202 | (rng.getrandbits(12) & 0xcd5), fs_base=0x61211000,
            mxcsr=0x1f80 | ((index % 4) << 13), x87_control_word=0x37f, x87_status=((8-depth) & 7) << 11,
            x87_tag=(1 << ((8-depth)*2))-1, x87_values=["0000000000000080ff3f", "00000000000000800040"][:depth],
            xmm=[f"{rng.getrandbits(128):032x}" for _ in range(8)]))


def fixtures(profile):
    stdout, stderr = profile[3:5]
    scenarios = [
        dict(flags=0, fail=True), dict(flags=0x42, fail=True), dict(flags=0x83, fail=True),
        dict(flags=0x99, pending=3),
        dict(flags=2, allocate=True), dict(flags=2, write=0), dict(flags=2, write=-1, fail=True),
        dict(flags=0x102, pending=6), dict(flags=0xa, pending=3, write=2, fail=True),
        dict(flags=0xa, pending=3, write=-1, fail=True), dict(flags=0xa, pending=-3, fail=True),
        dict(flags=0xa, device_flags=0x20), dict(flags=0xa, device_flags=0x20, seek=-1),
        dict(flags=0xa, descriptor=-1), dict(flags=0xa, descriptor=-1, device_flags=0x20),
        dict(stream=stdout, flags=2, descriptor=1, device_flags=0x40),
        dict(stream=stdout, flags=2, descriptor=1, device_flags=0xc0, write=-1, fail=True),
        dict(stream=stderr, flags=2, descriptor=2, device_flags=0x40),
        dict(stream=stderr, flags=2, descriptor=2, device_flags=0, allocate=True),
        dict(stream=stderr, flags=2, descriptor=2, device_flags=0, write=0),
        dict(stream=stdout, flags=2, descriptor=-1, allocate=True),
        dict(flags=0xa, descriptor=0x80000020, device_flags=0x20),
    ]
    for descriptor, limit in ((0,1), (31,32), (32,64), (63,64), (64,64), (-1,64),
                              (0xffffffc1,0xffffffff), (0x8000002f,0x80000030)):
        for flags in (0, 0x40, 0x80, 0xe0):
            scenarios.append(dict(entry=DEVICE, descriptor=descriptor, max_descriptor=limit, device_flags=flags))
    return [fixture(profile, i, **scenario) for i, scenario in enumerate(scenarios)]


def verify(label, binary, folder):
    folder.mkdir()
    profile = PROFILES[label]
    path, pin, delta = profile[:3]
    assert sha256(path.read_bytes()).hexdigest() == pin
    rows = fixtures(profile)
    first_buffered = rows[13]
    mutation = dict(first_buffered, id=len(rows), redirect_byte=dict(address=BUFFER+12, byte=0x4b))
    requests = folder / "requests.json"
    requests.write_text(json.dumps([*rows, mutation], separators=(",", ":")))
    native = json.loads(subprocess.check_output([binary, label, requests], timeout=90))
    native_mutation = native.pop()
    code = _Code(Xbe(path), ".text")
    bodies, listings = {}, {}
    for entry, count, expected in zip((FLUSH, DEVICE, ALLOCATE), (105,13,19), profile[-1], strict=True):
        actual = entry - delta
        sites = sorted(complete_body(code, actual).code)
        listing = "".join(f"{site:08x} {code.at(site).bytes.hex()} {code.at(site).mnemonic} {code.at(site).op_str}\n"
                          for site in sites)
        digest = sha256(listing.encode()).hexdigest()
        assert len(sites) == count and digest == expected, (hex(actual), len(sites), digest)
        bodies[entry] = set(sites)
        listings[hex(actual)] = dict(sites=count, listing_sha256=digest)

    segments, prefixes, comparisons, observed, external = [], [], [], set(), {}
    mutation_prefix_id = None
    for row, (raw, literal) in zip(rows, native, strict=True):
        assert raw == literal, (label, row["id"], "callback modes differ")
        for packet in raw:
            segment = {key: packet[key] for key in ("entry", "exit_entry", "entry_abi", "initial_banks")}
            segment.update(id=len(segments), return_address=RETURN, exit={})
            segments.append(segment)
            comparisons.append((packet["exit"], packet))
            if packet["exit_entry"] != RETURN:
                edge = hex(packet["exit_entry"])
                external[edge] = external.get(edge, 0) + 1
            for pc in packet["instructions"]:
                direct_mutation_control = row == first_buffered and pc == 0x32d18f-delta
                if pc not in observed or pc in (0x32d15d-delta, 0x33228b-delta) or direct_mutation_control:
                    prefixes.append((segment, pc, packet["prefix_abi"][str(pc)]))
                    if direct_mutation_control:
                        mutation_prefix_id = len(prefixes) - 1
                observed.add(pc)

    assert mutation_prefix_id is not None
    mutation_prefix_id += len(segments)
    for original, at, expected_abi in prefixes:
        segments.append(dict(original, id=len(segments), exit_entry=at))
        comparisons.append((expected_abi, None))
    assert set.union(*bodies.values()) == observed, sorted(set.union(*bodies.values()) - observed)
    selected = dict(address_map={}, entries={f"{row['entry']:x}":row["entry"] for row in segments},
                    instruction_map={f"{pc:x}":pc for pc in sorted(observed)})
    image = "1.5" if label == "tu15" else "1.1"
    original = execute(dict(image=image, cases=segments), selected, folder / "physical")
    writes = 0
    for expected, (abi, native_packet) in zip(original["cases"], comparisons, strict=True):
        context = label, expected["id"], hex(expected["entry"]), hex(expected["exit_entry"])
        for key in ("gp", "eflags", "mxcsr", "x87_control_word", "x87_status", "x87_tag", "x87_values", "xmm"):
            assert abi[key] == expected["exit"][key], (context, key, abi[key], expected["exit"][key])
        if native_packet is not None:
            for key in ("instructions", "writes", "final_banks"):
                assert native_packet[key] == expected[key], (context, key, next((i for i,(a,b) in
                    enumerate(zip(native_packet[key], expected[key])) if a!=b), None))
            writes += len(expected["writes"])
    # Run the unchanged original from exactly the mutated instruction boundary,
    # using its hardware-captured live state and the two changed registers.
    original_prefix = original["cases"][mutation_prefix_id]
    assert original_prefix["exit_entry"] == 0x32d18f-delta
    entry_abi = dict(original_prefix["exit"], gp=list(original_prefix["exit"]["gp"]))
    entry_abi["fs_base"] = first_buffered["entry_abi"]["fs_base"]
    entry_abi["gp"][0] = mutation["redirect_byte"]["address"]
    entry_abi["gp"][1] = (entry_abi["gp"][1] & ~0xff) | mutation["redirect_byte"]["byte"]
    mutation_packet, = native_mutation[0]
    assert native_mutation[0] == native_mutation[1]
    resumed = dict(id=0, entry=0x32d18f-delta, exit_entry=RETURN, return_address=RETURN, exit={},
                   entry_abi=entry_abi, initial_banks=original_prefix["final_banks"])
    mutation_after, = execute(dict(image=image, cases=[resumed]), selected, folder/"mutation")["cases"]
    for key in ("gp", "eflags", "mxcsr", "x87_control_word", "x87_status", "x87_tag", "x87_values", "xmm"):
        assert mutation_packet["exit"][key] == mutation_after["exit"][key], (label, "mutation", key)
    assert mutation_packet["final_banks"] == mutation_after["final_banks"], (label, "mutated final banks")
    assert mutation_packet["writes"] == original_prefix["writes"]+mutation_after["writes"], (label, "mutated stores")
    assert mutation_packet["instructions"] == original_prefix["instructions"]+mutation_after["instructions"], (
        label, "mutated instructions")
    return dict(image_sha256=pin, authenticated_bodies=listings, original_returns=len(rows),
        original_segments=len(segments)-len(prefixes), original_prefix_abi=len(prefixes),
        total_native_comparisons=2*(len(segments)+1), mode_candidates_equal=True, ordered_stores=writes,
        directed_live_byte_store_mutations=1,
        external_boundaries=external, original_instruction_patches=original["original_instruction_patches"],
        source_instruction_steps=original["single_stepped_original_instructions"], backend=original["oracle_backend"])


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler", default="g++")
    p.add_argument("--sanitizers", action="store_true")
    p.add_argument("--report", required=True, type=Path)
    args = p.parse_args()
    if "HALO2_TEST_SCRATCH" not in os.environ:
        p.error("Run through tools/run_test.py")
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"])
    binary = scratch / "native-crt-flush"
    command = [args.compiler, "-std=c++20", "-O2", "-fno-fast-math", "-Isrc", "-Iinclude", "-Itests",
               DRIVER, "-o", str(binary)]
    if args.sanitizers:
        command += ["-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-fno-omit-frame-pointer"]
    outcome = dict(passed=False, owned_scratch=str(scratch), retained_large_artifacts=[], compile_command=command,
        source_sha256={name:sha256((ROOT/name).read_bytes()).hexdigest() for name in (
            HEADER, DRIVER, str(Path(__file__).relative_to(ROOT)), "tools/oracle_sandbox_first_person_hardware_tu15.py",
            "src/physics/runtime/native_tu15_crt_descriptor_mode.hpp", "src/physics/runtime/native_tu15_crt_stream_buffer.hpp",
            "tests/native_tu15_frame_misc_harness.hpp")})
    args.report.parent.mkdir(parents=True, exist_ok=True)
    try:
        built = subprocess.run(command, capture_output=True, text=True, timeout=180, cwd=ROOT)
        if built.returncode:
            outcome["compiler_diagnostics"] = built.stderr[-4000:]
            print(outcome["compiler_diagnostics"])
            built.check_returncode()
        with ThreadPoolExecutor(2) as pool:
            jobs = {label: pool.submit(verify, label, binary, scratch/label) for label in PROFILES}
            outcome["images"] = {label: job.result() for label, job in jobs.items()}
        outcome["passed"] = True
    except BaseException as error:
        outcome["error"] = repr(error)
        raise
    finally:
        args.report.write_text(json.dumps(outcome, indent=2, sort_keys=True) + "\n")


if __name__ == "__main__":
    main()
