#!/usr/bin/env python3
"""Compare wide integer normalization and its byte-digit scratch on original i386."""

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
from specialize_native_operands import specialize
from validate_native_crt_bounded_utf16 import compare, hardware_with_input_controls, replace_once, word
from validate_native_crt_bounded_wide_formatter import PROVIDER, SOURCE_PINS
from validate_native_crt_formatter_output import DRIVER
from validate_native_crt_parser_integer import custom_carry
from validate_native_crt_wide_output import rmw_oracle
from validate_native_tu15_crt_divide import PROFILES, fixture


HEADER = ROOT / "src/physics/runtime/native_tu15_crt_wide_parser_integer.hpp"
ENTRY, LENGTH, EMIT, DIVIDE = 0x32E0F1, 0x32E1A4, 0x32E1A7, 0x3322A0
FRAME, GUARD = 0x61218000, 0x62201000
TAPE_PINS = ("efffc290af34a76bb0a1db478645a40335fc793878d2ded2c63bb5ba9734575a",
             "fa70e57add6e4bfb2cce7ae75bfea09e97400df0067a583671c25fc5532d7fd9")
LISTING_PINS = {
    "tu15": "3f8414dfcd0940620d93bfa4c3871f26869d27df94a16ba5aab0daa30dc34ae0",
    "mappack11": "dfd1bdfe6df405c814927d2e4ca61b7d2efa6dbbfedf52f91f695e4f29cc07cf",
}


def sha(path):
    return sha256(path.read_bytes()).hexdigest()


def source_pins():
    source = PROVIDER.read_text()
    prepared, _ = specialize(source)
    parsed = [body(text, "32db25", complete_cfg=True) for text in (source, prepared)]
    assert digest(parsed[0]) == SOURCE_PINS["32db25"]
    tapes = [re.search(r"^L32e0f1:.*?(?=^L32e1a4:)", entry[0], re.M | re.S) for entry in parsed]
    assert tuple(sha256(tape[0].encode()).hexdigest() for tape in tapes) == TAPE_PINS
    sites = {int(site, 16) for site in re.findall(r"\binstruction\(0x([0-9a-f]+)u\)", tapes[0][0])}
    assert len(sites) == 70
    return sites, dict(provider_sha256=sha(PROVIDER), prepared_sha256=sha256(prepared.encode()).hexdigest(),
                       raw_body_sha256=digest(parsed[0]), prepared_body_sha256=digest(parsed[1]),
                       raw_tape_sha256=TAPE_PINS[0], prepared_tape_sha256=TAPE_PINS[1])


def fixtures(delta):
    rows = []

    def add(value, text, *, signed=False, keep_high=True, precision=-1, radix=10, bias=39,
            flags=0, continuation=EMIT):
        row = fixture(len(rows), ENTRY-delta, 0, 0)
        g = row["entry_abi"]["gp"]
        g[0], g[2] = value & 0xffffffff, (value >> 32) & 0xffffffff
        g[3] = (g[3] & ~0xff) | (0x40 if signed else 0)
        g[4:7] = [FRAME-0x460, FRAME, 0x8000]
        randomizer = random.Random(ENTRY + len(rows))
        bank = bytearray(randomizer.randbytes(0x640))
        for offset, initial in ((-4, flags | (0x8000 if keep_high else 0)), (-8, precision),
                                (-0x10, radix), (-0x18, 2), (-0x30, bias)):
            bank[0x600+offset:0x604+offset] = word(initial)
        row.update(parser_integer=True, exit_entry=continuation-delta, digits=text,
                   initial_banks=[dict(address=FRAME-0x600, hex=bank.hex()),
                                  dict(address=GUARD-32, hex=(b"\x97" * 32).hex())])
        rows.append(row)
        return row

    for value in (0, 1, 7, 9, 10, 12, 0x80000000, 0xffffffff, 0x100000000, 0x7fffffff00000000):
        add(value, str(value), signed=True)
        add(value, str(value & 0xffffffff), keep_high=False)
    for value in (-1, -0x100000000, -0x400080001fe7, -0x8000000000000000):
        add(value, str(-value), signed=True)
        add(value, str(value & 0xffffffffffffffff))
    for value in (9, 15, 0xffffffff, 0x11223344fedcb987):
        add(value, f"{value:X}", radix=16, bias=7)
        add(value, f"{value:x}", radix=16, bias=39)
    add(5, "05", radix=8, flags=0x200, continuation=LENGTH)
    add(7, "007", radix=8, flags=0x200, precision=3)
    add(0, "0", radix=8, flags=0x200, precision=0, continuation=LENGTH)
    add(0, "", precision=0)
    add(1, "0" * 511 + "1", precision=513)
    add(1, "0" * 511 + "1", precision=512)
    add(23, "00000023", precision=8, flags=8)
    add(5, "5", precision=-0x80000000, flags=8)
    add(0, "0", flags=0x200, radix=8)
    normal = len(rows)

    row = add(-0x100000001, "8589934593", signed=True)
    row["mutation"] = dict(site=0x32E102-delta, gp=[], carry=False)
    row = add(23, "00023")
    row["mutation"] = dict(site=0x32E146-delta, gp=[], words=[[FRAME-8, 5]])
    row = add(12, "z", radix=16)
    row["mutation"] = dict(site=0x32E172-delta, gp=[], words=[[FRAME-0x30, 62]])
    row = add(12, "92")
    row["mutation"] = dict(site=0x32E175-delta, gp=[[1, ord('9')]], skip=1)
    # A live observer can change the branch after the low-word test. The
    # zero high word then retains the observed NEG/ADC/NEG sequence.
    row = add(2, str(0xffffffffffffffff - 1), signed=True)
    row["mutation"] = dict(site=0x32E0FE-delta, gp=[], carry=True)
    mutations = len(rows)-normal

    for site, reg, value, width, write, options in (
        (0x32E107, 5, GUARD+3, 1, False, dict(value=-2, signed=True)),
        (0x32E116, 5, GUARD+8, 4, False, dict(value=154)),
        (0x32E149, 5, GUARD+8, 4, False, dict(value=154)),
        (0x32E15A, 4, GUARD+4, 4, True, dict(value=154)),
        (0x32E15E, 4, GUARD+4, 4, True, dict(value=154)),
        (0x32E175, 6, GUARD, 1, True, dict(value=154)),
        (0x32E191, 1, GUARD, 1, False, dict(value=5, radix=8, flags=0x200, continuation=LENGTH)),
        (0x32E1A0, 1, GUARD, 1, True, dict(value=5, radix=8, flags=0x200, continuation=LENGTH)),
    ):
        row = add(text=None, **options)
        row.update(exit_entry=site-delta, fault=dict(instruction=site-delta, address=GUARD, width=width, write=write),
                   mutation=dict(site=site-delta, gp=[[reg, value]]))
    return rows, normal, mutations


def check_digits(request, original, delta):
    output = bytes.fromhex(original["final_banks"][0]["hex"])
    count = int.from_bytes(output[0x5f0:0x5f4], "little")
    if request["exit_entry"] == LENGTH-delta:
        count = original["exit"]["gp"][0]
    offset = int.from_bytes(output[0x5f4:0x5f8], "little") - (FRAME-0x600)
    expected = request["digits"].encode()
    assert count == len(expected) and 0 <= offset < len(output), (request["id"], count, len(expected), offset)
    assert output[offset:offset+count] == expected, (request["id"], expected, output[offset:offset+count])


def physical(label, folder, execute, canonical_sites):
    path, image_pin, delta, divide_pins = PROFILES[label]
    assert sha(path) == image_pin
    code = _Code(Xbe(path), ".text")
    sites = {pc-delta for pc in canonical_sites}
    divide = DIVIDE-delta
    child = set(_trace(code, divide, {divide}).code)

    def authenticate(sites, count, pin):
        tape = "".join(f"{pc:08x} {code.at(pc).bytes.hex()} {code.at(pc).mnemonic} {code.at(pc).op_str}\n"
                       for pc in sorted(sites))
        assert len(sites) == count and sha256(tape.encode()).hexdigest() == pin

    authenticate(sites, 70, LISTING_PINS[label])
    authenticate(child, 58, divide_pins[0])
    assert code.at(0x32E15E - delta).operands[0].imm == divide
    for edge in (0x32DEB7, 0x32E0DF):
        assert code.at(edge-delta).operands[0].imm == ENTRY-delta
    predecessor = code.at(0x32E0EF-delta)
    assert predecessor.address + predecessor.size == ENTRY-delta
    selected = dict(address_map={}, entries={f"{ENTRY-delta:x}": ENTRY-delta},
                    instruction_map={f"{pc:x}": pc for pc in sorted(sites | child)})
    rows, normal, mutations = fixtures(delta)
    image = "1.1" if delta else "1.5"
    original = execute(dict(image=image, cases=rows), selected, folder / "continuations")
    prefixes = {}
    for request, observed in zip(rows[:normal+mutations], original["cases"][:normal+mutations], strict=True):
        check_digits(request, observed, delta)
        if request["id"] >= normal:
            assert request["mutation"]["site"] in observed["instructions"]
            continue
        seen = set()
        for pc in observed["instructions"]:
            if pc not in sites or pc in seen:
                continue
            seen.add(pc)
            if pc not in prefixes:
                prefixes[pc] = dict(request, exit_entry=pc, id=len(rows)+len(prefixes))
    assert prefixes.keys() == sites, sorted(sites-prefixes.keys())
    for index, (site, occurrence) in enumerate(((0x32E149, 12), (0x32E15E, 100), (0x32E175, 511))):
        pc = site-delta
        rows_with_digits = (row for row in rows[:normal] if len(row["digits"]) == 512)
        row = next(rows_with_digits)
        prefixes[pc, occurrence] = dict(row, exit_entry=pc, before_repeat=occurrence, id=len(rows)+len(prefixes))
    stopped = execute(dict(image=image, cases=list(prefixes.values())), selected, folder / "prefixes")
    request = folder / "requests.json"
    request.write_text(json.dumps(rows + list(prefixes.values()), separators=(",", ":")))
    return request, original["cases"]+stopped["cases"], dict(image_sha256=image_pin, site_count=len(sites),
        listing_sha256=LISTING_PINS[label], native_divide_entry=hex(divide), divide_listing_sha256=divide_pins[0],
        original_divide_entries=sum(row["instructions"].count(divide) for row in original["cases"]),
        normal_continuations=normal, observer_mutations=mutations, hardware_faults=len(rows)-normal-mutations,
        interrupted_prefixes=len(prefixes), hardware_steps=sum(run["single_stepped_original_instructions"]
            for run in (original, stopped)), original_instruction_patches=original["original_instruction_patches"],
        backend=original["oracle_backend"])


def make_driver(scratch):
    source = replace_once(DRIVER.read_text(), "native_tu15_crt_parser_integer.hpp", "native_tu15_crt_wide_parser_integer.hpp")
    source = replace_once(source, "stage_parser_integer<Literal, Image>", "stage_wide_parser_integer<Literal, Image>")
    path = scratch / "wide_parser_integer_driver.cpp"
    path.write_text(source)
    return path


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--report", type=Path, required=True)
    ap.add_argument("--compiler", action="append")
    ap.add_argument("--sanitizers", action="store_true")
    args = ap.parse_args()
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    paths = (HEADER, Path(__file__), DRIVER, PROVIDER, *(ROOT / item for item in (
        "src/physics/runtime/native_crt_stack_store.hpp", "src/physics/runtime/native_tu15_crt_divide.hpp",
        "src/physics/runtime/native_tu15_object_tick.hpp", "tools/validate_native_crt_bounded_utf16.py",
        "tools/validate_native_crt_parser_integer.py", "tools/validate_native_crt_wide_output.py",
        "tools/validate_native_tu15_crt_divide.py", "tools/sandbox_first_person_hardware_trace_tu15.cpp",
        "tools/oracle_sandbox_first_person_hardware_tu15.py")))
    inputs = {str(path.relative_to(ROOT)): sha(path) for path in paths}
    report = dict(passed=False, inputs=inputs, results=[], owned_scratch=str(scratch), retained_large_artifacts=[])
    try:
        sites, report["combat_action_pins"] = source_pins()
        execute, tracer_sha = hardware_with_input_controls(scratch,
            customize=lambda tracer, bridge: rmw_oracle(*custom_carry(tracer, bridge)))
        report["generated_tracer_sha256"] = tracer_sha
        driver = make_driver(scratch)
        report["generated_driver_sha256"] = sha(driver)
        with ThreadPoolExecutor(max_workers=2) as pool:
            work = {label: pool.submit(physical, label, scratch / label, execute, sites) for label in PROFILES}
            corpus = {label: task.result() for label, task in work.items()}
        report["original"] = {label: data[2] for label, data in corpus.items()}
        for compiler in args.compiler or ["g++", "clang++"]:
            binary = scratch / ("wide-parser-integer-" + Path(compiler).name)
            command = [compiler, "-std=c++20", "-O2", "-fno-fast-math", "-ffp-contract=off", "-frounding-math",
                       *[f"-I{ROOT/path}" for path in ("src", "include", "tests")], "-DHALO2_TEST_CRT_PARSER_INTEGER",
                       "-DHALO2_TEST_NATIVE_FORMATTER_FLUSH", str(driver), "-o", str(binary)]
            if args.sanitizers:
                command[1:1] = ["-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-fno-omit-frame-pointer"]
            build = subprocess.run(command, capture_output=True, text=True, timeout=350)
            if build.returncode:
                raise ValueError(build.stderr[-7600:])
            invalid = dict(fixtures(0)[0][0], entry=ENTRY+3)
            request = scratch / "invalid-entry.json"
            request.write_text(json.dumps([invalid]))
            result = subprocess.run([binary, "tu15", request], capture_output=True, text=True, timeout=30)
            assert result.returncode == 1 and result.stderr.strip() == "Unverified wide CRT parser integer entry"
            report["results"].append(dict(compiler=compiler, command=command, invalid_entries_rejected=1,
                profiles={label: compare(binary, label, *data[:2]) for label, data in corpus.items()}))
        assert all(sha(ROOT / path) == expected for path, expected in inputs.items())
        report["passed"] = True
    except Exception as error:
        report["error"] = repr(error)
        raise
    finally:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2, sort_keys=True) + "\n")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
