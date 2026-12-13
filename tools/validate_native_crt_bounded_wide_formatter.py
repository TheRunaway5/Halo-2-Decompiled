#!/usr/bin/env python3
"""Compare the bounded wide CRT formatter with both original i386 images."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import random
import re
import subprocess

from native_frame_misc_replacements import body, digest
from oracle_smg_firing_1_1 import ROOT, Xbe, _Code, _trace
from validate_native_crt_bounded_utf16 import compare, hardware_with_input_controls, replace_once, word
from validate_native_crt_descriptor_mode import PROFILES, fixture, sha
from validate_native_crt_formatter_output import DRIVER, LISTING_PINS


ENTRY, RETURN = 0x32BFF9, 0x63000000
FORMAT, ARGUMENTS, DESTINATION, TEXT = 0x61310000, 0x61310100, 0x61302000, 0x61320000
PROVIDER = ROOT / "src/gameplay/units/source_combat_action_tu15_generated.cpp"
HEADER = ROOT / "src/physics/runtime/native_tu15_crt_bounded_wide_formatter.hpp"
PUT_CHARACTER_HEADER = ROOT / "src/physics/runtime/native_tu15_crt_put_wide_character.hpp"
SOURCE_PINS = {
    "32bf34": "3e283548ece79826120bbfdf8d5a9c73af84f486377c06bf6dfb2e36473ce020",
    "32da9e": "59fc80419608c3a69e489c728e196ec4ab0f6b3bfabdaa4d5818b4b44047c0f3",
    "32dac3": "cd3b9ec94be27668978ce51e177e90a2ecdafc3a0b8fb49ac8d47c4f7d550872",
    "32dae8": "89f5e60b430bf88f15c0bf3d250a05c820be97946154a51b066ad69bfbc3b442",
    "32db25": "ab6e416ec2975d36685aaa1839413b4279c7f7b9cbad201d662c2391bcf6a36a",
    "330491": "728eff98347f6fba3c86ecd39bbe43b178aeee1028d2be526837ee46fb935962",
}
ORIGINAL_PINS = {
    0x32BFF9: (45, "784a158e8e8fcf7d9b0c7b463e98f09ea87247b749da80b06c90590862ec6a71",
                  "82558c775178a70a7e483584950ef6234c3a5b8ab7f3b6bebf35ab10a3675695"),
    0x32BF34: (80, "ea28749f3decf96c389fb3b84dca9193f68230ddd83cad30e3df293185e797ee",
                  "87f12606c13c1767b0c73984732f6f0ce7a7afff45efa990b5711a4ed20c055d"),
    0x32DA9E: (15, "c62af8eae58c4dea4a5884f46233951abdebb9be58ff24169bcf08e535265cec",
                  "aa615ffdeb17b3dcf41bd9f4b49a3eb925580ee3872fc4a0f5b1ab3680ee216b"),
    0x32DAC3: (17, "7cfb6d966696a1bb66c68b0ab5a1ef03d21574c4e0ca929104e037bd333353b4",
                  "d6ea576a72b19184d0fe69a804527058209658904a2c3a94b1a12d58c2d5c227"),
    0x32DAE8: (27, "cdb820fc65e592d6cb3cc123d5cb13f495e6e37442b6a2a5775d64b62600f8e3",
                  "17b5200231a80ea4415b7f52aa4764f90c511509aa3ba2f0f5f27326d0612ca9"),
    0x32DB25: (603, "56c0b97f879609211684d9f31b04ffd3a82d5d62855e1a31fdcc12616fb3e3ac",
                   "9f2bf49d0fb04f32a17c6e8a7cdd36b97595330837485dc0d23c28dd74fd7ee4"),
    0x32D0B1: (105, LISTING_PINS["tu15"][3], LISTING_PINS["mappack11"][3]),
    0x330491: (112, "ecbee5bc3b4c4624582bb65cb020af3a92466433d71fe676ccfee955a0174a22",
                   "375edd164a6434da0d2569802dd4f2d34d0b5948c08722673bb9ee4188986699"),
}
DATA = (
    (0x41F7A8, 0x41BD38, 121),
    (0x41F824, 0x41BDB4, 22),
    (0x41FA48, 0x41BFD8, 512),
    (0x46E8E0, 0x469820, 12),
    (0x46EC80, 0x469BC0, 16),
)
SOURCE_DATA = {f"0x{tu:x}u": f"image.data(0x{tu:x}u, 0x{mp:x}u)" for tu, mp, _ in DATA}
SOURCE_DATA.update({
    "0x41f7c8u": "image.data(0x41f7c8u, 0x41bd58u)",
    "0x41f82cu": "image.data(0x41f82cu, 0x41bdbcu)",
    "0x46e8e8u": "image.data(0x46e8e8u, 0x469828u)",
    "0x46ec84u": "image.data(0x46ec84u, 0x469bc4u)",
    "0x46ec8cu": "image.data(0x46ec8cu, 0x469bccu)",
})


def extract_children(scratch):
    source = PROVIDER.read_text()
    parts = ["""template<SourcePhysicsContactImage Image>
void wide_fixture_dispatch(WorldState& state, std::uint32_t target, std::uint32_t, bool) {
    if (target == native_crt_image::Addresses<Image>::crt(0x32d0b1u)) {
        flush_wide_fixture<Image>(state);
        return;
    }
    if (target == native_crt_image::Addresses<Image>::crt(0x3322a0u)) {
        native_tu15_crt_integer::divide_unsigned_64<false, Image>(state);
        return;
    }
    throw std::runtime_error("Unexpected wide formatter dependency " + std::to_string(target));
}"""]
    for symbol, pin in SOURCE_PINS.items():
        match = body(source, symbol, complete_cfg=True)
        assert digest(match) == pin, symbol
        child = match[0].replace(f"static void run_{symbol}",
            f"template<SourcePhysicsContactImage Image>\nvoid run_wide_fixture_{symbol}")
        child = child.replace(" {\n", " {\n    constexpr native_crt_image::Addresses<Image> image{};\n", 1)
        child = re.sub(r"canonical_branch\((r\(s.memory,.*?\)),s.image\)",
            r"(\1 + (image.legacy ? 0x3b70u : 0u))", child)

        def operand(match):
            value = match[1]
            if value in SOURCE_DATA:
                return SOURCE_DATA[value]
            if value == "0x37d0d1u":
                return f"image.debugger({value})"
            return f"image.crt({value})" if 0x32A4E0 <= int(value[:-1], 16) <= 0x333FFF else value

        child = re.sub(r"selected\((0x[0-9a-f]+u),s.image\)", operand, child)
        child = re.sub(r"instruction\((0x[0-9a-f]+u)\)", r"instruction(image.crt(\1))", child)
        child = re.sub(r"(s\.push\(|s\.observe,|dispatch\(s,target,)(0x[0-9a-f]+u)", r"\1image.crt(\2)", child)
        child = child.replace("dispatch(s,target,", "wide_fixture_dispatch<Image>(s,target,")
        child = child.replace("run_37d0d1(s);", "throw std::runtime_error(\"Wide flush requested the debugger\");")
        child = child.replace("run_330389(s);", "native_crt_single_byte_widen::convert<false, Image>(s);")
        child = re.sub(r"\brun_([0-9a-f]+)\(s\)", r"run_wide_fixture_\1<Image>(s)", child)
        parts.append(child)
    parts.insert(1, "template<SourcePhysicsContactImage Image> void run_wide_fixture_330491(WorldState &s);")
    parts[2] = parts[2].replace("wide_fixture_dispatch<Image>(s,target,image.crt(0x32bfedu),false);",
        "run_wide_fixture_330491<Image>(s);")
    assert "run_wide_fixture_330491<Image>(s);" in parts[2]
    (scratch / "original_wide_formatter_children.inc").write_text("\n\n".join(parts) + "\n")


def original(label, scratch, execute):
    profile = PROFILES[label]
    path, pin, delta = profile[:3]
    assert sha(path) == pin
    image = Xbe(path)
    code = _Code(image, ".text")
    source = PROVIDER.read_text()
    entries = {address - delta for address in ORIGINAL_PINS}
    sites, wrapper_sites = set(), set()
    for symbol, (count, *pins) in ORIGINAL_PINS.items():
        if symbol == 0x32DB25:
            translated = body(source, "32db25", complete_cfg=True)
            assert digest(translated) == SOURCE_PINS["32db25"]
            current = {int(pc, 16) - delta for pc in re.findall(r"instruction\((0x[0-9a-f]+)u\)", translated[0])}
        else:
            current = set(_trace(code, symbol - delta, entries).code)
        listing = "".join(f"{pc:08x} {code.at(pc).bytes.hex()} {code.at(pc).mnemonic} {code.at(pc).op_str}\n"
                          for pc in sorted(current))
        assert len(current) == count and sha256(listing.encode()).hexdigest() == pins[bool(delta)], hex(symbol)
        if symbol == ENTRY:
            wrapper_sites = current
        sites.update(current)
    for dependency in (0x330389, 0x3322A0):
        sites.update(_trace(code, dependency - delta, entries).code)
    selected = dict(address_map={}, instruction_map={f"{pc:x}": pc for pc in sorted(sites)},
                    entries={f"{ENTRY - delta:x}": ENTRY - delta})
    table = 0x32E2C9 - delta
    rows = []

    def add(format_text, capacity, arguments=(0,), destination=DESTINATION, *, mutation=None, fault=None):
        index = len(rows)
        row = fixture(profile, index, 0, 0, True)
        stack = row["entry_abi"]["gp"][4]
        random_data = random.Random(ENTRY + index)
        banks = [(address if not delta else legacy, image.read(address if not delta else legacy, size))
                 for address, legacy, size in DATA]
        banks.extend((
            (table, image.read(table, 32)),
            (stack - 1536, random_data.randbytes(1536) +
                b"".join(map(word, (RETURN, destination, capacity, FORMAT, ARGUMENTS))) + bytes(16)),
            (DESTINATION, random_data.randbytes(64)),
            (FORMAT, (format_text + "\0").encode("utf-16le")),
            (ARGUMENTS, b"".join(map(word, arguments))),
            (TEXT, "tΩ\0".encode("utf-16le")),
        ))
        row.update(entry=ENTRY - delta, initial_banks=[dict(address=at, hex=data.hex()) for at, data in banks])
        if mutation is not None:
            site, registers, words = mutation
            row["mutation"] = dict(site=site - delta, gp=registers, words=[(stack + offset, value) for offset, value in words])
        if fault is not None:
            site, address, width, write = fault
            row.update(exit_entry=site - delta, fault=dict(instruction=site - delta, address=address, width=width, write=write))
        rows.append(row)

    for capacity in (0, 1, 2, 3, 4, 6):
        for format_text, arguments in (("", (0,)), ("aΩb", (0,)), ("%ls", (TEXT,)),
                                       ("%5ls", (TEXT,)), ("!%%", (0,)), ("%d", (42,))):
            add(format_text, capacity, arguments)
    add("", 1, mutation=(0x32C02A, [], [(-0x20, 1)]))
    add("", 1, destination=0, fault=(0x32C034, 0, 1, True))
    add("", 1, mutation=(0x32C049, [], [(-0x24, 0)]), fault=(0x32C051, 0, 1, True))
    add("", 1, mutation=(0x32C066, [(5, 0)], []), fault=(0x32C066, 0, 4, False))
    add("", 1, mutation=(ENTRY, [(4, 4)], []), fault=(ENTRY, 0, 4, True))
    image_name = "1.1" if delta else "1.5"
    complete = execute(dict(image=image_name, cases=rows), selected, scratch / "returns")
    prefixes = {}
    for observed in complete["cases"]:
        if rows[observed["id"]].get("fault"):
            continue
        for pc in observed["instructions"]:
            if pc in wrapper_sites and pc not in prefixes:
                prefixes[pc] = dict(rows[observed["id"]], exit_entry=pc, id=len(rows) + len(prefixes))
    assert set(prefixes) == wrapper_sites, sorted(wrapper_sites - set(prefixes))
    stopped = execute(dict(image=image_name, cases=list(prefixes.values())), selected, scratch / "prefixes")
    requests = scratch / "requests.json"
    requests.write_text(json.dumps(rows + list(prefixes.values()), separators=(",", ":")))
    corpus = complete["cases"] + stopped["cases"]
    return requests, corpus, dict(image_sha256=pin, wrapper_sites=len(wrapper_sites),
        normal_returns=sum(row["exit_entry"] == RETURN for row in corpus),
        stopped_prefixes=len(prefixes), actual_faults=sum(bool(row.get("observed_read_fault")) for row in corpus),
        hardware_steps=sum(run["single_stepped_original_instructions"] for run in (complete, stopped)))


def original_put_character(label, scratch, execute):
    profile = PROFILES[label]
    path, pin, delta, descriptor_table = profile[:4]
    assert sha(path) == pin
    image = Xbe(path)
    code = _Code(image, ".text")
    canonical = 0x32BF34
    descriptor_page, guard = 0x61306000, 0x61307000
    invalid_descriptor = 0x4699A0 if delta else 0x46EA60
    stream = 0x61303000
    symbols = (canonical, 0x330491, 0x32D0B1, 0x3305B9, 0x32F1E5, 0x330179)
    entries = {symbol - delta for symbol in symbols}
    by_function = {symbol: set(_trace(code, symbol - delta, entries).code) for symbol in symbols}
    for symbol in (canonical, 0x330491, 0x32D0B1):
        count, *pins = ORIGINAL_PINS[symbol]
        locations = by_function[symbol]
        listing = "".join(f"{pc:08x} {code.at(pc).bytes.hex()} {code.at(pc).mnemonic} {code.at(pc).op_str}\n"
                          for pc in sorted(locations))
        assert len(locations) == count and sha256(listing.encode()).hexdigest() == pins[bool(delta)]
    sites = set().union(*by_function.values())
    selected = dict(address_map={}, entries={f"{canonical - delta:x}": canonical - delta},
                    instruction_map={f"{pc:x}": pc for pc in sorted(sites)})
    rows = []

    def add(flags, descriptor, device, capacity, character, *, mutation=None, fault=None, destination=DESTINATION):
        index = len(rows)
        row = fixture(profile, index, 0, 0, True)
        stack = row["entry_abi"]["gp"][4]
        random_data = random.Random(canonical + index)
        banks = [bank for bank in row["initial_banks"] if bank["address"] not in (stack - 32, stack)]
        banks.extend(dict(address=at, hex=data.hex()) for at, data in (
            (stack - 192, random_data.randbytes(192) + b"".join(map(word, (RETURN, character, stream))) + bytes(16)),
            (stream, b"".join(map(word, (destination, capacity, destination, flags, descriptor, 0, 0, 0)))),
            (DESTINATION, random_data.randbytes(16)),
            (descriptor_table, word(descriptor_page)),
            (descriptor_page, bytes(44) + bytes((device,))),
            (invalid_descriptor, bytes(4) + bytes((device,))),
        ))
        row.update(entry=canonical - delta, initial_banks=banks)
        if mutation is not None:
            site, registers, words = mutation
            row["mutation"] = dict(site=site - delta, gp=registers, words=words)
        if fault is not None:
            site, address, width, write = fault
            row.update(exit_entry=site - delta, fault=dict(instruction=site - delta, address=address, width=width, write=write))
        rows.append(row)

    for flags, descriptor in ((0x42, -1), (0, -1), (0, 1)):
        for device in (0, 0x80):
            for capacity in (0, 1, 2, 7):
                for character in (0x12340000, 0x12340041, 0x123400ff, 0x123403a9):
                    add(flags, descriptor, device, capacity, character)
    add(0, -1, 0x80, 7, 0x41, mutation=(0x32BF7F, [(0, 0)], []))
    add(0, -1, 0x80, 7, 0x41, mutation=(0x32BF7F, [(0, 2)], []))
    add(0, -1, 0x80, 7, 0x41, mutation=(0x32BFC4, [(0, 0xffffffff)], []))
    add(0x42, -1, 0, 2, 0x41, destination=0, fault=(0x32BFDF, 0, 2, True))
    add(0, -1, 0x80, 2, 0x41, destination=0, fault=(0x32BFAA, 0, 1, True))
    add(0x42, -1, 0, 2, 0x41, mutation=(0x32BFD4, [(6, guard - 4)], []), fault=(0x32BFD4, guard, 4, True))
    add(0x42, -1, 0, 2, 0x41, mutation=(0x32BFF7, [(5, 0)], []), fault=(0x32BFF7, 0, 4, False))
    image_name = "1.1" if delta else "1.5"
    complete = execute(dict(image=image_name, cases=rows), selected, scratch / "returns")
    prefixes = {}
    for observed in complete["cases"]:
        if rows[observed["id"]].get("fault"):
            continue
        for pc in observed["instructions"]:
            if pc in by_function[canonical] and pc not in prefixes:
                prefixes[pc] = dict(rows[observed["id"]], exit_entry=pc, id=len(rows) + len(prefixes))
    assert set(prefixes) == by_function[canonical], sorted(by_function[canonical] - set(prefixes))
    stopped = execute(dict(image=image_name, cases=list(prefixes.values())), selected, scratch / "prefixes")
    requests = scratch / "requests.json"
    requests.write_text(json.dumps(rows + list(prefixes.values()), separators=(",", ":")))
    corpus = complete["cases"] + stopped["cases"]
    return requests, corpus, dict(image_sha256=pin, put_character_sites=len(by_function[canonical]),
        normal_returns=sum(row["exit_entry"] == RETURN for row in corpus), stopped_prefixes=len(prefixes),
        actual_faults=sum(bool(row.get("observed_read_fault")) for row in corpus),
        hardware_steps=sum(run["single_stepped_original_instructions"] for run in (complete, stopped)))


def describe_missing_owner(tracer, runner):
    tracer = replace_once(tracer, '"Original reached an undeclared owner"',
        '("Original reached an undeclared owner at " + std::to_string(r.rip) + " in case " + std::to_string(id)).c_str()')
    return tracer, runner


def put_character_oracle(tracer, runner):
    # A fault on this read-modify-write operand aborts both halves. The
    # decoder can report both accesses to the same unmapped address.
    tracer = replace_once(tracer, 'if(declared(p,w.width,false))expected_operand=true;',
        'if(declared(p,w.width,false) || declared(p,w.width,true))expected_operand=true;')
    return describe_missing_owner(tracer, runner)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report", type=Path, required=True)
    parser.add_argument("--compiler", default="g++")
    parser.add_argument("--sanitizers", action="store_true")
    parser.add_argument("--put-character", action="store_true")
    args = parser.parse_args()
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    inputs = (HEADER, DRIVER, PROVIDER, Path(__file__).resolve())
    if args.put_character:
        inputs += (PUT_CHARACTER_HEADER,)
    report = dict(passed=False, owned_scratch=str(scratch), retained_large_artifacts=[],
                  inputs={str(path.relative_to(ROOT)): sha(path) for path in inputs})
    try:
        extract_children(scratch)
        customize = put_character_oracle if args.put_character else describe_missing_owner
        execute, tracer_sha = hardware_with_input_controls(scratch, customize=customize)
        report["tracer_sha256"] = tracer_sha
        binary = scratch / "wide-formatter"
        flags = ("-O1", "-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-no-pie") if args.sanitizers else ("-O2",)
        command = [args.compiler, "-std=c++20", *flags, "-fno-fast-math", "-Iinclude", "-Isrc", "-Itests",
            f"-I{scratch}", "-DHALO2_TEST_NATIVE_FORMATTER_FLUSH", "-DHALO2_TEST_CRT_BOUNDED_WIDE_FORMATTER",
            str(DRIVER), "-o", str(binary)]
        report["compile_command"] = command
        run_original = original_put_character if args.put_character else original
        with ThreadPoolExecutor(max_workers=3) as workers:
            compilation = workers.submit(subprocess.run, command, cwd=ROOT, check=True, capture_output=True, text=True)
            comparisons = {label: workers.submit(run_original, label, scratch / label, execute) for label in PROFILES}
            compilation.result()
            report["images"] = {}
            for label, work in comparisons.items():
                requests, corpus, original_report = work.result()
                report["images"][label] = original_report | compare(binary, label, requests, corpus)
        report["passed"] = True
        return 0
    except Exception as error:
        report["error"] = repr(error)
        if isinstance(error, subprocess.CalledProcessError):
            report["diagnostics"] = error.stderr[-8192:] if error.stderr else None
        raise
    finally:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2, sort_keys=True) + "\n")


if __name__ == "__main__":
    raise SystemExit(main())
