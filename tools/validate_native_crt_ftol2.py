#!/usr/bin/env python3
"""Compare x87 _ftol2 against original hardware and authenticated provider bodies."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import random
import re
import subprocess
import types

from native_live_support_leaves_replacements import LEAVES, body, digest
from oracle_smg_firing_1_1 import ROOT, Xbe, _Code, _trace
from validate_native_crt_bounded_utf16 import hardware_with_input_controls, replace_once, word
from validate_native_crt_descriptor_mode import PROFILES, fixture, sha
from validate_native_crt_formatter_output import DRIVER


ENTRY, RETURN = 0x32cc0c, 0x63000000
UNMAPPED = 0x61a01000
HEADER = ROOT / "src/physics/runtime/native_crt_ftol2.hpp"
LISTING_SHA = {
    "tu15": "781dbbfb197780a592fe0fc3f54400ed91a9c83d9d7d1c51da7d2ba746e31814",
    "mappack11": "409c37b044b4b2517de76b69e04517e3e5bc9e09f8389474c06ced0a9104be4c",
}
PROVIDERS = {
    "tracked": "src/rendering/effects/source_lens_query_tu15_generated.cpp",
    "tracked_explicit": "src/campaign/ai/source_ai_frame_tu15_generated.cpp",
    "untracked": "src/physics/physics_live_support_tu15_generated.cpp",
}


def extended(sign, exponent, mantissa):
    return (word(mantissa, 8) + word((sign << 15) | exponent, 2)).hex()


ONE = 1 << 63
SUBNORMAL = extended(0, 0, 1)
QNAN = extended(0, 0x7fff, ONE | (1 << 62) | 0x15)
SNAN = extended(0, 0x7fff, ONE | 0x77)
SPECIAL = (extended(0, 0, 0), extended(1, 0, 0), SUBNORMAL,
           extended(1, 0, 1), extended(0, 0x7fff, ONE), extended(1, 0x7fff, ONE), QNAN, SNAN)
FINITE = tuple(extended(sign, exponent, mantissa) for sign in (0, 1) for exponent, mantissa in (
    (0x3ffb, ONE), (0x3ffe, ONE), (0x3ffe, ONE | (1 << 62)), (0x3fff, ONE),
    (0x3fff, ONE | (1 << 62)), (0x4000, ONE | (1 << 61)), (0x4001, ONE + 0x73),
    (0x401e, 2 * ONE - 1), (0x401f, ONE), (0x403d, 2 * ONE - 1), (0x403e, ONE),
    (0x403e, ONE + 1), (0x407f, ONE + 1)))


def rows(profile, specials=True):
    offset = profile[2]
    cases = []
    for control in (0x7f, 0x27f, 0x37f, 0x77f, 0xb7f, 0xf7f):
        for value in FINITE + (SPECIAL if specials else ()):
            index = len(cases)
            row = fixture(profile, index, 0, 0, True)
            abi = row["entry_abi"]
            sp = abi["gp"][4] + (index % 7) * 4
            abi["gp"][4] = sp
            rng = random.Random(ENTRY + index)
            top = (index + 3) & 7
            lanes = [value] + [extended(0, 0x3fff, ONE + i) for i in range(index % 5)]
            tags = 0xffff
            for lane in range(len(lanes)):
                tags &= ~(3 << (((top + lane) & 7) * 2))
            abi.update(x87_values=lanes, x87_tag=tags, x87_control_word=control,
                       x87_status=(top << 11) | (rng.randint(0, 15) & 0x3f) | (rng.randint(0, 7) << 8),
                       eflags=abi["eflags"] & ~0x400)
            # C3 plus condition bits vary while TOP is controlled independently.
            if index & 1:
                abi["x87_status"] |= 0x4000
            payload = rng.randbytes(80) + word(RETURN)
            row.update(entry=ENTRY - offset, initial_banks=[dict(address=sp - 80, hex=payload.hex())])
            cases.append(row)
    changes = ((0x32cc1f, True, 0x80000000, 0), (0x32cc23, True, 0, 0x01010101),
               (0x32cc31, False, 2, 0), (0x32cc31, False, 2, 0x80000000),
               (0x32cc47, False, 0, 0xffffffff), (0x32cc5f, False, 0, 0),
               (0x32cc6b, True, 0, 2))
    seeds = (0, 1, 2, 2, 14, 2, 0)
    for pick, (site, update_memory, first, second) in zip(seeds, changes, strict=True):
        base = cases[pick]
        stack = (base["entry_abi"]["gp"][4] - 4 - 0x20) & ~15
        row = dict(base, id=len(cases))
        row["mutation"] = dict(site=site - offset, gp=[] if update_memory else [[first, second]],
                               words=[[stack + 0x10, first], [stack + 0x14, second]] if update_memory else [])
        cases.append(row)
    return cases


def reference(label, scratch, execute):
    profile = PROFILES[label]
    path, pin, offset = profile[:3]
    assert sha(path) == pin
    decoder = _Code(Xbe(path), ".text")
    entry = ENTRY - offset
    sites = sorted(_trace(decoder, entry, {entry}).code)
    listing = "".join(f"{pc:x} {decoder.at(pc).bytes.hex()} {decoder.at(pc).mnemonic} {decoder.at(pc).op_str}\n"
                      for pc in sites)
    assert len(sites) == 37 and sha256(listing.encode()).hexdigest() == LISTING_SHA[label]
    mapping = dict(address_map={}, entries={f"{entry:x}": entry}, instruction_map={f"{site:x}": site for site in sites})
    unbroken = rows(profile)
    image = "1.5" if label == "tu15" else "1.1"
    complete = execute(dict(image=image, cases=unbroken), mapping, scratch / "returns")
    prefixes = {}
    for case in complete["cases"]:
        if "mutation" in case:
            continue
        for pc in case["instructions"]:
            key = (pc, case["entry_abi"]["x87_control_word"], case["entry_abi"]["x87_values"][0][16:] == "ff7f")
            if key not in prefixes:
                prefixes[key] = dict(unbroken[case["id"]], exit_entry=pc, id=len(unbroken) + len(prefixes))
    assert {pc for pc, _, _ in prefixes} == set(sites)
    interrupted = execute(dict(image=image, cases=list(prefixes.values())), mapping, scratch / "prefixes")
    requests = unbroken + list(prefixes.values())
    for site, width, displacement, writing in ((0x32cc17, 4, 0x18, True), (0x32cc1b, 8, 0x10, True),
                                               (0x32cc1f, 8, 0x10, False), (0x32cc23, 4, 0x18, False)):
        actual = site - offset
        requests.append(dict(requests[0], id=len(requests), exit_entry=actual,
            mutation=dict(site=actual, gp=[[4, UNMAPPED - displacement]], words=[]),
            fault=dict(instruction=actual, address=UNMAPPED, width=width, write=writing)))
    faults = execute(dict(image=image, cases=requests[-4:]), mapping, scratch / "faults")
    observer = dict(requests[0], id=len(requests), exit_entry=0x32cc1b - offset, throw_after_store=True)
    post_store = dict(observer, exit_entry=0x32cc1f - offset)
    committed = execute(dict(image=image, cases=[post_store]), mapping, scratch / "observer")
    after = committed["cases"][0]
    after["exit_entry"] = observer["exit_entry"]
    after["exit"]["x87_values"] = [requests[0]["entry_abi"]["x87_values"][0], *after["exit"]["x87_values"]]
    status = after["exit"]["x87_status"]
    after["exit"]["x87_status"] = (status & ~0x3800) | ((((status >> 11) - 1) & 7) << 11)
    requests.append(observer)
    return requests, complete["cases"] + interrupted["cases"] + faults["cases"] + [after], dict(
        original_image_sha256=pin, original_listing_sha256=LISTING_SHA[label], original_instruction_patches=[],
        original_sites=len(sites), returns=len(unbroken), prefixes=len(prefixes), physical_page_faults=4,
        post_store_observer_interruptions=1,
        original_instructions=sum(run["single_stepped_original_instructions"] for run in (
            complete, interrupted, faults, committed)))


def provider_code():
    helpers = '''
namespace legacy_ftol2 {
std::uint32_t native_single_spill(long double value, std::uint16_t& status) {
    const auto result = native_live_support::x87::store_single(value);
    status = (status & ~0x200u) | (result.rounded_up ? 0x200u : 0u);
    return std::uint32_t(result.bits);
}
std::uint64_t native_integer_spill64(long double value, std::uint16_t& status) {
    const auto result = native_live_support::x87::store_int64(value);
    status = (status & ~0x200u) | (result.rounded_up ? 0x200u : 0u);
    return result.bits;
}
std::uint64_t native_integer_spill64(long double value) {
    return native_live_support::x87::store_int64(value).bits;
}
std::uint64_t native_read64(const SourcePhysicsContactMemory& memory, std::uint32_t address) {
    return native_crt_ftol2::detail::read_integer(memory, address);
}
'''
    pins = {}
    definitions = []
    for label, relative in PROVIDERS.items():
        path = ROOT / relative
        original = body(path.read_text(), "32cc0c")
        pin = digest(original)
        assert pin in LEAVES["32cc0c"][0]
        definitions.append(re.sub(r"selected\((0x[0-9a-f]+u),s\.image\)", r"\1", original[0])
                           .replace("run_32cc0c", "run_" + label, 1))
        pins[label] = dict(source=relative, source_sha256=sha(path), body_sha256=pin)
    return helpers + "\n".join(definitions) + "\n} // namespace legacy_ftol2\n", pins


def driver(target, base):
    source = base.read_text()
    source = '#include "physics/runtime/native_crt_ftol2.hpp"\n' + source
    legacy, pins = provider_code()
    source = replace_once(source, "using Json = nlohmann::json;", "using Json = nlohmann::json;\n" + legacy)
    source = replace_once(source, 'if (site == stop && fault.is_null() && repeats++ == stop_after_repeats)',
                          'if (site == stop && fault.is_null() && !row.value("throw_after_store", false) &&\n'
                          '            repeats++ == stop_after_repeats)')
    source = replace_once(source, '''{"before", encode(store.before)}, {"written", encode(store.written)}});
    };
    const physics_step_detail::FpScope''', '''{"before", encode(store.before)}, {"written", encode(store.written)}});
        if (row.value("throw_after_store", false) && store.instruction == stop) throw Interrupted{};
    };
    const physics_step_detail::FpScope''')
    source = replace_once(source, "        if (entry == pc(0x32d1cau))", '''        if (entry == pc(0x32cc0cu)) {
            using enum native_crt_ftol2::X87Status;
            const auto policy = row.value("ftol_policy", std::string{"physical"});
            if (policy == "physical") native_crt_ftol2::run<Literal, Physical, Image>(state);
            else if (policy == "tracked") native_crt_ftol2::run<Literal, StoreRounding, Image>(state);
            else if (policy == "untracked") native_crt_ftol2::run<Literal, UntrackedStores, Image>(state);
            else if (policy == "legacy_tracked") legacy_ftol2::run_tracked(state);
            else if (policy == "legacy_tracked_explicit") legacy_ftol2::run_tracked_explicit(state);
            else if (policy == "legacy_untracked") legacy_ftol2::run_untracked(state);
            else if (policy == "split") native_crt_ftol2::run<Literal, UntrackedStores, Image, true>(state);
            else throw std::runtime_error("Unexpected CRT conversion policy");
        } else if (entry == pc(0x32d1cau))''')
    target.write_text(source)
    return pins


def hardware(scratch):
    execute, _ = hardware_with_input_controls(scratch)
    tracer = scratch / "trace_utf16.cpp"
    # Capstone marks memory-destination FST/FISTP as reads. The original
    # hardware runner already records their writes, including store faults.
    script = Path(execute.__code__.co_filename)
    source = script.read_text()
    source = replace_once(source, "operand.access & CS_AC_READ and not address_only:",
                          "operand.access & CS_AC_READ and not address_only and "
                          "i.mnemonic not in ('fst','fstp','fistp'):")
    source = replace_once(source, "    tracer = ROOT/'tools/sandbox_first_person_hardware_trace_tu15.cpp'",
                          f"    tracer = Path({str(tracer)!r})")
    source = replace_once(source, "    (directory/'input.bin').write_bytes(data)", '''
        for option in ('fault', 'mutation', 'before_repeat'):
            if option in c:
                limits[str(c['id'])][option] = c[option]
    (directory/'input.bin').write_bytes(data)''')
    source = replace_once(source, "        if 'unmapped_read_fault' in c:\n            row['observed_read_fault']",
                          "        if 'fault' in c:\n            row['observed_read_fault']")
    source = replace_once(source, "assert row['observed_read_fault']['instruction'] == c['unmapped_read_fault']['instruction']",
                          "assert row['observed_read_fault']['instruction'] == c['fault']['instruction']")
    module = types.ModuleType("ftol2_original_hardware")
    module.__file__ = str(script)
    exec(compile(source, str(script), "exec"), module.__dict__)
    return module.execute, sha(tracer)


def compare(binary, label, corpus, scratch, *, provider=False):
    rows, expected, _ = corpus

    def execute(cases, name):
        request = scratch / (label + "-" + name + ".json")
        request.write_text(json.dumps(cases, separators=(",", ":")))
        output = json.loads(subprocess.check_output([str(binary), label, str(request)], timeout=120))
        for row, (raw, literal) in zip(cases, output, strict=True):
            if raw != literal:
                raise ValueError(f"{label} callback variants differ in case {row['id']}")
        return [pair[0] for pair in output]

    if provider:
        result = {}
        for candidate, source in (("tracked", "tracked"), ("tracked", "tracked_explicit"), ("untracked", "untracked")):
            portable = execute([dict(row, ftol_policy=candidate) for row in rows], "native-" + source)
            old = execute([dict(row, ftol_policy="legacy_" + source) for row in rows], "reference-" + source)
            corrected = []
            for row, current, previous in zip(rows, portable, old, strict=True):
                if current == previous:
                    continue
                keys = [key for key in current if current[key] != previous[key]]
                if (keys != ["x87_status"] or row["exit_entry"] != 0x32cc1b or "fault" not in row or
                        previous["x87_status"] ^ current["x87_status"] != 0x20):
                    raise ValueError(f"Original provider {source} case {row['id']:x} differs in {keys}")
                corrected.append(dict(case=row["id"], previous_status=previous["x87_status"],
                                      retired_status=current["x87_status"]))
            count = sum((a["x87_status"] ^ hw["exit"]["x87_status"]) & 0x200 != 0
                        for a, hw in zip(portable, expected, strict=True))
            assert len(corrected) == 1
            result[source] = dict(comparisons=2*len(rows), physical_c1_differences=count,
                                  intentionally_corrected_faults=corrected)
        return result

    observed = execute(rows, "physical")
    differences = {}
    for control, actual, original in zip(rows, observed, expected, strict=True):
        for key in ("gp", "eflags", "mxcsr", "x87_values", "x87_control_word", "x87_status", "xmm"):
            if actual[key] != original["exit"][key]:
                site = hex(original["exit_entry"])
                issue = dict(case=original["id"], site=site, value=control["entry_abi"]["x87_values"][0],
                             native=actual[key], physical=original["exit"][key])
                category = key if key != "x87_status" else f"{key}_xor_{actual[key]^original['exit'][key]:x}"
                total = differences.setdefault(category, dict(count=0, examples=[]))
                total["count"] += 1
                if len(total["examples"]) < 4:
                    total["examples"].append(issue)
        for key in ("instructions", "writes", "final_banks", "access_fault"):
            physical = original.get("observed_read_fault") if key == "access_fault" else original[key]
            if actual[key] != physical:
                site = hex(original["exit_entry"])
                total = differences.setdefault(key, dict(count=0, examples=[]))
                total["count"] += 1
                if len(total["examples"]) < 4:
                    native = actual[key]
                    if key != "access_fault":
                        native, physical = native[-4:], physical[-4:]
                    total["examples"].append(dict(case=original["id"], site=site, native=native, physical=physical))
    return dict(comparisons=2*len(rows), differences=differences)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report", type=Path, required=True)
    parser.add_argument("--compiler", action="append")
    parser.add_argument("--sanitizers", action="store_true")
    args = parser.parse_args()
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    report = dict(passed=False, scratch=str(scratch), retained_large_artifacts=[], results=[],
                  source_hashes={str(path.relative_to(ROOT)): sha(path) for path in (Path(__file__), DRIVER, HEADER)})
    try:
        test_cpp = scratch / "ftol2_driver.cpp"
        base = scratch / DRIVER.name
        base.write_bytes(DRIVER.read_bytes())
        assert sha(base) == report["source_hashes"][str(DRIVER.relative_to(ROOT))]
        report["generated_references"] = driver(test_cpp, base)
        execute, tracer_sha = hardware(scratch)
        with ThreadPoolExecutor(max_workers=2) as pool:
            pending = {label: pool.submit(reference, label, scratch / label, execute) for label in PROFILES}
            corpora = {label: result.result() for label, result in pending.items()}
        report["original"] = {label: dict(corpus[2], tracer_sha256=tracer_sha) for label, corpus in corpora.items()}
        for compiler in args.compiler or ["g++", "clang++"]:
            binary = scratch / ("crt-ftol2-" + Path(compiler).name)
            command = [compiler, "-std=c++20", "-O2", "-fno-fast-math", "-ffp-contract=off", "-frounding-math",
                       "-DHALO2_TEST_NATIVE_FORMATTER_FLUSH", *[f"-I{ROOT / directory}" for directory in ("include", "src", "tests")],
                       str(test_cpp), "-o", str(binary)]
            if args.sanitizers:
                command[1:1] = ["-fsanitize=address,undefined", "-fno-omit-frame-pointer", "-no-pie"]
            build = subprocess.run(command, capture_output=True, text=True, timeout=240)
            if build.returncode:
                raise ValueError(build.stderr[-8000:])
            physical = {label: compare(binary, label, corpus, scratch) for label, corpus in corpora.items()}
            report["results"].append(dict(compiler=compiler, command=command, physical=physical,
                 compatibility=compare(binary, "tu15", corpora["tu15"], scratch, provider=True)))
        report["current_checkout_drift"] = [path for path, pin in report["source_hashes"].items() if sha(ROOT / path) != pin]
        assert all(path == str(DRIVER.relative_to(ROOT)) for path in report["current_checkout_drift"])
        report["passed"] = all(not profile["differences"] for result in report["results"]
                               for profile in result["physical"].values())
    except Exception as error:
        report["error"] = repr(error)
        raise
    finally:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2) + "\n")
    return 0 if report["passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
