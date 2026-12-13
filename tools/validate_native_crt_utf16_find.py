#!/usr/bin/env python3
"""Compare the CRT UTF-16 search and its observer boundaries with original i386."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import random
import re
import subprocess
import sys

from generated_routine_ownership import function_bodies
from oracle_smg_firing_1_1 import ROOT, Xbe, _Code, _trace
from validate_native_crt_bounded_utf16 import compare, hardware_with_input_controls, word
from validate_native_crt_descriptor_mode import PROFILES, fixture, sha
from validate_native_crt_formatter_output import DRIVER


ENTRY, RETURN = 0x32BDC2, 0x63000000
LOAD = 0x32BDD4
FORMAT, FORMAT_SEARCH_RETURN = 0x1A7C10, 0x1A7C28
TEXT, ALTERNATE = 0x61700000, 0x61700100
GUARD = 0x61801000
HEADER = ROOT / "src/physics/runtime/native_crt_utf16_find.hpp"
LISTING_PINS = {
    "tu15": "86940b3c1f442f8c31adadbfa4ee6b884352435574f1387ddfe94f8ee7c06b4e",
    "mappack11": "eb9982e861eb7e6fae4a3f798dbe776ba579f00144fa6fd81c09efd41f1f5311",
}
PROVIDERS = (
    ("src/runtime/source_map_world_support_tu15_generated.cpp", "source_run_map_world_support_tu15"),
    ("src/gameplay/units/source_combat_action_tu15_generated.cpp", "source_run_combat_action_tu15"),
)


def utf16(*units):
    return b"".join(word(unit, 2) for unit in units)


def fixture_row(profile, index, address, target, contents, direction=0):
    row = fixture(profile, index, 0, 0, True)
    row["entry"] = ENTRY - profile[2]
    abi = row["entry_abi"]
    abi["eflags"] = (abi["eflags"] & ~0x400) | direction
    stack = abi["gp"][4]
    rng = random.Random(ENTRY + index)
    banks = [(stack - 16, rng.randbytes(16) + word(RETURN) + word(address) + word(target))]
    banks.extend(contents)
    row["initial_banks"] = [dict(address=p, hex=b.hex()) for p, b in banks]
    return row


def make_cases(profile):
    cases, mutations, faults = [], [], []
    normal = (
        ((), 0), ((), 0xffff0123), ((0x23, 0x23), 0x12340023),
        ((0x8000, 0x23), 0x23), ((0x8000, 0x23), 0xffff8000),
        ((0x1, 0x8000, 0x7fff), 0x7fff), ((0x1234, 0xffff, 0x12), 0xffff),
        ((0xd800, 0xdc00, 0xdcff), 0xdc00), ((0xd800, 0xdc00, 0xdcff), 0xd801),
        ((0xffff, 0x8000, 0x1234), 0xffff0000), ((0x44,) * 32 + (0x23,), 0x23),
        ((0x44,) * 32, 0x23),
    )
    for direction in (0, 0x400):
        for skew in (0, 1):
            for units, target in normal:
                address = TEXT + skew
                data = utf16(*units, 0, target)
                cases.append(fixture_row(profile, len(cases), address, target, [(address, data)], direction))
    for unit, target in ((0x23, 0x23), (0, 0), (0, 0x23)):
        cases.append(fixture_row(profile, len(cases), GUARD - 2, target, [(GUARD - 2, utf16(unit))]))

    for pc, skip, gp, stack_offset, stack_value in (
        (ENTRY, 0, [], 4, ALTERNATE),
        (0x32bdc6, 0, [], 8, 0xabcd8080),
        (LOAD, 0, [[0, ALTERNATE]], None, None),
        (LOAD, 1, [[0, ALTERNATE]], None, None),
        (0x32bdd7, 0, [[1, 0x44990000]], None, None),
        (0x32bdcd, 0, [[1, 0x14ab0023]], None, None),
        (0x32bdcd, 0, [[2, 0x7a008080]], None, None),
        (0x32bdd3, 0, [[0, ALTERNATE - 1]], None, None),
        (0x32bddc, 0, [[2, 0x81530000]], None, None),
    ):
        contents = [(TEXT, utf16(0x8080, 0x23, 0)), (ALTERNATE, utf16(0x23, 0))]
        target = 0x77 if pc == 0x32bddc else 0x23
        row = fixture_row(profile, len(cases) + len(mutations), TEXT, target, contents)
        stack = row["entry_abi"]["gp"][4]
        row["mutation"] = dict(site=pc - profile[2], skip=skip, gp=gp,
                               words=[] if stack_offset is None else [[stack + stack_offset, stack_value]])
        mutations.append(row)

    for address, contents, fault_address in (
        (0, [], 0),
        (GUARD - 1, [(GUARD - 1, b"\x41")], GUARD),
        (GUARD - 2, [(GUARD - 2, utf16(0x41))], GUARD),
    ):
        row = fixture_row(profile, len(cases) + len(mutations) + len(faults), address, 0x23, contents)
        row.update(exit_entry=LOAD - profile[2], fault=dict(
            instruction=LOAD - profile[2], address=fault_address, width=2, write=False))
        faults.append(row)
    return cases, mutations, faults


def physical(label, scratch, execute, tracer_sha):
    profile = PROFILES[label]
    path, pin, offset = profile[:3]
    assert sha(path) == pin
    decoder = _Code(Xbe(path), ".text")
    entry = ENTRY - offset
    sites = sorted(_trace(decoder, entry, {entry}).code)
    listing = "".join(f"{pc:x} {decoder.at(pc).bytes.hex()} {decoder.at(pc).mnemonic} {decoder.at(pc).op_str}\n"
                      for pc in sites)
    assert len(sites) == 14 and sha256(listing.encode()).hexdigest() == LISTING_PINS[label]
    selected = dict(address_map={}, entries={f"{entry:x}": entry},
                    instruction_map={f"{pc:x}": pc for pc in sites})
    cases, mutations, faults = make_cases(profile)
    rows = cases + mutations + faults
    image = "1.5" if label == "tu15" else "1.1"
    returned = execute(dict(image=image, cases=rows), selected, scratch / "returns")
    prefixes = {}
    for observed in returned["cases"][:len(cases)]:
        repetitions = {}
        for pc in observed["instructions"]:
            count = repetitions.get(pc, 0)
            repetitions[pc] = count + 1
            if count in (0, 1, 5, 17, 32) and (pc, count) not in prefixes:
                prefixes[pc, count] = dict(rows[observed["id"]], id=len(rows) + len(prefixes),
                                          exit_entry=pc, before_repeat=count)
    assert {pc for pc, _ in prefixes} == set(sites)
    interrupted = execute(dict(image=image, cases=list(prefixes.values())), selected, scratch / "prefixes")
    request = scratch / "requests.json"
    request.write_text(json.dumps(rows + list(prefixes.values()), separators=(",", ":")))
    return request, returned["cases"] + interrupted["cases"], dict(
        entry=hex(entry), image_sha256=pin, listing_sha256=LISTING_PINS[label], original_sites=len(sites),
        returns=len(cases), callback_returns=len(mutations), physical_read_faults=len(faults),
        interrupted_prefixes=len(prefixes), original_instruction_patches=returned["original_instruction_patches"],
        hardware_steps=sum(run["single_stepped_original_instructions"] for run in (returned, interrupted)),
        reference_backend=returned["oracle_backend"], generated_tracer_sha256=tracer_sha)


def authenticate_callers():
    decoder = _Code(Xbe(PROFILES["tu15"][0]), ".text")
    call = decoder.at(0x1a7c23)
    assert call.mnemonic == "call" and call.operands[0].imm == ENTRY and call.size == 5
    report = {}
    for provider, public in PROVIDERS:
        path = ROOT / provider
        source = path.read_text()
        entry = re.search(rf"^void {public}\(.*?^}}", source, re.M | re.S)
        assert entry is not None and "constexpr auto image=SourcePhysicsContactImage::TitleUpdate15;" in entry[0]
        assert entry[0].count("case 0x32bdc2u:run_32bdc2(s);break;") == 1
        assert source.count("s.push(0x1a7c23u,selected(0x1a7c28u,s.image));run_32bdc2(s);") == 1
        report[provider] = dict(source_sha256=sha(path), original_direct_call=hex(call.address),
                                original_call_bytes=call.bytes.hex(), original_return=hex(call.address + call.size))
    return report


def physical_caller(scratch, execute):
    profile = PROFILES["tu15"]
    image, pin = profile[:2]
    assert sha(image) == pin
    code = _Code(Xbe(image), ".text")
    owners = {FORMAT, ENTRY, 0x32A970, 0x32A8ED}
    sites = {pc for entry in owners for pc in _trace(code, entry, owners).code}
    selected = dict(address_map={}, entries={f"{pc:x}": pc for pc in owners},
                    instruction_map={f"{pc:x}": pc for pc in sites})
    request = []
    for index, (units, limit, boundary) in enumerate((
        ((), 24, RETURN), ((0x61, 0x8000, 0xd800, 0xdfff), 24, RETURN),
        ((0x61, 0x62, 0x63, 0x64, 0x65), 3, RETURN),
        ((0x23, 0x23), 24, FORMAT_SEARCH_RETURN),
        ((0x61, 0x80, 0x23, 0x7a), 24, FORMAT_SEARCH_RETURN),
        ((0x61, 0x80, 0x23, 0x7a), 24, ENTRY),
    )):
        address = TEXT + (index % 2)
        data = utf16(*units, 0, 0x3883, 0x49d0)
        row = fixture_row(profile, index, address, 0, [(address, data), (ALTERNATE, bytes([0x5a]) * 64)])
        row.update(entry=FORMAT, exit_entry=boundary)
        abi = row["entry_abi"]
        abi["gp"][:3] = [ALTERNATE, address, limit]
        stack = abi["gp"][4]
        row["initial_banks"][0] = dict(address=stack - 160, hex=(bytes([0xd3]) * 160 +
                                                word(RETURN) + word(0) + word(0)).hex())
        request.append(row)
    observed = execute(dict(image="1.5", cases=request), selected, scratch / "original")
    path = scratch / "requests.json"
    path.write_text(json.dumps(request, separators=(",", ":")))
    return path, observed["cases"], dict(cases=len(request), image_sha256=pin,
        hardware_steps=observed["single_stepped_original_instructions"], original_instruction_patches=[],
        case_boundaries=[hex(row["exit_entry"]) for row in request])


def public_slice(alias, public):
    symbols = {"1a7c10", "32bdc2", "32a970", "32a8ed"}
    preamble_end = re.search(r"^(?:\[\[gnu::noinline\]\] )?static void run_[0-9a-f]+\(\w+ &\);", alias, re.M)
    public_entry = re.search(rf"^void {public}\(.*?^}}", alias, re.M | re.S)
    assert preamble_end is not None and public_entry is not None
    bodies = {function.symbol: text for function, text in function_bodies(alias) if function.symbol in symbols}
    assert bodies.keys() == symbols
    assert "native_crt_utf16_find::run<true>(s);" in bodies["32bdc2"]
    assert "run_32bdc2(s);" in bodies["1a7c10"]
    assert all(public_entry[0].count(f"case 0x{entry}u:run_{entry}(s);break;") == 1 for entry in symbols)
    selected = re.sub(r"^case 0x([0-9a-f]+)u:.*\n", lambda match: match[0] if match[1] in symbols else "",
                      public_entry[0], flags=re.M)
    # The retained prefix and whole no-token paths never use the token expander.
    # Abort if a fixture unexpectedly takes that branch in the sliced provider.
    unreachable = '''static void run_1a7ce0(WorldState&) {
    throw std::runtime_error("Caller fixture unexpectedly entered the token expander");
}
static void dispatch(WorldState& state,std::uint32_t,std::uint32_t,bool) {
    run_1a7ce0(state);
}
'''
    return alias[:preamble_end.start()] + unreachable + "\n".join(bodies[name] for name in (
        "32bdc2", "32a970", "32a8ed", "1a7c10")) + "\n} // namespace\n" + selected + "\n} // namespace halo2\n"


def run_public_caller(provider, public, compiler, original, scratch):
    source = ROOT / provider
    flag = "--bind-map-world-crt" if public == "source_run_map_world_support_tu15" else "--bind-combat-native-entries"
    alias = scratch / (public + "-full.cpp")
    bind = [sys.executable, str(ROOT / "tools/specialize_native_operands.py"), "--source", str(source),
            "--output", str(alias), flag]
    prepared = subprocess.run(bind, capture_output=True, text=True, timeout=120)
    if prepared.returncode:
        raise ValueError(f"{public}: {prepared.stderr[-8000:]}")
    receipt = json.loads(prepared.stdout)
    binding = receipt["native_map_world_crt_entries" if flag == "--bind-map-world-crt" else
                      "native_combat_entries"]["32bdc2"]
    assert binding["observation_sites"] == 14 and binding["literal_callbacks"]
    unit = scratch / (public + "-slice.cpp")
    unit.write_text(public_slice(alias.read_text(), public))
    binary = scratch / public
    command = [compiler, "-std=c++20", "-O2", "-fno-fast-math", "-ffp-contract=off", "-frounding-math",
               "-ffunction-sections", "-fdata-sections", "-DHALO2_TEST_NATIVE_FORMATTER_FLUSH",
               f"-DHALO2_TEST_UTF16_FIND_PUBLIC_PROVIDER={public}",
               *[f"-I{ROOT / path}" for path in ("src", "include", "tests")], str(DRIVER), str(unit),
               "-Wl,--gc-sections", "-o", str(binary)]
    subprocess.run(command, check=True, timeout=180)
    return dict(binding=binding, generated_sha256=sha(alias), slice_sha256=sha(unit), bind=bind, compile=command,
                comparisons=compare(binary, "tu15", *original[:2])["comparisons"])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report", type=Path, required=True)
    parser.add_argument("--compiler", action="append")
    parser.add_argument("--sanitizers", action="store_true")
    parser.add_argument("--public-caller", action="store_true")
    args = parser.parse_args()
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    inputs = {str(path.relative_to(ROOT)): sha(path) for path in (
        HEADER, DRIVER, Path(__file__), Path(__file__).with_name("validate_native_crt_bounded_utf16.py"))}
    report = dict(passed=False, scratch=str(scratch), retained_large_artifacts=[], source_hashes=inputs, results=[])
    try:
        report["providers"] = authenticate_callers()
        execute, tracer_sha = hardware_with_input_controls(scratch)
        if args.public_caller:
            original = physical_caller(scratch, execute)
            report["original_caller"] = original[2]
            with ThreadPoolExecutor(max_workers=2) as pool:
                pending = {public: pool.submit(run_public_caller, provider, public,
                    (args.compiler or ["g++"])[0], original, scratch) for provider, public in PROVIDERS}
                report["public_caller"] = {public: result.result() for public, result in pending.items()}
        else:
            check_direct(args, scratch, execute, tracer_sha, report)
        assert all(sha(ROOT / name) == pin for name, pin in inputs.items())
        report["passed"] = True
    except Exception as error:
        report["error"] = str(error)
        raise
    finally:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2) + "\n")


def check_direct(args, scratch, execute, tracer_sha, report):
    with ThreadPoolExecutor(max_workers=2) as pool:
        pending = {label: pool.submit(physical, label, scratch / label, execute, tracer_sha) for label in PROFILES}
        corpora = {label: result.result() for label, result in pending.items()}
    report["original"] = {label: cases[2] for label, cases in corpora.items()}
    for compiler in args.compiler or ["g++", "clang++"]:
        binary = scratch / ("utf16-find-" + Path(compiler).name)
        command = [compiler, "-std=c++20", "-O2", "-fno-fast-math", "-ffp-contract=off", "-frounding-math",
                   "-DHALO2_TEST_NATIVE_FORMATTER_FLUSH", *[f"-I{ROOT / path}" for path in ("src", "include", "tests")],
                   str(DRIVER), "-o", str(binary)]
        if args.sanitizers:
            command[1:1] = ["-fsanitize=address,undefined", "-fno-omit-frame-pointer", "-no-pie"]
        subprocess.run(command, check=True, timeout=240)
        report["results"].append(dict(compiler=compiler, command=command, images={
            label: compare(binary, label, *cases[:2]) for label, cases in corpora.items()}))


if __name__ == "__main__":
    main()
