#!/usr/bin/env python3
"""Compare wide formatter grammar and literal output with unchanged i386 code."""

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
from validate_native_crt_bounded_wide_formatter import ORIGINAL_PINS, PROVIDER, SOURCE_PINS
from validate_native_crt_formatter_output import DRIVER
from validate_native_crt_wide_output import rmw_oracle
from validate_native_tu15_crt_divide import PROFILES, fixture


HEADER = ROOT / "src/physics/runtime/native_tu15_crt_wide_parser_grammar.hpp"
PERCENT, FLAGS, WIDTH, DOT, PRECISION, SIZE, LITERAL = (0x32DBA1, 0x32DBBE, 0x32DC08, 0x32DC44,
                                                       0x32DC4D, 0x32DC86, 0x32DD3B)
CONVERSION, CLEANUP, FETCH = 0x32DD53, 0x32E2B1, 0x32E2B2
EMIT, PUTWC, FLUSH = 0x32DA9E, 0x32BF34, 0x330491
FRAME, TEXT, ARGS, STREAM, BUFFER, GUARD = 0x61218000, 0x61310000, 0x61310100, 0x61310200, 0x61310300, 0x62201000
TAPE_PINS = ("a544e112a8194944765c7f44339abc13a4e63c5436659dd2081ccb75b9ab59fe",
             "b9d2eccc022c898ab993a70a05a10833e5655664ff1ac016837f14b0de029592")
LISTING_PINS = ("34720c42e13b5f6ab2204eac62d5b22ff29082f2a3ae83a41d252b03229da7c0",
                "948e6ed3cd77b8b6c16d191d5073ce6a485b45cfdbdfd11c8ebd74f4a52d3a8d")


def sha(path):
    return sha256(path.read_bytes()).hexdigest()


def source_pins():
    source = PROVIDER.read_text()
    prepared, _ = specialize(source)
    parsed = [body(text, "32db25", complete_cfg=True) for text in (source, prepared)]
    assert digest(parsed[0]) == SOURCE_PINS["32db25"]
    tapes = [re.search(r"^L32dba1:.*?(?=^L32dd53:)", part[0], re.M | re.S)[0] for part in parsed]
    assert tuple(sha256(tape.encode()).hexdigest() for tape in tapes) == TAPE_PINS
    sites = {int(site, 16) for site in re.findall(r"\binstruction\(0x([0-9a-f]+)u\)", tapes[0])}
    assert len(sites) == 117
    return sites, dict(provider_sha256=sha(PROVIDER), prepared_sha256=sha256(prepared.encode()).hexdigest(),
        raw_body_sha256=digest(parsed[0]), prepared_body_sha256=digest(parsed[1]), raw_tape_sha256=TAPE_PINS[0],
        prepared_tape_sha256=TAPE_PINS[1])


def fixtures(delta):
    rows = []

    def add(entry, character=0, *, suffix="", argument=0, remaining=16, count_only=False, literal=None, count=6,
            frame_slots=(), char_buffer=BUFFER):
        index = len(rows)
        row = fixture(index, entry-delta, 0, 0)
        row.update(parser_grammar=True, exit_entry=(CLEANUP if literal is not None else FETCH)-delta,
                   expected_literal=literal, count_only=count_only, start_count=count, remaining=remaining,
                   expected_count=0xffffffff if not count_only and (literal == 0xffff or remaining < 2) else count+1)
        gp = row["entry_abi"]["gp"]
        gp[3] = (gp[3] & 0xffff0000) | (ord(character) if isinstance(character, str) else character)
        gp[4:8] = [FRAME-0x45c, FRAME, 0x20, 2]
        rng = random.Random(PERCENT + index)
        bank = bytearray(rng.randbytes(0x640))
        for offset, value in ((8, STREAM), (12, TEXT), (16, ARGS), (-4, 0x51519151), (-8, 11), (-0x14, count),
                              (-0x18, 7), (-0x1c, 17), (-0x20, 13), (-0x34, 19), (-0x3c, 23), (-0x40, 29), *frame_slots):
            bank[0x600+offset:0x604+offset] = word(value)
        base = 0 if count_only else char_buffer
        stream = b"".join(map(word, (base, remaining, base, 0x42, 0xffffffff, 0, 8)))
        row["initial_banks"] = [dict(address=address, hex=data.hex()) for address, data in (
            (FRAME-0x600, bank), (TEXT, (suffix+"\0").encode("utf-16le")), (ARGS, word(argument)+bytes(12)),
            (STREAM, stream), (BUFFER, rng.randbytes(32)), (GUARD-32, rng.randbytes(32)))]
        rows.append(row)
        return row

    add(PERCENT)
    for character in " #+-0!" + "\u0120\u8030":
        add(FLAGS, character)
    for entry in (WIDTH, PRECISION):
        for argument in (-0x80000000, -13, 0, 23, 0x7fffffff):
            add(entry, '*', argument=argument)
        for character in "09\u012a\uff41":
            add(entry, character)
        add(entry, '5', frame_slots=((-0x20, 0x7fffffff), (-8, 0x7fffffff)))
    add(DOT)
    for character in "hlwq\u0149\u8077":
        add(SIZE, character)
    for suffix in ("64d", "32d", "d", "i", "o", "u", "x", "X"):
        add(SIZE, 'I', suffix=suffix)
    for suffix in ("", "60d", "33d", "6\u0134d", "\u01364d", "\u0164", "Ω", "z"):
        add(SIZE, 'I', suffix=suffix, literal=ord('I'))

    for value in (0, ord('a'), 0x394, 0x8000, 0xffff, 0xd800):
        add(LITERAL, value, literal=value, remaining=16)
        add(LITERAL, value, literal=value, count_only=True)
        add(LITERAL, value, literal=value, remaining=0)
    normal = len(rows)

    row = add(SIZE, 'I', suffix="64d")
    row["initial_banks"].append(dict(address=TEXT+0x100, hex="3600340078000000"))
    row["mutation"] = dict(site=0x32DCC7-delta, gp=[], words=[[FRAME+12, TEXT+0x100]])
    row = add(SIZE, 'I', suffix="3xd")
    row["mutation"] = dict(site=0x32DCE7-delta, gp=[], words=[[TEXT+2, 0x00640032]])
    row = add(FLAGS, ' ')
    row["mutation"] = dict(site=0x32DC00-delta, gp=[[7, 0x09980800]])
    row = add(LITERAL, 'a', literal=0x03a9)
    row["mutation"] = dict(site=0x32DD3E-delta, gp=[[3, 0x889903a9]])
    row = add(LITERAL, 'a', literal=0x2222)
    row["mutation"] = dict(site=0x32DD49-delta, gp=[], words=[[FRAME-0x460, 0x88ab2222]])
    row = add(PRECISION, '*', argument=7)
    row["mutation"] = dict(site=0x32DC5A-delta, gp=[], words=[[ARGS, 0xfffffffd]])
    mutations = len(rows)-normal

    for entry, char, suffix, site, reg, value, size, write in (
        (PERCENT, 0, "", 0x32DBA3, 5, GUARD+8, 4, False),
        (PERCENT, 0, "", 0x32DBA7, 5, GUARD+0x40, 4, True),
        (WIDTH, '*', "", 0x32DC15, 0, GUARD+4, 4, False),
        (SIZE, 'I', "64", 0x32DCBE, 0, GUARD-1, 2, False),
        (SIZE, 'I', "64", 0x32DCCA, 1, GUARD-2, 2, False),
        (SIZE, 'I', "32", 0x32DCE7, 1, GUARD-3, 2, False),
        (LITERAL, 'a', "", 0x32DD3E, 4, GUARD+4, 4, True),
        (LITERAL, 'a', "", 0x32DD49, 4, GUARD+4, 4, True),
    ):
        row = add(entry, char, suffix=suffix)
        row.update(exit_entry=site-delta, fault=dict(instruction=site-delta, address=GUARD, width=size, write=write),
                   mutation=dict(site=site-delta, gp=[[reg, value]]))
    return rows, normal, mutations


def check_literal(request, original):
    value = request["expected_literal"]
    if value is None:
        return
    frame = bytes.fromhex(original["final_banks"][0]["hex"])
    actual = int.from_bytes(frame[0x5ec:0x5f0], "little")
    assert actual == request["expected_count"], (request["id"], value, actual, request["expected_count"])
    output = original["final_banks"][4]["hex"]
    if request["count_only"]:
        assert output == request["initial_banks"][4]["hex"]
    elif request["remaining"] > 0:
        assert output[:4] == word(value, 2).hex()
    else:
        assert output == request["initial_banks"][4]["hex"]


def physical(label, folder, execute, canonical_sites):
    path, pin, delta, _ = PROFILES[label]
    assert sha(path) == pin
    code = _Code(Xbe(path), ".text")
    sites = {pc-delta for pc in canonical_sites}
    roots = {pc-delta for pc in (EMIT, PUTWC, FLUSH)}

    def authenticate(sites, count, pin):
        tape = "".join(f"{pc:08x} {code.at(pc).bytes.hex()} {code.at(pc).mnemonic} {code.at(pc).op_str}\n"
                       for pc in sorted(sites))
        assert len(sites) == count and sha256(tape.encode()).hexdigest() == pin

    authenticate(sites, 117, LISTING_PINS[bool(delta)])
    original_sites = set(sites)
    for root in (EMIT, PUTWC, FLUSH):
        count, *pins = ORIGINAL_PINS[root]
        child = set(_trace(code, root-delta, roots).code)
        authenticate(child, count, pins[bool(delta)])
        original_sites.update(child)
    assert code.at(0x32DD49-delta).operands[0].imm == EMIT-delta
    assert code.at(0x32DD4E-delta).operands[0].imm == CLEANUP-delta
    selected = dict(address_map={}, entries={f"{pc-delta:x}": pc-delta for pc in
                    (PERCENT, FLAGS, WIDTH, DOT, PRECISION, SIZE, LITERAL)},
                    instruction_map={f"{pc:x}": pc for pc in sorted(original_sites)})
    rows, returns, mutations = fixtures(delta)
    image = "1.1" if delta else "1.5"
    original = execute(dict(image=image, cases=rows), selected, folder / "continuations")
    prefixes = {}
    for request, observed in zip(rows[:returns+mutations], original["cases"][:returns+mutations], strict=True):
        check_literal(request, observed)
        if request["id"] >= returns:
            assert request["mutation"]["site"] in observed["instructions"]
            continue
        for pc in observed["instructions"]:
            if pc in sites and pc not in prefixes:
                prefixes[pc] = dict(request, exit_entry=pc, id=len(rows)+len(prefixes))
    assert prefixes.keys() == sites, sorted(sites-prefixes.keys())
    interrupted = execute(dict(image=image, cases=list(prefixes.values())), selected, folder / "prefixes")
    request = folder / "requests.json"
    request.write_text(json.dumps(rows + list(prefixes.values()), separators=(",", ":")))
    return request, original["cases"]+interrupted["cases"], dict(image_sha256=pin, site_count=len(sites),
        listing_sha256=LISTING_PINS[bool(delta)], normal_continuations=returns, observer_mutations=mutations,
        hardware_faults=len(rows)-returns-mutations, interrupted_prefixes=len(prefixes),
        literal_edges=sum(row["instructions"].count(EMIT-delta) for row in original["cases"]),
        writer_edges=sum(row["instructions"].count(PUTWC-delta) for row in original["cases"]),
        wide_flush_edges=sum(row["instructions"].count(FLUSH-delta) for row in original["cases"]),
        hardware_steps=sum(run["single_stepped_original_instructions"] for run in (original, interrupted)),
        original_instruction_patches=original["original_instruction_patches"], backend=original["oracle_backend"])


def make_driver(scratch):
    source = replace_once(DRIVER.read_text(), '#include "physics/runtime/native_tu15_crt_parser_grammar.hpp"', '''
#include "physics/runtime/native_tu15_crt_wide_parser_grammar.hpp"
#include "physics/runtime/native_tu15_crt_wide_output.hpp"
#include "physics/runtime/native_tu15_crt_put_wide_character.hpp"
#include "physics/runtime/native_tu15_crt_wide_flush.hpp"''')
    source = replace_once(source, "const auto next = apply_parser_grammar<Literal, Image>(state, entry, emit);", '''
            const auto reject = [](WorldState&, std::uint32_t, std::uint32_t) {
                throw std::runtime_error("Unexpected external service in wide grammar proof");
            };
            const auto flush_wide = [&](WorldState& child) { flush_wide_character<Literal, Image>(child, reject); };
            const auto put = [&](WorldState& child) { put_wide_character<Literal, Image>(child, reject, flush_wide); };
            const auto emit_wide = [&](WorldState& child) {
                native_tu15_crt_wide_output::emit_character<Literal, Image>(child, put);
            };
            const auto next = apply_wide_parser_grammar<Literal, Image>(state, entry, emit_wide);''')
    path = scratch / "wide_parser_grammar_driver.cpp"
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
        "src/physics/runtime/native_crt_stack_store.hpp", "src/physics/runtime/native_tu15_crt_wide_output.hpp",
        "src/physics/runtime/native_tu15_crt_put_wide_character.hpp", "src/physics/runtime/native_tu15_crt_wide_flush.hpp",
        "src/physics/runtime/native_tu15_object_tick.hpp", "tools/validate_native_crt_bounded_utf16.py",
        "tools/validate_native_crt_bounded_wide_formatter.py", "tools/validate_native_crt_wide_output.py",
        "tools/validate_native_tu15_crt_divide.py", "tools/sandbox_first_person_hardware_trace_tu15.cpp",
        "tools/oracle_sandbox_first_person_hardware_tu15.py")))
    inputs = {str(path.relative_to(ROOT)): sha(path) for path in paths}
    report = dict(passed=False, inputs=inputs, results=[], owned_scratch=str(scratch), retained_large_artifacts=[])
    try:
        sites, report["combat_action_pins"] = source_pins()
        execute, tracer_sha = hardware_with_input_controls(scratch, customize=rmw_oracle)
        report["generated_tracer_sha256"] = tracer_sha
        driver = make_driver(scratch)
        report["generated_driver_sha256"] = sha(driver)
        with ThreadPoolExecutor(max_workers=2) as pool:
            work = {label: pool.submit(physical, label, scratch / label, execute, sites) for label in PROFILES}
            corpus = {label: task.result() for label, task in work.items()}
        report["original"] = {label: data[2] for label, data in corpus.items()}
        for compiler in args.compiler or ["g++", "clang++"]:
            binary = scratch / ("wide-parser-grammar-" + Path(compiler).name)
            command = [compiler, "-std=c++20", "-O2", "-fno-fast-math", "-ffp-contract=off", "-frounding-math",
                       *[f"-I{ROOT/path}" for path in ("src", "include", "tests")], "-DHALO2_TEST_CRT_PARSER_GRAMMAR",
                       "-DHALO2_TEST_NATIVE_FORMATTER_FLUSH", str(driver), "-o", str(binary)]
            if args.sanitizers:
                command[1:1] = ["-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-fno-omit-frame-pointer"]
            build = subprocess.run(command, capture_output=True, text=True, timeout=350)
            if build.returncode:
                raise ValueError(build.stderr[-7600:])
            invalid = dict(fixtures(0)[0][0], entry=PERCENT+2)
            request = scratch / "invalid-entry.json"
            request.write_text(json.dumps([invalid]))
            result = subprocess.run([binary, "tu15", request], capture_output=True, text=True, timeout=30)
            assert result.returncode == 1 and result.stderr.strip() == "Unverified wide CRT parser grammar entry"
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
