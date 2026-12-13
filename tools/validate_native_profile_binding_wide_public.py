#!/usr/bin/env python3
"""Compare the real ProfileBinding wide formatter call to original TU1.5."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import random
import re
import shutil
import struct
import subprocess
import sys

from native_model_marker_lookup_replacements import function
from oracle_smg_firing_1_1 import ROOT, Xbe, _Code, _trace
from validate_native_crt_bounded_utf16 import hardware_with_input_controls, word
from validate_native_crt_bounded_wide_formatter import DATA, ORIGINAL_PINS, SOURCE_PINS, describe_missing_owner
from validate_native_crt_descriptor_mode import PROFILES, fixture, sha
from validate_native_crt_parser_float import ALTERNATE, DEFAULT, FLOAT_OWNER, TRIM, child_instructions, rows as float_rows
from validate_native_tu15_crt_divide import PROFILES as FLOAT_PROFILES


ENTRY, RETURN, CALL_SITE = 0x142650, 0x63000000, 0x14265f
DIRECT_CALLS = {0x142630: 0x142640, 0x165fc0: 0x165fd0}
DIRECT_PINS = {
    0x142630: (10, "6a722604b1d3819f48d3a579fcfaf2337c42d7f327151a429701e42e452c3244"),
    0x165fc0: (11, "9b0b9fbf72216ef9a07bde7ba1a3930aaa1b3602e674621ff63823881ff1edc3"),
}
FORMAT, NAME, DESTINATION, COUNT = 0x61310000, 0x61320000, 0x61302000, 0x61330000
DESCRIPTOR = 0x61340000
COUNTED_TEXT = (
    ("null", "%Z", 0, b"", b"", 0x32df0f),
    ("narrow", "%Z", DESCRIPTOR, word(0x00090003) + word(NAME), b"AZ!tail\0", 0x32df06),
    ("wide", "%wZ", DESCRIPTOR, word(0x000a0004) + word(NAME), "AΩtail\0".encode("utf-16le"), 0x32def5),
)
FRAME_PREFIXES = (0x32db28, 0x32db45, 0x32db55, 0x32db9a, 0x32e2b2, 0x32e2b5, 0x32e2c1, 0x32e2c7, 0x32e2c8)
FLUSH_PREFIXES = (0x330491, 0x33049a, 0x3304ad, 0x3305ad, 0x3305b8)
FLOAT_FORMATS = (
    ("%f", 0x3ff8000000000000, (DEFAULT,)),
    ("%.2E", 0xbff8000000000000, (DEFAULT,)),
    ("%g", 0x3ff8000000000000, (DEFAULT, TRIM)),
    ("%#.0f", 0x3ff8000000000000, (DEFAULT, ALTERNATE)),
)
FLOAT_CALL_SITES = {DEFAULT: (0x32df91, 0x32df97), ALTERNATE: (0x32dfac, 0x32dfb2), TRIM: (0x32dfbe, 0x32dfc4)}
PLAIN_FORMAT = 0x45fa60
PROFILE = "src/input/source_profile_binding_tu15_generated.cpp"
COMBAT = "src/gameplay/units/source_combat_action_tu15_generated.cpp"
SUPPORT = "src/physics/physics_live_support_tu15_generated.cpp"
DRIVER = "tests/native_tu15_profile_binding_wide_public_tests.cpp"
BODY_PIN = "5a83294cc39da1c6cbe70b4d985f05058d9a59d91a8d7d6bb09310e0f0c2837b"


def native_sources(root, scratch, inputs):
    """Freeze the tools, headers and exact source files of the fixture."""
    files = {root / name for name in inputs}
    files.update(path for path in (root / "tools").rglob("*.py"))
    for name in ("src", "include", "tests"):
        files.update(path for path in (root / name).rglob("*") if path.suffix in (".hpp", ".h", ".def", ".inc"))
    source = scratch / "source"
    hashes = {str(path.relative_to(root)): sha(path) for path in sorted(files)}
    for relative, expected in hashes.items():
        target = source / relative
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(root / relative, target)
        assert sha(target) == expected, relative
    return source, hashes


def oracle(source, execute, scratch, live_float):
    profile = PROFILES["tu15"]
    image_path, image_pin = profile[:2]
    assert sha(image_path) == image_pin
    image = Xbe(image_path)
    code = _Code(image, ".text")
    assert sha256(image.read(ENTRY, 0x1f)).hexdigest() == BODY_PIN
    assert code.at(CALL_SITE).op_str == "0x32bff9"
    assert image.read(PLAIN_FORMAT, 8) == "%hs\0".encode("utf-16le")
    children = set(ORIGINAL_PINS) | {0x330389, 0x3322a0}
    sites = {}

    def trace(entry):
        return set(_trace(code, entry, children | {ENTRY} | DIRECT_CALLS.keys()).code)

    for entry in (*children, ENTRY, *DIRECT_CALLS):
        if entry == 0x32db25:
            parser = function((source / COMBAT).read_text(), "run_32db25")
            assert sha256(parser.replace("WorldState &s", "STATE &s").encode()).hexdigest() == SOURCE_PINS["32db25"]
            captured = {int(pc, 16) for pc in re.findall(r"instruction\((0x[0-9a-f]+)u\)", parser)}
        else:
            captured = trace(entry)
        if entry in ORIGINAL_PINS:
            count, pin, _ = ORIGINAL_PINS[entry]
            listing = "".join(f"{pc:08x} {code.at(pc).bytes.hex()} {code.at(pc).mnemonic} {code.at(pc).op_str}\n"
                              for pc in sorted(captured))
            assert len(captured) == count and sha256(listing.encode()).hexdigest() == pin, hex(entry)
        sites[entry] = captured
    assert len(sites[ENTRY]) == 11
    for entry, site in DIRECT_CALLS.items():
        last = max(sites[entry])
        end = last + code.at(last).size
        assert (len(sites[entry]), sha256(image.read(entry, end - entry)).hexdigest()) == DIRECT_PINS[entry]
        assert code.at(site).op_str == "0x32bff9"
    allowed = set().union(*sites.values())
    copy_sites = set()
    live_banks = {}
    if live_float:
        float_sites, copy_sites = child_instructions("tu15", image, code, 0)
        allowed |= float_sites
        original_fixture = next(row for row in float_rows(FLOAT_PROFILES["tu15"], image) if row["id"] == 10)
        live_banks = {bank["address"]: bytes.fromhex(bank["hex"]) for bank in original_fixture["initial_banks"][2:]}
        # The stage fixture installs the real methods used by this image.
        # Copy its authored data banks and dispatch cells for each full caller.
        assert live_banks[0x46ec80] == b"".join(map(word, (DEFAULT, TRIM, 0, ALTERNATE)))
    mapping = dict(address_map={}, entries={f"{entry:x}": entry for entry in (ENTRY, *DIRECT_CALLS)},
                   instruction_map={f"{pc:x}": pc for pc in allowed})
    authored_banks = [(address, image.read(address, count)) for address, _, count in DATA]
    authored_banks.append((0x32e2c9, image.read(0x32e2c9, 32)))
    rows = []

    def add(name, capacity, format_address, contents, argument, payload=b"", fault=None, mutation=None, entry=ENTRY,
            descriptor=b"", double_bits=None):
        row = fixture(profile, len(rows), 0, 0, True)
        abi = row["entry_abi"]
        abi["gp"][6:8] = [capacity, DESTINATION]
        sp = abi["gp"][4]
        rng = random.Random(entry + len(rows))
        arguments = (RETURN, format_address)
        if entry == 0x142630:
            arguments = (RETURN, DESTINATION, format_address)
            abi["gp"][2] = capacity
        elif entry == 0x165fc0:
            abi["gp"][6] = DESTINATION
        arguments = b"".join(map(word, arguments)) + (word(argument) if double_bits is None else struct.pack("<Q", double_bits))
        authored = dict(authored_banks)
        if double_bits is not None:
            abi["eflags"] &= ~0x400
            authored.update(live_banks)
        stack_size = 1792 if double_bits is not None else 1536
        banks = [*authored.items(), (sp - stack_size, rng.randbytes(stack_size) + arguments + bytes(32)),
                 (DESTINATION, rng.randbytes(512)), (format_address, contents)]
        if payload:
            banks.append((NAME, payload))
        if descriptor:
            banks.append((DESCRIPTOR, descriptor))
        if argument == COUNT:
            banks.append((COUNT, bytes.fromhex("a1b2c3d4e5f60718")))
        row.update(entry=entry, name=name, format_address=format_address,
                   initial_banks=[dict(address=address, hex=data.hex()) for address, data in banks])
        if fault:
            site, address, width, write = fault
            if site == ENTRY:
                abi["gp"][4] = address - 4
            elif site == 0x142667:
                abi["gp"][7] = address - capacity * 2 + 2
                # The parser and its own two terminator bytes fit in the
                # retained page. Only the caller's final WCHAR is unmapped.
                banks[len(authored_banks) + 1] = (abi["gp"][7], rng.randbytes(capacity * 2 - 2))
                row["initial_banks"] = [dict(address=at, hex=data.hex()) for at, data in banks]
            row.update(exit_entry=site, fault=dict(instruction=site, address=address, width=width, write=write))
        if mutation:
            row["mutation"] = dict(site=mutation, gp=[], words=[[sp + (12 if entry == 0x142630 else 8), 37]])
        rows.append(row)

    def add_counted_text(entry):
        for label, text, argument, descriptor, payload, branch in COUNTED_TEXT:
            add(f"counted-text-{entry:x}-{label}", 32, FORMAT, ("[" + text + "]\0").encode("utf-16le"),
                argument, payload, entry=entry, descriptor=descriptor)
            rows[-1]["text_branch"] = branch

    def add_live_float(entry):
        if live_float:
            for format_text, bits, methods in FLOAT_FORMATS:
                add(f"live-float-{entry:x}-{format_text}", 64, FORMAT, ("[" + format_text + "]\0").encode("utf-16le"),
                    0, entry=entry, double_bits=bits)
                rows[-1]["float_methods"] = list(methods)

    add("display-name-authored-plain-format", 32, PLAIN_FORMAT, image.read(PLAIN_FORMAT, 8), NAME, b"Master Chief\0")
    for capacity in (1, 2, 4, 8, 32):
        for text, arg, data in (("", 0, b""), ("aΩb", 0, b""), ("%ls", NAME, "tΩ\0".encode("utf-16le")),
                                ("%d", 42, b""), ("!%%", 0, b"")):
            add(f"{text!r}-capacity-{capacity}", capacity, FORMAT, (text + "\0").encode("utf-16le"), arg, data)
    add("observer-rewrites-first-vararg-at-call", 32, FORMAT, "%d\0".encode("utf-16le"), 42, mutation=CALL_SITE)
    for text in ("a%n!", "a%hn!"):
        add(f"profile-count-{text}", 32, FORMAT, (text + "\0").encode("utf-16le"), COUNT)
    add_counted_text(ENTRY)
    add_live_float(ENTRY)
    add("profile-exhausted-wide-flush", 1, FORMAT, "Ω\0".encode("utf-16le"), 0)
    add("unmapped-caller-format-operand", 32, FORMAT, b"\0\0", 0, fault=(ENTRY, 0x61502000, 4, False))
    add("unmapped-final-caller-wide-terminator", 32, FORMAT, "x\0".encode("utf-16le"), 0,
        fault=(0x142667, 0x61501000, 2, True))
    direct_first = {}
    for entry, site in DIRECT_CALLS.items():
        direct_first[entry] = len(rows)
        for cap in ((0, 2, 32) if entry == 0x142630 else (256,)):
            for text, arg, payload in (("", 0, b""), ("aΩb", 0, b""), ("%ls", NAME, "tΩ\0".encode("utf-16le")),
                                       ("%d", 42, b""), ("!%%", 0, b"")):
                add(f"direct-{entry:x}-{text!r}-capacity-{cap}", cap, FORMAT, (text + "\0").encode("utf-16le"), arg,
                    payload, entry=entry)
        add(f"direct-{entry:x}-observer-rewrites-vararg", 32, FORMAT, "%d\0".encode("utf-16le"), 42,
            mutation=site, entry=entry)
        for text in ("a%n!", "a%hn!"):
            add(f"direct-{entry:x}-count-{text}", 32, FORMAT, (text + "\0").encode("utf-16le"), COUNT, entry=entry)
        add_counted_text(entry)
        add_live_float(entry)
        if entry == 0x142630:
            add("direct-exhausted-wide-flush", 0, FORMAT, "Ω\0".encode("utf-16le"), 0, entry=entry)
    completed = execute(dict(image="1.5", cases=rows), mapping, scratch / "original")
    parent = sites[ENTRY]
    prefixes = [dict(rows[0], id=len(rows) + n, exit_entry=pc, name=f"caller-prefix-{pc:x}")
                for n, pc in enumerate((*sorted(parent), 0x32bff9, 0x32db25))]
    for entry, index in direct_first.items():
        for pc in (*sorted(sites[entry]), 0x32bff9, 0x32db25):
            prefixes.append(dict(rows[index], id=len(rows) + len(prefixes), exit_entry=pc, name=f"direct-{entry:x}-prefix-{pc:x}"))
    new_prefixes = {}
    for request, original in zip(rows, completed["cases"], strict=True):
        # Use the first actual full execution that reaches each native
        # phase. This keeps the before-instruction ABI anchored to a caller.
        if request.get("fault") or request.get("mutation"):
            continue
        for pc in FRAME_PREFIXES:
            if pc in original["instructions"]:
                new_prefixes.setdefault(("frame", pc), request)
        if "text_branch" in request:
            assert request["text_branch"] in original["instructions"], request["name"]
            for pc in (0x32ded4, request["text_branch"], 0x32e1a7):
                assert pc in original["instructions"], (request["name"], hex(pc))
                new_prefixes[(f"descriptor-{request['entry']:x}-{request['text_branch']:x}", pc)] = request
        if "exhausted-wide-flush" in request["name"]:
            for pc in FLUSH_PREFIXES:
                assert pc in original["instructions"], (request["name"], hex(pc))
                new_prefixes[(f"wide-flush-{request['entry']:x}", pc)] = request
        if "float_methods" in request:
            for method in request["float_methods"]:
                call, resume = FLOAT_CALL_SITES[method]
                assert original["instructions"].index(method) == original["instructions"].index(call) + 1
                assert resume in original["instructions"]
                for pc in (call, method, resume):
                    new_prefixes.setdefault((f"live-float-{request['entry']:x}", pc), request)
    assert all(("frame", pc) in new_prefixes for pc in FRAME_PREFIXES)
    for (kind, pc), request in new_prefixes.items():
        prefixes.append(dict(request, id=len(rows) + len(prefixes), exit_entry=pc, name=f"{kind}-prefix-{pc:x}"))
    stopped = execute(dict(image="1.5", cases=prefixes), mapping, scratch / "prefixes")
    requests = rows + prefixes
    expected = completed["cases"] + stopped["cases"]
    if copy_sites:
        # The retained public Process memmove reports its existing MapPack11
        # observation addresses while executing with TU1.5 copy inputs.
        for row in expected:
            row["instructions"] = [pc - 0x3b70 if pc in copy_sites else pc for pc in row["instructions"]]
            for write in row["writes"]:
                if write["instruction"] in copy_sites:
                    write["instruction"] -= 0x3b70
    for row in completed["cases"]:
        if row["exit_entry"] == ENTRY:
            continue
        site = DIRECT_CALLS.get(row["entry"], CALL_SITE)
        assert row["instructions"].index(0x32bff9) == row["instructions"].index(site) + 1
    assert any(0x32d0b1 in row["instructions"] for row in completed["cases"])
    count_rows = [row for row in completed["cases"] if "count-" in row["name"]]
    assert len(count_rows) == 6 and all(0x32e09f in row["instructions"] for row in count_rows)
    text_rows = [row for row in completed["cases"] if "text_branch" in row]
    assert len(text_rows) == 9
    return requests, expected, dict(original_xbe_sha256=image_pin, caller_machine_sha256=BODY_PIN,
        caller_instruction_sites=len(parent), returns=sum(not row.get("fault") for row in rows), prefixes=len(prefixes),
        physical_faults=sum(bool(row.get("fault")) for row in rows), original_instruction_patches=[],
        direct_caller_hashes={hex(entry): pin for entry, (_, pin) in DIRECT_PINS.items()},
        profile_requests=sum(row["entry"] == ENTRY for row in requests),
        direct_requests=sum(row["entry"] in DIRECT_CALLS for row in requests),
        count_conversion_returns=len(count_rows), descriptor_returns=len(text_rows),
        wide_flush_returns=sum("exhausted-wide-flush" in row["name"] for row in completed["cases"]),
        live_float_returns=sum("float_methods" in row for row in completed["cases"]),
        live_float_method_prefixes=sum(kind.startswith("live-float-") for kind, _ in new_prefixes),
        normalized_process_copy_observation_sites=len(copy_sites),
        native_parser_frame_prefixes=len(FRAME_PREFIXES), native_counted_text_prefixes=3 * len(text_rows),
        native_wide_flush_prefixes=2 * len(FLUSH_PREFIXES),
        original_instructions=completed["single_stepped_original_instructions"] + stopped["single_stepped_original_instructions"])


def provider_slice(path, owner, entries, public_entries):
    text = path.read_text()
    preamble = re.search(r"^static void run_[0-9a-f]+\(WorldState &\);", text, re.M)
    assert preamble is not None
    original_dispatch = function(text, "dispatch")
    assert re.search(r"s.required\(site,target,tail\);(?:return;)?\s*}+$", original_dispatch)
    selected = [text[:preamble.start()]]
    selected.extend(f"static void run_{entry}(WorldState &);\n" for entry in entries)
    selected.append("static void dispatch(WorldState &s,std::uint32_t target,std::uint32_t site,bool tail){\n"
                    "    s.required(site,target,tail);\n}\n")
    roots = {entry: function(text, "run_" + entry) for entry in entries}
    selected.extend(roots.values())
    public = function(text, owner)
    for entry in public_entries:
        assert public.count(f"case 0x{entry}u:run_{entry}(s);break;") == 1
    public = re.sub(r"^case 0x([0-9a-f]+)u:.*\n", lambda m: m[0] if m[1] in public_entries else "", public, flags=re.M)
    selected.extend(("} // namespace", public, "} // namespace halo2"))
    return "\n".join(selected) + "\n", roots


def compare(binary, requests, expected):
    result = subprocess.run([str(binary), str(requests)], capture_output=True, text=True, timeout=120)
    if result.returncode:
        raise ValueError(result.stderr[-4500:])
    cases = json.loads(result.stdout)
    call_count = 0
    for original, native in zip(expected, cases, strict=True):
        for key in ("gp", "eflags", "xmm", "x87_values", "mxcsr", "x87_status", "x87_control_word"):
            assert original["exit"][key] == native[key], (original["name"], key, original["exit"][key], native[key])
        for key in ("instructions", "writes", "final_banks"):
            if original[key] != native[key]:
                for n, (expected_site, actual_site) in enumerate(zip(original[key], native[key])):
                    if expected_site != actual_site:
                        raise ValueError(f"{original['name']} {key}[{n}]: {expected_site!r} != {actual_site!r}")
                raise ValueError(f"{original['name']} {key} length: {len(original[key])} != {len(native[key])}")
        assert original.get("observed_read_fault") == native["access_fault"], original["name"]
        call_count += len(native["calls"])
    return dict(comparisons=len(cases), cross_owner_calls=call_count, result_sha256=sha256(result.stdout.encode()).hexdigest())


def verify(mode, source, scratch, requests, expected, compiler, sanitizers, live_float):
    case = scratch / mode
    case.mkdir()

    def build(relative, flags):
        alias = case / Path(relative).name
        command = [sys.executable, "-B", source / "tools/specialize_native_operands.py", "--source", source / relative,
                   "--output", alias, *flags]
        if mode == "raw":
            command.append("--without-operand-specialization")
        result = subprocess.run(list(map(str, command)), cwd=source, text=True, capture_output=True, timeout=900)
        if result.returncode:
            raise ValueError(result.stderr[-8000:])
        return alias

    with ThreadPoolExecutor(max_workers=2) as workers:
        combat = workers.submit(build, COMBAT, ("--bind-combat-native-entries",))
        support = workers.submit(build, SUPPORT, ("--bind-live-support-native-entries",))
        combat, support = combat.result(), support.result()
    providers = ((combat, "source_run_combat_action_tu15", ("142630", "165fc0", "32bff9", "32db25", "32bf34", "32da9e", "32dac3", "32dae8", "330491", "330389"), ("142630", "165fc0", "32bff9")),
                 (support, "source_run_physics_live_support_tu15", ("32d0b1", "332274", "3305e4", "330ac1", "331900", "3322a0", "32f1e5", "330179", "332383", "2dc124"), ("32d0b1", "3322a0")))
    units, receipts = [], {}
    for alias, owner, entries, public in providers:
        filename = case / (owner + ".cpp")
        text, roots = provider_slice(alias, owner, entries, public)
        if alias == combat:
            assert "native_tu15_crt_stdio::format_bounded_wide_buffer" in roots["32bff9"]
            assert "native_tu15_crt_stdio::run_wide_formatter_parser" in roots["32db25"]
            assert not re.search(r"\bs\.(?:services\.instruction|instruction_literal)\(", roots["32db25"])
            assert "native_tu15_crt_stdio::flush_wide_character" in roots["330491"]
        else:
            assert "native_tu15_crt_stdio::flush_character" in roots["32d0b1"]
        filename.write_text(text)
        units.append(filename)
        receipts[owner] = dict(alias_sha256=sha(alias), slice_sha256=sha(filename),
                               body_sha256={entry: sha256(value.encode()).hexdigest() for entry, value in roots.items()})
    binary = case / "profile-formatter"
    flags = ["-fsanitize=address,undefined", "-fno-omit-frame-pointer", "-no-pie"] if sanitizers else []
    command = [compiler, "-std=c++20", "-O1", "-fno-fast-math", "-ffp-contract=off", "-frounding-math", *flags,
               *[f"-I{source / p}" for p in ("src", "include", "tests")], source / DRIVER, source / PROFILE,
               *units, *([source / FLOAT_OWNER] if live_float else []), "-o", binary]
    if live_float:
        command.insert(1, "-DHALO2_TEST_WIDE_PUBLIC_FLOAT")
    result = subprocess.run(list(map(str, command)), text=True, capture_output=True, timeout=300)
    if result.returncode:
        raise ValueError(result.stderr[-10000:])
    return dict(providers=receipts, compile_command=list(map(str, command)), **compare(binary, requests, expected))


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--report", type=Path, required=True)
    cli.add_argument("--compiler", default="clang++")
    cli.add_argument("--sanitizers", action="store_true")
    cli.add_argument("--live-float", action="store_true")
    cli.add_argument("--mode", action="append", choices=("raw", "selected"))
    args = cli.parse_args()
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    report = dict(passed=False, scratch=str(scratch), retained_large_artifacts=[], results={})
    try:
        extra_inputs = (FLOAT_OWNER,) if args.live_float else ()
        source, hashes = native_sources(ROOT, scratch, (PROFILE, COMBAT, SUPPORT, DRIVER, *extra_inputs))
        report["frozen_input_count"] = len(hashes)
        report["frozen_sha256"] = sha256(json.dumps(hashes, sort_keys=True).encode()).hexdigest()
        report["key_source_hashes"] = {path: hashes[path] for path in (PROFILE, COMBAT, SUPPORT, DRIVER, *extra_inputs,
                  "tools/native_frame_misc_replacements.py", "tools/specialize_native_operands.py",
                  "src/physics/runtime/native_tu15_crt_bounded_wide_formatter.hpp",
                  "src/physics/runtime/native_tu15_crt_wide_formatter_parser.hpp",
                  "src/physics/runtime/native_tu15_crt_wide_parser_frame.hpp",
                  "src/physics/runtime/native_tu15_crt_wide_parser_text.hpp",
                  "src/physics/runtime/native_tu15_crt_wide_flush.hpp")}
        execute, tracer = hardware_with_input_controls(scratch, customize=describe_missing_owner)
        rows, expected, report["original"] = oracle(source, execute, scratch, args.live_float)
        report["tracer_sha256"] = tracer
        request = scratch / "requests.json"
        request.write_text(json.dumps(rows))
        for mode in args.mode or ("raw", "selected"):
            report["results"][mode] = verify(mode, source, scratch, request, expected, args.compiler, args.sanitizers,
                                             args.live_float)
        assert all(sha(source / path) == expected for path, expected in hashes.items())
        report["passed"] = True
    except Exception as error:
        report["error"] = repr(error)
        raise
    finally:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2) + "\n")


if __name__ == "__main__":
    main()
