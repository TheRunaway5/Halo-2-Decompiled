#!/usr/bin/env python3
"""Match last-byte search, repeated comparisons and faults against original i386."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import subprocess

from native_model_marker_lookup_replacements import digest, function
from oracle_smg_firing_1_1 import ROOT, Xbe, _Code, _trace
from validate_native_crt_bounded_string import DRIVER, make_row
from validate_native_crt_bounded_utf16 import compare, hardware_with_input_controls, replace_once, word
from validate_native_crt_descriptor_mode import PROFILES, sha


ENTRY, RETURN = 0x32C0A0, 0x63000000
SCAN_END, SCAN_BACK, VERIFY = 0x32C0AC, 0x32C0BA, 0x32C0BF
DATA, GUARD = 0x61700000, 0x61901000
HEADER = ROOT / "src/physics/runtime/native_crt_reverse_byte_search.hpp"
PROVIDER = ROOT / "src/campaign/source_campaign_completion_tu15_generated.cpp"
BODY_PIN = "03bd9e3cd76465fddcc2d76b9604475d5a70b281d08f036bcd68b7b8e9d95fc6"
LISTING = {
    "tu15": "8e682646ae8d4e888752c4c2d50c8b57381c16d2e06370f557891fafe6e222f0",
    "mappack11": "9690995715135bc9fa6c545828bfb13a3808825d3d12c4b5a06635f43925ea8d",
}


def scas_observer(tracer, script):
    # Emit the repository's terminal REP callback after exhausting count.
    # A successful SCAS match leaves the repeated loop immediately instead.
    # Capstone spells this prefix `repne`, while the base hardware bridge
    # previously marked only unconditional REP instructions as repeated.
    script = replace_once(script, "repeated=i.mnemonic.startswith('rep ')",
                          "repeated=i.mnemonic.startswith(('rep ', 'repne '))")
    tracer = replace_once(tracer, 'if(i.repeated&&repetitions&&std::uint32_t(r.rip)!=old) {',
                          'if(i.repeated&&repetitions&&std::uint32_t(r.rip)!=old&&!(r.eflags&0x40)) {')
    return tracer, script


def row(profile, index, address, target, text, direction=0):
    case = make_row(profile, index, target, address, 0, b"", direction)
    case["entry"] = ENTRY - profile[2]
    if text:
        banks = case["initial_banks"]
        for bank in banks:
            start = address - bank["address"]
            existing = bytearray.fromhex(bank["hex"])
            if 0 <= start and start + len(text) <= len(existing):
                existing[start:start + len(text)] = text
                bank["hex"] = existing.hex()
                break
        else:
            banks.append(dict(address=address, hex=text.hex()))
    return case


def fixtures(profile):
    delta = profile[2]
    cases, mutations, faults = [], [], []
    for skew in range(4):
        for target, text in ((0, b"\0"), (65, b"\0"), (0, b"ab\0"), (65, b"AAA\0"),
                             (65, b"ABAABA\0"), (65, b"ABBBBB\0"), (90, b"NO Z IN END?\0"),
                             (0x80, b"\x80A\x80Z\0"), (0x123400FF, b"\xffb\xffZ\0"),
                             (65, b"B" * 32 + b"A" + b"b" * 32 + b"\0"), (65, b"B" * 96 + b"\0")):
            cases.append(row(profile, len(cases), DATA + skew, target, text))
    for initial, target, text in ((16, 0, b"\0"), (16, 65, b"A"), (17, 65, b"AB"), (20, 65, b"ABBBA")):
        case = row(profile, len(cases), DATA + 15, target, b"\0" + text + b"\0", 0x400)
        stack = case["entry_abi"]["gp"][4]
        bank = case["initial_banks"][0]
        data = bytearray.fromhex(bank["hex"])
        location = stack + 8 - bank["address"]
        data[location:location + 4] = word(DATA + initial)
        bank["hex"] = data.hex()
        cases.append(case)

    for site, skip, registers, edits, direction in (
        (SCAN_END, 0, [[0, 65]], [], None),
        (SCAN_END, 1, [[7, DATA + 3]], [], None),
        (SCAN_END, 1, [[7, DATA + 3]], [[DATA, 0x42410042]], 0x400),
        (SCAN_BACK, 0, [[1, 0]], [], None),
        (SCAN_BACK, 1, [[0, 90]], [], None),
        (SCAN_BACK, 1, [[7, DATA + 1]], [], 0),
        (SCAN_BACK, 3, [[7, DATA + 1], [1, 1]], [], 0x400),
        (VERIFY, 0, [[7, DATA + 1]], [[DATA, 0x00414141]], None),
        (VERIFY, 0, [[0, 65]], [[DATA, 0x00424242]], None),
    ):
        text = b"ABBA\0" if skip < 3 else b"BBBB\0"
        case = row(profile, len(cases) + len(mutations), DATA + 8, 65, text)
        registers = [[reg, value + 8 if reg == 7 else value] for reg, value in registers]
        edits = [[address + 8, value] for address, value in edits]
        change = dict(site=site - delta, skip=skip, gp=registers, words=edits)
        if direction is not None:
            change["direction"] = direction
        case["mutation"] = change
        mutations.append(case)

    for site, address, width, write, src, target, text, direction, changed in (
        (SCAN_END, 0, 1, False, 0, 65, b"", 0, None),
        (SCAN_END, GUARD, 1, False, GUARD - 3, 65, b"ABC", 0, None),
        (SCAN_END, GUARD - 8193, 1, False, GUARD - 8192, 65, b"A", 0x400, None),
        (SCAN_BACK, GUARD, 1, False, DATA, 65, b"ABBA\0", 0, [[7, GUARD]]),
        (SCAN_BACK, GUARD, 1, False, DATA, 65, b"ABBA\0", 0, [[7, GUARD - 2]]),
        (VERIFY, 0, 1, False, DATA, 65, b"ABBA\0", 0, [[7, 0]]),
        (ENTRY, GUARD, 4, True, DATA, 65, b"ABBA\0", 0, [[4, GUARD + 4]]),
        (0x32C0A3, GUARD, 4, True, DATA, 65, b"ABBA\0", 0, [[4, GUARD + 4]]),
        (0x32C0CB, GUARD, 4, False, DATA, 65, b"ABBA\0", 0, [[5, GUARD]]),
        (0x32C0CC, GUARD, 4, False, DATA, 65, b"ABBA\0", 0, [[4, GUARD]]),
    ):
        case = row(profile, len(cases) + len(mutations) + len(faults), src, target, text, direction)
        case.update(exit_entry=site - delta, fault=dict(instruction=site - delta, address=address, width=width, write=write))
        if changed is not None:
            mutation = dict(site=site - delta, gp=changed)
            if site == SCAN_BACK and changed == [[7, GUARD - 2]]:
                mutation.update(direction=0, gp=[*changed, [1, 3]], words=[[GUARD - 4, 0x42424242]])
            case["mutation"] = mutation
        faults.append(case)
    return cases, mutations, faults


def physical(label, folder, execute, tracer_sha):
    profile = PROFILES[label]
    path, image_pin, delta = profile[:3]
    assert sha(path) == image_pin
    decoder = _Code(Xbe(path), ".text")
    entry = ENTRY - delta
    sites = sorted(_trace(decoder, entry, {entry}).code)
    listing = "".join(f"{pc:08x} {decoder.at(pc).bytes.hex()} {decoder.at(pc).mnemonic} {decoder.at(pc).op_str}\n"
                      for pc in sites)
    assert len(sites) == 23 and sha256(listing.encode()).hexdigest() == LISTING[label]
    selected = dict(address_map={}, entries={f"{entry:x}": entry},
                    instruction_map={f"{pc:x}": pc for pc in sites})
    cases, mutations, faults = fixtures(profile)
    rows = cases + mutations + faults
    image = "1.5" if label == "tu15" else "1.1"
    complete = execute(dict(image=image, cases=rows), selected, folder / "returns")
    observed_cases = complete["cases"]
    for mutation, observed in zip(mutations, observed_cases[len(cases):len(cases)+len(mutations)], strict=True):
        change = mutation["mutation"]
        assert observed["instructions"].count(change["site"]) > change.get("skip", 0), (label, mutation["id"], change)

    prefixes = {}
    for result in observed_cases[:len(cases)]:
        counts = {}
        for pc in result["instructions"]:
            hit = counts.get(pc, 0)
            counts[pc] = hit + 1
            if hit in (0, 1, 2, 5, 17, 31, 32, 63, 64, 95, 96) and (pc, hit) not in prefixes:
                prefixes[pc, hit] = dict(rows[result["id"]], id=len(rows) + len(prefixes),
                                         exit_entry=pc, before_repeat=hit)
    assert {pc for pc, _ in prefixes} == set(sites)
    more = execute(dict(image=image, cases=list(prefixes.values())), selected, folder / "prefixes")
    request = folder / "requests.json"
    request.write_text(json.dumps(rows + list(prefixes.values()), separators=(",", ":")))
    return request, observed_cases + more["cases"], dict(
        entry=hex(entry), image_sha256=image_pin, listing_sha256=LISTING[label], sites=len(sites),
        returns=len(cases), live_observer_mutations=len(mutations), physical_faults=len(faults),
        interrupted_prefixes=len(prefixes), repeat_prefixes=sum(pc + delta in (SCAN_END, SCAN_BACK) for pc, _ in prefixes),
        original_instruction_patches=complete["original_instruction_patches"],
        hardware_steps=sum(run["single_stepped_original_instructions"] for run in (complete, more)),
        backend=complete["oracle_backend"], generated_tracer_sha256=tracer_sha)


def authenticate_provider():
    source = PROVIDER.read_text()
    original = function(source, "run_32c0a0")
    body_pin = digest(original.replace("WorldState &s", "STATE &s", 1))
    public = function(source, "source_run_campaign_completion_tu15")
    route = "case 0x32c0a0u:run_32c0a0(s);"
    assert body_pin == BODY_PIN and original.count("s.services.instruction(0x32c0") == 25
    assert public.count(route) == 1 and "constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;" in public
    assert function(source, "dispatch").count(route) == 1
    direct = re.findall(r"s.push\(0x([0-9a-f]+)u,0x([0-9a-f]+)u\);run_32c0a0\(s\)", source)
    decoder = _Code(Xbe(PROFILES["tu15"][0]), ".text")
    for pc, resume in direct:
        call = decoder.at(int(pc, 16))
        assert call.mnemonic == "call" and call.operands[0].imm == ENTRY and call.address + call.size == int(resume, 16)
    return dict(provider=str(PROVIDER.relative_to(ROOT)), canonical_sha256=sha(PROVIDER), body_pin=body_pin, direct_calls=direct)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--report", type=Path, required=True)
    ap.add_argument("--compiler", action="append")
    ap.add_argument("--sanitizers", action="store_true")
    args = ap.parse_args()
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    paths = (HEADER, DRIVER, PROVIDER, Path(__file__), ROOT / "src/physics/runtime/native_crt_stack_store.hpp",
             ROOT / "tools/validate_native_crt_bounded_utf16.py", ROOT / "tools/validate_native_crt_bounded_string.py")
    inputs = {str(path.relative_to(ROOT)): sha(path) for path in paths}
    report = dict(passed=False, inputs=inputs, owned_scratch=str(scratch), results=[], retained_large_artifacts=[])
    try:
        report["production"] = authenticate_provider()
        execute, tracer_sha = hardware_with_input_controls(scratch, customize=scas_observer)
        with ThreadPoolExecutor(max_workers=2) as pool:
            jobs = {label: pool.submit(physical, label, scratch / label, execute, tracer_sha) for label in PROFILES}
            corpora = {label: task.result() for label, task in jobs.items()}
        report["original"] = {label: data[2] for label, data in corpora.items()}
        for compiler in args.compiler or ["g++", "clang++"]:
            binary = scratch / ("byte-search-" + Path(compiler).name)
            command = [compiler, "-std=c++20", "-O2", "-fno-fast-math", "-ffp-contract=off", "-frounding-math",
                       "-DHALO2_TEST_CRT_REVERSE_BYTE_SEARCH", *[f"-I{ROOT/p}" for p in ("src", "include", "tests")],
                       str(DRIVER), "-o", str(binary)]
            if args.sanitizers:
                command[1:1] = ["-fsanitize=address,undefined", "-fno-omit-frame-pointer"]
            build = subprocess.run(command, capture_output=True, text=True, timeout=220)
            if build.returncode:
                raise ValueError(build.stderr[-7000:])
            report["results"].append(dict(compiler=compiler, command=command, profiles={
                label: compare(binary, label, *data[:2]) for label, data in corpora.items()}))
        assert all(sha(ROOT / path) == value for path, value in inputs.items())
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
