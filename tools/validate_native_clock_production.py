#!/usr/bin/env python3
"""Qualify the fixed TU1.5 and MapPack11 production clock entries."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
import re
import subprocess
import sys

from native_model_marker_lookup_replacements import function
from oracle_smg_firing_1_1 import ROOT, Xbe, _Code
from validate_native_crt_bounded_utf16 import hardware_with_input_controls, replace_once, word
from validate_native_crt_descriptor_mode import PROFILES, fixture, sha
from validate_native_crt_formatter_output import DRIVER


TU_CLOCK, TU_POINTER = 0x33b590, 0x41b774
MAP_CLOCK, MAP_POINTER = 0x337a40, 0x417cd4
RETURN, FIRST, SECOND, GUARD = 0x63000000, 0x61600200, 0x61600400, 0x61501000
PROVIDERS = (
    ("combat", "gameplay/units/source_combat_action_tu15_generated.cpp", "source_run_combat_action_tu15", "combat-native-entries", TU_CLOCK),
    ("support", "physics/physics_live_support_tu15_generated.cpp", "source_run_physics_live_support_tu15", "live-support-native-entries", TU_CLOCK),
    ("fixed", "gameplay/units/death_startup_runtime_generated.cpp", "source_run_death_startup_bodies_1_1", "crt-allocation", MAP_CLOCK),
)
MAP_CALLERS = ((0x1274b0, 0x1274bc, 0x1274c9), (0x12f420, 0x12f4ca, 0x12f4d5),
               (0x12f420, 0x12f4d7, 0x12f4e6), (0x1479b0, 0x147a03, 0x147a12),
               (0x147a20, 0x147a35, 0x147a40))


def original(scratch, label, execute):
    profile = PROFILES[label]
    path, pin = profile[:2]
    image = Xbe(path)
    entry, pointer = (MAP_CLOCK, MAP_POINTER) if label == "mappack11" else (TU_CLOCK, TU_POINTER)
    sites = (entry, entry + 5, entry + 7)
    code = _Code(image, ".text")
    listing = b"\xa1" + word(pointer) + b"\x8b\x00\xc3"
    text = image.section(".text")
    assert image.section_bytes(text).count(listing) == 1 and image.read(entry, 8) == listing and sha(path) == pin
    assert image.read(pointer, 4) == word(0x8000009c)
    assert [code.at(pc).mnemonic for pc in sites] == ["mov", "mov", "ret"]
    mapping = dict(address_map={}, entries={f"{entry:x}": entry}, instruction_map={f"{site:x}": site for site in sites})
    rows = []

    def request(value, *, cell=FIRST, stop=RETURN, fault=None, change=None, unreadable_import=False):
        row = fixture(profile, len(rows), 0, 0, True)
        abi = row["entry_abi"]
        options = {}
        sp = abi["gp"][4]
        cells = [(FIRST - 4, word(0) + word(value) + word(0)), (SECOND, word(0xa9f51234)), (GUARD - 4, word(value))]
        if cell == FIRST + 4:
            cells[0] = (FIRST, word(0) + word(value) + word(0))
        # The import's image page is necessarily mapped in the original
        # harness. Fail the native adapter before the MOV at a prefix instead.
        if unreadable_import:
            options["native_fault"] = dict(instruction=entry, address=pointer, width=4, write=False, instruction_retired=False)
        if fault:
            stop, address = fault
            options["fault"] = dict(instruction=stop, address=address, width=4, write=False)
            if stop == sites[-1]:
                abi["gp"][4] = GUARD
        if change:
            options["mutation"] = dict(site=change[0], gp=[], words=change[1])
        banks = [(sp - 16, bytes(16) + word(RETURN) + bytes(16)), (pointer, word(cell)), *cells]
        row.update(entry=entry, exit_entry=stop, initial_banks=[dict(address=at, hex=data.hex()) for at, data in banks], **options)
        rows.append(row)

    for value in (0, 1, 0x12345678, 0x7fffffff, 0x80000000, 0xffffffff):
        for cell in (FIRST, FIRST + 4, pointer, 0x61200800):
            request(value, cell=cell)
    request(0x123, change=(entry, [[pointer, SECOND]]))
    request(0x456, change=(entry + 5, [[pointer, SECOND], [FIRST, 0xffffffff]]))
    request(0x789, change=(entry + 7, [[FIRST, 0x87654321]]))
    for site in sites:
        request(0x123, stop=site)
    request(0x123, cell=GUARD, fault=(entry + 5, GUARD))
    request(0x456, fault=(entry + 7, GUARD))
    request(0x789, stop=entry, unreadable_import=True)
    expected = execute(dict(image="1.1" if label == "mappack11" else "1.5", cases=rows), mapping, scratch / label)
    return rows, expected["cases"], dict(entry=hex(entry), import_cell=hex(pointer), instruction_hex=listing.hex(),
                                         original_xbe_sha256=pin, original_instructions=expected["single_stepped_original_instructions"],
                                         original_instruction_patches=[])


def map_callers(scratch, execute):
    """Replay each exact fixed-world clock call with its consumed return."""
    profile = PROFILES["mappack11"]
    path, pin = profile[:2]
    assert sha(path) == pin
    code = _Code(Xbe(path), ".text")
    sites = {MAP_CLOCK, MAP_CLOCK + 5, MAP_CLOCK + 7}
    requests = []
    for caller, site, stop in MAP_CALLERS:
        call = code.at(site)
        assert call.mnemonic == "call" and int(call.op_str, 16) == MAP_CLOCK
        current = site
        while current < stop:
            sites.add(current)
            current += code.at(current).size
        assert current == stop
        for value in (0, 0x7fffffff, 0xffffffff):
            row = fixture(profile, len(requests), 0, 0, True)
            sp = row["entry_abi"]["gp"][4]
            banks = [(sp - 16, bytes(16) + word(RETURN) + bytes(16)), (MAP_POINTER, word(FIRST)),
                     (FIRST, word(0x12345678)), (0x4edf18, word(0x87654321)),
                     (0x5662d8, word(123)), (0x4ee9d8, word(0xa9f51234))]
            row.update(entry=site, exit_entry=stop, native_entry=caller, caller_site=site,
                       mutation=dict(site=MAP_CLOCK+5, gp=[], words=[[FIRST, value]]),
                       initial_banks=[dict(address=at, hex=data.hex()) for at, data in banks])
            requests.append(row)
    mapping = dict(address_map={}, entries={}, instruction_map={f"{site:x}": site for site in sites})
    expected = execute(dict(image="1.1", cases=requests), mapping, scratch / "mappack-callers")
    for row in expected["cases"]:
        assert row["instructions"][:4] == [row["caller_site"], MAP_CLOCK, MAP_CLOCK + 5, MAP_CLOCK + 7]
    return requests, expected["cases"]


def public_slice(alias, public, entry, *, callers=False):
    preamble = re.search(r"^static void run_[0-9a-f]+\(\w+ &\);", alias, re.M)
    public_body = re.search(rf"^void {public}\(.*?^}}", alias, re.M | re.S)
    assert preamble is not None and public_body is not None
    clock = function(alias, f"run_{entry:x}")
    assert "native_millisecond_clock_detail::run_fixed_" in clock and "s.services.instruction" not in clock
    assert public_body[0].count(f"case 0x{entry:x}u:run_{entry:x}(s);break;") == 1
    entries = {entry}
    public_body_text = public_body[0]
    if callers:
        for caller, start, stop in MAP_CALLERS:
            retained = function(alias, f"run_{caller:x}")
            callback = r"^(?:L[0-9a-f]+: )?if\(s\.services\.instruction\)\{s\.services\.instruction\("
            begin = re.search(callback + rf"0x{start:x}u\);", retained, re.M)
            end = re.search(callback + rf"0x{stop:x}u\);", retained, re.M)
            assert begin is not None and end is not None
            name = f"run_clock_slice_{start:x}"
            clock += f"\nstatic void {name}(State &s) {{\n" + retained[begin.start():end.start()]
            clock += (f"    if (s.services.instruction) s.services.instruction(0x{stop:x}u);\n"
                      '    throw std::runtime_error("Clock caller observer did not stop at the declared continuation");\n}\n')
            # The normal public entry owns both resource-timer call sites.
            # Use each genuine original call PC as a scratch-only selector.
            original_case = f"case 0x{caller:x}u:run_{caller:x}(s);break;"
            assert public_body[0].count(original_case) == 1
            public_body_text = public_body_text.replace(original_case, f"case 0x{start:x}u:{name}(s);break;\n" + original_case, 1)
            entries.add(start)
    selected = re.sub(r"^case 0x([0-9a-f]+)u:.*\n", lambda m: m[0] if int(m[1],16) in entries else "", public_body_text, flags=re.M)
    state_name = "using AnimationSelectionState=State;\n" if entry == MAP_CLOCK else ""
    return alias[:preamble.start()] + clock + "\n" + state_name + "} // namespace\n" + selected + "\n} // namespace halo2\n"


def driver(target, selected, *, cursor):
    text = DRIVER.read_text()
    text = '#include "halo2/death_startup_runtime.hpp"\n' + text
    text = replace_once(text, "namespace {\nusing namespace frame_misc_harness;", '''namespace halo2 {
void source_run_death_startup_bodies_1_1(SourcePhysicsContactMemory&, std::uint32_t, SourceUnitAnimationRuntimeAbi&,
    SourcePhysicsFactoryFloatingPoint, const SourceUnitAnimationRuntimeServices&, const SourcePhysicsContactRecordObserver&);
void source_run_combat_action_tu15(SourcePhysicsContactMemory&, std::uint32_t, SourcePhysicsContactRuntimeAbi&,
    SourcePhysicsFactoryFloatingPoint, const SourcePhysicsContactRuntimeServices&, const SourcePhysicsContactRecordObserver&);
void source_run_physics_live_support_tu15(SourcePhysicsContactMemory&, std::uint32_t, SourcePhysicsContactRuntimeAbi&,
    SourcePhysicsFactoryFloatingPoint, const SourcePhysicsContactRuntimeServices&, const SourcePhysicsContactRecordObserver&);
}
namespace {
using namespace frame_misc_harness;''')
    text = replace_once(text, '    const auto fault = row.value("fault", Json{});',
                        '    const auto fault = row.value("native_fault", row.value("fault", Json{}));')
    if cursor:
        text = replace_once(text, '    const physics_step_detail::FpScope environment{*abi.floating_point};',
                            '    std::uint32_t cursor{};\n'
                            '    const physics_step_detail::FpScope environment{*abi.floating_point};')
        text = replace_once(text, '{"fatal_frame", fatal_frame}, {"access_fault", access_fault}};',
                            '{"fatal_frame", fatal_frame}, {"access_fault", access_fault}, {"cursor", cursor}};')
    text = replace_once(text, "        if (entry == pc(0x32d1cau))", selected + "\n        else if (entry == pc(0x32d1cau))")
    if selected == MAP_DRIVER:
        text += '''
namespace halo2 {
bool source_death_object_phases_owns_entry_1_1(std::uint32_t) { return false; }
void source_run_death_object_phases_1_1(SourcePhysicsContactMemory&, std::uint32_t, SourceUnitAnimationRuntimeAbi&,
    SourcePhysicsFactoryFloatingPoint, const SourceDeathWorldSchedulerServices&, const SourcePhysicsContactRecordObserver&) {
    throw std::runtime_error("Clock fixture reached an unrelated owner");
}
}
'''
    target.write_text(text)


def check_cases(binary, label, rows, originals, *, force):
    env = dict(os.environ)
    env.pop("HALO2_REFERENCE_MILLISECOND_CLOCK", None)
    if force:
        env["HALO2_REFERENCE_MILLISECOND_CLOCK"] = "1"
    observed = json.loads(subprocess.check_output([binary, label, rows], env=env, timeout=45))
    for (left, right), hardware in zip(observed, originals, strict=True):
        assert left == right
        for key in ("gp", "eflags", "x87_values", "x87_control_word", "x87_status", "xmm", "mxcsr"):
            assert left[key] == hardware["exit"][key], (hardware["id"], force, key, left[key], hardware["exit"][key])
        fault = hardware.get("native_fault") or hardware.get("observed_read_fault")
        assert left["access_fault"] == fault, (hardware["id"], left["access_fault"], fault)
        for key in ("instructions", "final_banks", "writes"):
            expected = hardware[key]
            if key == "instructions" and hardware.get("native_fault"):
                expected = [*expected, fault["instruction"]]
            assert left[key] == expected, (hardware["id"], force, key)
    return len(observed)


TU_DRIVER = '''        if (entry == 0x33b590u) {
            SourcePhysicsContactRuntimeServices clock_services;
            clock_services.instruction = services.instruction;
            constexpr std::array<std::uint32_t, 3> clock_sites{0x38846eu, 0x21f590u, 0x33b595u};
            bool trace = row.value("trace", false);
            if (row.value("cursor", false)) {
                clock_services.instruction = [&](std::uint32_t site) {
                    services.instruction(site);
                    cursor = site;
                };
                clock_services.instruction_cursor = {&cursor, &trace, nullptr, clock_sites,
                    std::this_thread::get_id(), &clock_services.instruction.target_type(), true, true};
            }
            // The two public providers use the same fixed ABI.
            auto& incoming = static_cast<SourcePhysicsContactRuntimeAbi&>(abi);
            try {
                halo2::clock_entry_for_test(memory, entry, incoming, *abi.floating_point, clock_services, observe);
            } catch (...) {
                state.load(abi);
                throw;
            }
            state.load(abi);
        }'''

MAP_DRIVER = '''        if (entry == 0x337a40u || row.contains("caller_site")) {
            SourceUnitAnimationRuntimeAbi selected{};
            static_cast<SourcePhysicsContactRuntimeAbi&>(selected) = abi;
            SourceDeathWorldSchedulerServices joined;
            joined.runtime.instruction = services.instruction;
            try {
                if (row.contains("caller_site"))
                    source_run_death_startup_bodies_1_1(memory, entry, selected, *abi.floating_point, joined.runtime, observe);
                else source_run_death_startup_1_1(memory, entry, selected, *abi.floating_point, joined, observe);
            } catch (...) {
                static_cast<SourcePhysicsContactRuntimeAbi&>(abi) = selected;
                state.load(abi);
                throw;
            }
            static_cast<SourcePhysicsContactRuntimeAbi&>(abi) = selected;
            state.load(abi);
        }'''


def verify(scratch, provider, literal, corpus, compiler, sanitizers, callers):
    name, relative, public, option, entry = provider
    canonical = ROOT / "src" / relative
    case = scratch / (name + ("-literal" if literal else "-raw"))
    case.mkdir()
    alias = case / "alias.cpp"
    command = [sys.executable, "-B", ROOT / "tools/specialize_native_operands.py", "--source", canonical,
               "--output", alias, "--bind-" + option]
    if not literal:
        command.append("--without-operand-specialization")

    def run(command):
        result = subprocess.run(list(map(str, command)), text=True, capture_output=True, timeout=720)
        if result.returncode:
            raise ValueError((result.stderr or result.stdout)[-13000:])

    run(command)
    key = {"combat": "native_combat_entries", "support": "native_live_support_entries", "fixed": "native_crt_allocation_entries"}[name]
    binding = json.loads(alias.with_suffix(".operands.json").read_text())[key][f"{entry:x}"]
    assert binding["observation_sites"] == 3
    from instrument_native_execution import instrument
    prepared = alias.read_text()
    _, details = instrument(prepared, canonical.read_text(), str(canonical.relative_to(ROOT)))
    owner, = [row for row in details["functions"] if row["symbol"] == f"{entry:x}"]
    assert not owner["literal_sites"] and not owner["dynamic_instruction_forwarders"]
    clock_path = "src/platform/native_tu15_millisecond_clock.hpp"
    clock_header = (ROOT / clock_path).read_text()
    _, clock_receipt = instrument(clock_header, clock_header, clock_path, embedded=True)
    clock, = [row for row in clock_receipt["functions"] if row["symbol"] == "run_admitted"]
    assert clock["literal_sites"] == 3 and clock["source_body_semantics"] == "native_service_observation_sites"
    generated, harness, binary = (case / file for file in ("clock.cpp", "driver.cpp", "clock"))
    generated.write_text(public_slice(prepared, public, entry, callers=bool(callers)))
    driver(harness, MAP_DRIVER if name == "fixed" else TU_DRIVER.replace("clock_entry_for_test", public), cursor=name != "fixed")
    compile = [compiler, "-std=c++20", "-O1", "-fno-fast-math", "-ffp-contract=off", "-frounding-math",
               "-DHALO2_TEST_NATIVE_FORMATTER_FLUSH", *[f"-I{ROOT / p}" for p in ("src", "include", "tests")], harness, generated]
    if sanitizers:
        compile[1:1] = ["-fsanitize=address,undefined", "-fno-omit-frame-pointer", "-no-pie"]
    if name == "fixed":
        compile.append(ROOT / "src/gameplay/units/death_startup_runtime.cpp")
    run([*compile, "-o", binary])
    rows, originals, original_receipt = corpus
    label = "mappack11" if name == "fixed" else "tu15"
    input_file = case / "input.json"
    input_file.write_text(json.dumps(rows + (callers[0] if callers else [])))
    if callers:
        originals += callers[1]
    results = {str(force): check_cases(binary, label, input_file, originals, force=force) for force in (False, True)}
    if name != "fixed":
        # Use the available clock cursor with all three external service IDs.
        # Default dispatch and specialized comparison can bypass the outer
        # user callbacks, while generic trace and raw comparison deliver all.
        input_file.write_text(json.dumps([dict(rows[0], cursor=True, trace=trace) for trace in (False, True)]))
        controls = {}
        for force in (False, True):
            env = dict(os.environ)
            env.pop("HALO2_REFERENCE_MILLISECOND_CLOCK", None)
            if force:
                env["HALO2_REFERENCE_MILLISECOND_CLOCK"] = "1"
            observations = json.loads(subprocess.check_output([binary, label, input_file], env=env, timeout=45))
            expected = [[entry + 5], [entry, entry + 5, entry + 7]]
            if force and not literal:
                expected[0] = expected[1]
            for (raw, duplicate), sites in zip(observations, expected, strict=True):
                assert raw == duplicate and raw["instructions"] == sites and raw["cursor"] == entry + 7
                assert raw["gp"] == originals[0]["exit"]["gp"] and raw["final_banks"] == originals[0]["final_banks"]
            controls[str(force)] = expected
        results["cursor_controls"] = controls
    return dict(provider=name, literal_operands=literal, source_sha256=sha(canonical),
                aliases=dict(specialized=sha(alias), accounted=details["output_sha256"]),
                results=results, original=original_receipt, binding=binding, accounted_owner=owner,
                retained_caller_comparisons_per_mode=len(callers[0]) if callers else 0)


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--report", type=Path, required=True)
    cli.add_argument("--compiler", default="clang++")
    cli.add_argument("--sanitizers", action="store_true")
    cli.add_argument("--provider", choices=("combat", "support", "fixed"), action="append")
    args = cli.parse_args()
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"])
    report = dict(passed=False, scratch_directory=str(scratch), retained_large_artifacts=[], results=[])
    try:
        execute, tracer = hardware_with_input_controls(scratch)
        source = [row for row in PROVIDERS if not args.provider or row[0] in args.provider]
        data = {label: original(scratch, label, execute) for label in ("tu15", "mappack11")}
        callers = map_callers(scratch, execute) if any(row[0] == "fixed" for row in source) else None
        with ThreadPoolExecutor(max_workers=2) as workers:
            checks = [workers.submit(verify, scratch, provider, literal,
                      data["mappack11" if provider[0] == "fixed" else "tu15"], args.compiler, args.sanitizers,
                      callers if provider[0] == "fixed" else None)
                      for provider in source for literal in ((False,) if provider[0] == "fixed" else (False, True))]
            for check in checks:
                result = check.result()
                report["results"].append(result)
                print(result["provider"], result["literal_operands"], result["results"], flush=True)
        report.update(passed=True, tracer_sha256=tracer, source_hashes={str(path.relative_to(ROOT)): sha(path) for path in (
            ROOT / "tools/native_frame_misc_replacements.py", ROOT / "tools/native_mappack11_crt_replacements.py",
            ROOT / "src/platform/native_tu15_millisecond_clock_entry.hpp", Path(__file__).resolve())})
    except Exception as error:
        report["error"] = str(error)
        raise
    finally:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2) + "\n")


if __name__ == "__main__":
    main()
