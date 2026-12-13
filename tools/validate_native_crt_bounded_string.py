#!/usr/bin/env python3
"""Compare both CRT bounded byte-copy images and their live boundaries."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import random
import re
import subprocess

from native_frame_misc_replacements import OWNERS, body, digest
from native_live_support_leaves_replacements import canonical_form, store_sites
from oracle_smg_firing_1_1 import ROOT, Xbe, _Code, _trace
from validate_native_crt_bounded_utf16 import compare, hardware_with_input_controls, word
from validate_native_crt_descriptor_mode import PROFILES, fixture, sha


ENTRY, RETURN = 0x32A4E0, 0x63000000
DATA, DESTINATION, GUARD = 0x61700000, 0x61700080, 0x61901000
HEADER = ROOT / "src/physics/runtime/native_tu15_crt_bounded_string.hpp"
DRIVER = ROOT / "tests/native_tu15_crt_bounded_string_tests.cpp"
LISTING = {
    "tu15": "c2212fa5a83e0fbb63926ea9092cab3cbc0563d91b52ecb15850bb61ec146a96",
    "mappack11": "98eee085ab58b385ebea8bc0e5ef9f01ccc2dfceeb1134e129660523a94006c5",
}
PROVIDERS = (
    "audio/source_startup_sound_storage_tu15_generated.cpp",
    "campaign/scripting/source_recorded_animation_tu15_generated.cpp",
    "campaign/source_level_handles_new_map_tu15_generated.cpp",
    "physics/physics_live_support_tu15_generated.cpp",
    "platform/source_final_startup_storage_tu15_generated.cpp",
    "rendering/renderer/source_render_object_startup_tu15_generated.cpp",
    "rendering/renderer/source_renderer_debug_storage_tu15_generated.cpp",
    "rendering/renderer/source_renderer_transparent_storage_tu15_generated.cpp",
    "ui/source_ui_script_startup_tu15_generated.cpp",
)
LEGACY_PROVIDERS = {
    "physics/physics_pool_startup_runtime_generated.cpp": ("stores", "ab7c751366406f6199f95bc99b667617fb458954ebb5f6b69b8375a1ea32ba07"),
    "physics/runtime/physics_world_runtime_generated.cpp": ("plain", "8014bd2ed226a5914a6b53131a921c4337f22ab0c1a10bae7b235db17844e6ea"),
    "gameplay/units/unit_object_runtime_generated.cpp": ("fixed-mappack", "7d7b7e055ee47d64fce147eafe7969e5631240ebdcc9b52aca54a91dd7488c91"),
}


def make_row(profile, index, source, destination, count, data, direction=0):
    row = fixture(profile, index, 0, 0, True)
    row["entry"] = ENTRY - profile[2]
    abi = row["entry_abi"]
    abi["eflags"] = abi["eflags"] & ~0x400 | direction
    sp = abi["gp"][4]
    rng = random.Random(ENTRY + index)
    storage = bytearray(rng.randbytes(0x100))
    if DATA <= source < DATA + len(storage):
        start = source - DATA
        storage[start:start + len(data)] = data
    banks = [(sp - 16, rng.randbytes(16) + b"".join(map(word, (RETURN, destination, source, count)))),
             (DATA, storage), (GUARD - 32, rng.randbytes(32))]
    row["initial_banks"] = [dict(address=p, hex=bank.hex()) for p, bank in banks]
    return row


def make_cases(profile):
    delta = profile[2]
    normal, mutations, faults = [], [], []
    for direction in (0, 0x400):
        for skew in range(4):
            for count, text in ((1, b"A"), (2, b"\0A"), (3, b"ABC"), (4, b"A\0BC"),
                                (5, b"AB\0CD"), (7, b"ABC\0DEF"), (8, b"\0ABCDEFG"),
                                (8, b"ABCD\0EFG"), (12, b"A\0BCDEFGHIJK"),
                                (5, b"ABCD\0"), (12, b"\x80\x80\x80\x80ABCDEF\x80G"),
                                (19, b"ABCDEF\0HIJKLMNOPQRS")):
                normal.append(make_row(profile, len(normal), DATA + skew,
                                       DESTINATION + ((skew + count) & 3), count, text, direction))
        for gap in (-5, -3, -1, 0, 1, 3, 5):
            normal.append(make_row(profile, len(normal), DATA + 16, DATA + 16 + gap, 10,
                                   b"ABCDEF\0HIJ", direction))
    normal.append(make_row(profile, len(normal), 0, 0, 0, b""))

    for site, skip, gp, memory in (
        (0x32A4E4, 0, [[7, 0xBAADF00D]], []),
        (0x32A50C, 0, [[6, DATA + 5]], []),
        (0x32A511, 0, [[0, 0x12345678], [7, DESTINATION + 20]], []),
        (0x32A594, 1, [[6, DATA + 20]], [[DATA + 20, 0x44434241]]),
        (0x32A59D, 0, [], [[DATA + 1, 0x44434200]]),
        (0x32A59D, 0, [[6, DATA + 20]], [[DATA + 20, 0x44434241]]),
        (0x32A585, 0, [[2, 0x89234500], [7, DESTINATION + 20]], []),
        (0x32A556, 0, [[0, 0x5432349E]], []),
        (0x32A5E9, 1, [[0, 0xA023457A]], []),
        (0x32A573, 0, [[0, 0x0724567C]], []),
        (0x32A5FC, 0, [], []),
    ):
        source = DATA + (site in (0x32A50C, 0x32A511, 0x32A556))
        destination = DESTINATION + (site == 0x32A556)
        count = 12 if site == 0x32A5FC else 15
        text = b"ABCDEFGHIJKLMNO" if site in (0x32A594, 0x32A585) else b"A\0CDEFGHIJKLMNO"
        if site == 0x32A556:
            text = b"\0BCDEFGHIJKLMNO"
        row = make_row(profile, len(normal) + len(mutations), source, destination, count, text)
        if site == 0x32A5FC:
            memory = [[row["entry_abi"]["gp"][4] + 4, DESTINATION + 7]]
        row["mutation"] = dict(site=site - delta, skip=skip, gp=gp, words=memory)
        mutations.append(row)

    for site, fault, width, write, source, destination, count, data, registers in (
        (0x32A4E4, GUARD + 0x1000, 4, True, DATA, DESTINATION, 8, b"ABCDEFGH", [[4, GUARD + 0x1004]]),
        (0x32A4ED, GUARD + 0x1000, 4, True, DATA, DESTINATION, 8, b"ABCDEFGH", [[4, GUARD + 0x1004]]),
        (0x32A4EE, GUARD + 0x1000, 4, True, DATA, DESTINATION, 8, b"ABCDEFGH", [[4, GUARD + 0x1004]]),
        (0x32A584, GUARD + 0x1000, 4, False, DATA, DESTINATION, 0, b"", [[4, GUARD + 0x1000]]),
        (0x32A50C, GUARD, 1, False, GUARD - 1, DESTINATION, 3, b"", [[6, GUARD]]),
        (0x32A511, 0, 1, True, DATA + 1, 0, 3, b"ABC", []),
        (0x32A533, 0, 1, False, 0, DESTINATION, 1, b"", []),
        (0x32A538, 0, 1, True, DATA, 0, 1, b"A", []),
        (0x32A594, 0, 4, False, 0, DESTINATION, 4, b"", []),
        (0x32A59D, GUARD, 4, False, DATA, DESTINATION, 8, b"ABCDEFGH", [[6, GUARD - 2]]),
        (0x32A585, GUARD, 4, True, DATA, GUARD - 2, 8, b"ABCDEFGH", []),
        (0x32A5E9, GUARD, 4, True, DATA, GUARD - 4, 8, b"A\0CDEFGH", []),
        (0x32A573, GUARD, 1, True, DATA, GUARD - 1, 2, b"\0A", []),
    ):
        row = make_row(profile, len(normal) + len(mutations) + len(faults), source, destination, count, data)
        row.update(exit_entry=site - delta, fault=dict(instruction=site - delta, address=fault, width=width, write=write))
        if registers:
            row["mutation"] = dict(site=site - delta, gp=registers)
        faults.append(row)
    return normal, mutations, faults


def physical(label, folder, execute, tracer_sha):
    profile = PROFILES[label]
    path, pin, delta = profile[:3]
    assert sha(path) == pin
    decoder = _Code(Xbe(path), ".text")
    entry = ENTRY - delta
    sites = sorted(_trace(decoder, entry, {entry}).code)
    listing = "".join(f"{pc:08x} {decoder.at(pc).bytes.hex()} {decoder.at(pc).mnemonic} {decoder.at(pc).op_str}\n"
                      for pc in sites)
    assert len(sites) == 109 and sha256(listing.encode()).hexdigest() == LISTING[label]
    selected = dict(address_map={}, entries={f"{entry:x}": entry},
                    instruction_map={f"{pc:x}": pc for pc in sites})
    normal, mutations, faults = make_cases(profile)
    rows = normal + mutations + faults
    image = "1.5" if label == "tu15" else "1.1"
    returned = execute(dict(image=image, cases=rows), selected, folder / "returns")
    for row, capture in zip(mutations, returned["cases"][len(normal):len(normal) + len(mutations)], strict=True):
        assert capture["instructions"].count(row["mutation"]["site"]) > row["mutation"].get("skip", 0), row
    prefixes = {}
    for observed in returned["cases"][:len(normal)]:
        hits = {}
        for pc in observed["instructions"]:
            count = hits.get(pc, 0)
            hits[pc] = count + 1
            if count < 2 and (pc, count) not in prefixes:
                prefixes[pc, count] = dict(rows[observed["id"]], id=len(rows) + len(prefixes),
                                           exit_entry=pc, before_repeat=count)
    assert {pc for pc, _ in prefixes} == set(sites), sorted(set(sites) - {pc for pc, _ in prefixes})
    interrupted = execute(dict(image=image, cases=list(prefixes.values())), selected, folder / "prefixes")
    requests = folder / "requests.json"
    requests.write_text(json.dumps(rows + list(prefixes.values()), separators=(",", ":")))
    corpus = returned["cases"] + interrupted["cases"]
    return requests, corpus, dict(
        entry=hex(entry), image_sha256=pin, listing_sha256=LISTING[label], original_sites=len(sites),
        returns=len(normal), callback_returns=len(mutations), physical_faults=len(faults),
        prefixes=len(prefixes), original_instruction_patches=returned["original_instruction_patches"],
        hardware_steps=sum(run["single_stepped_original_instructions"] for run in (returned, interrupted)),
        reference_backend=returned["oracle_backend"], generated_tracer_sha256=tracer_sha)


def authenticate_callers():
    decoder = _Code(Xbe(PROFILES["tu15"][0]), ".text")
    owners = {}
    for path in PROVIDERS:
        source = (ROOT / "src" / path).read_text()
        original = body(source, f"{ENTRY:x}")
        assert digest(original) in OWNERS[f"{ENTRY:x}"]["pin"]
        calls = re.findall(r"s.push\(0x([0-9a-f]+)u,(?:selected\()?0x([0-9a-f]+)u(?:,s.image\))?\);run_32a4e0\(s\)", source)
        for site, resume in calls:
            call = decoder.at(int(site, 16))
            assert call.mnemonic == "call" and call.operands[0].imm == ENTRY and call.address + call.size == int(resume, 16)
        assert source.count("case 0x32a4e0u:run_32a4e0(s);break;") == 1
        owners[path] = dict(body_sha256=digest(original), direct_calls=calls)
    canonical = {}
    for path, (shape, pin) in LEGACY_PROVIDERS.items():
        source = (ROOT / "src" / path).read_text()
        original = body(source, "326970")
        assert digest(original) == pin
        if shape == "stores":
            sites = store_sites(source, "326970")
            assert len(sites) == 13 and all(store == pc - PROFILES["mappack11"][2] for pc, store in sites.items())
        if shape != "fixed-mappack":
            assert canonical_form(source, "326970") == shape
        assert source.count("case 0x326970u:run_326970(s);break;") == 1
        canonical[path] = dict(body_sha256=pin, shape=shape)
    return dict(tu15=owners, legacy=canonical)


def compare_pool(binary, folder, request, corpus):
    from copy import deepcopy

    requests = json.loads(request.read_text())
    expected = deepcopy(corpus)
    for fixture in requests:
        fixture["legacy_pool"] = True
    for case in expected:
        for store in case["writes"]:
            store["instruction"] -= PROFILES["mappack11"][2]
    pool_request = folder / "pool-requests.json"
    pool_request.write_text(json.dumps(requests, separators=(",", ":")))
    return compare(binary, "pool-tu15", pool_request, expected)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report", type=Path, required=True)
    parser.add_argument("--compiler", action="append")
    parser.add_argument("--sanitizers", action="store_true")
    args = parser.parse_args()
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    inputs = {str(p.relative_to(ROOT)): sha(p) for p in (HEADER, DRIVER, Path(__file__),
              ROOT / "src/physics/runtime/native_crt_stack_store.hpp",
              ROOT / "src/platform/native_tu15_crt_strncpy_systems.hpp",
              ROOT / "tools/validate_native_crt_bounded_utf16.py",
              ROOT / "tools/sandbox_first_person_hardware_trace_tu15.cpp")}
    report = dict(passed=False, owned_scratch=str(scratch), retained_large_artifacts=[], input_sha256=inputs, results=[])
    try:
        report["providers"] = authenticate_callers()
        execute, tracer_sha = hardware_with_input_controls(scratch)
        with ThreadPoolExecutor(max_workers=2) as pool:
            jobs = {label: pool.submit(physical, label, scratch / label, execute, tracer_sha) for label in PROFILES}
            corpora = {label: job.result() for label, job in jobs.items()}
        report["original"] = {label: cases[2] for label, cases in corpora.items()}
        for compiler in args.compiler or ["g++", "clang++"]:
            binary = scratch / ("bounded-string-" + Path(compiler).name)
            command = [compiler, "-std=c++20", "-O2", "-fno-fast-math", "-ffp-contract=off", "-frounding-math",
                       *[f"-I{ROOT/p}" for p in ("src", "include", "tests")], str(DRIVER), "-o", str(binary)]
            if args.sanitizers:
                command[1:1] = ["-fsanitize=address,undefined", "-fno-omit-frame-pointer"]
            build = subprocess.run(command, capture_output=True, text=True, timeout=220)
            if build.returncode:
                raise ValueError(build.stderr[-8000:])
            profiles = {label: compare(binary, label, *cases[:2]) for label, cases in corpora.items()}
            profiles["pool-tu15"] = compare_pool(binary, scratch, *corpora["tu15"][:2])
            report["results"].append(dict(compiler=compiler, command=command, profiles=profiles))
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
