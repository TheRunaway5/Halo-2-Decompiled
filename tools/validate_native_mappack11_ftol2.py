#!/usr/bin/env python3
"""Check MapPack11 native _ftol2 through the fixed provider and its retained callers."""

import argparse
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import sys

from native_model_marker_lookup_replacements import function
from oracle_smg_firing_1_1 import ROOT, Xbe, _Code, _trace
from validate_native_crt_bounded_utf16 import replace_once, word
from validate_native_crt_descriptor_mode import PROFILES, fixture, sha
from validate_native_crt_formatter_output import DRIVER
from validate_native_crt_ftol2 import hardware, reference


STARTUP = "src/gameplay/units/death_startup_runtime_generated.cpp"
PHASES = "src/gameplay/units/death_object_phases_generated.cpp"
ENTRY, RETURN = 0x32909c, 0x63000000
FST, FISTP, FILD = 0x3290a7, 0x3290ab, 0x3290af
FIRST_CALL, SECOND_CALL = 0xc77ba, 0xc77cf
INTERNAL, PHASE_ONE, PHASE_TWO = 0x1045e0, 0xc7420, 0x1021d0
PHASE_SLICES = ((PHASE_ONE, 0xc77b0, 0xc77e0), (PHASE_TWO, 0x103625, 0x10363e))
CRT_PIN = "a368674f9f60102d545922bd6eeb061ba1ecc0e926884a2569f65fc7b25e483b"
FP_COMPATIBILITY = 0x200


def selected_sites(code, begin, end):
    sites = set()
    while begin < end:
        sites.add(begin)
        begin += code.at(begin).size
    assert begin == end
    return sites


def original_callers(scratch, execute):
    profile = PROFILES["mappack11"]
    path, pin = profile[:2]
    assert sha(path) == pin
    image = Xbe(path)
    code = _Code(image, ".text")
    assert image.read(0x4650a8, 4) == struct.pack("<f", 255.0)
    starts = {ENTRY, INTERNAL, 0x1060d0, 0x10a350, 0xb8250}
    sites = set(_trace(code, ENTRY, starts).code) | set(_trace(code, INTERNAL, starts).code)
    for _, begin, end in PHASE_SLICES:
        sites.update(selected_sites(code, begin, end))
    mapping = dict(address_map={}, entries={}, instruction_map={f"{site:x}": site for site in sites})

    scalar = lambda value: struct.pack("<f", value)
    rows = []
    table, data, cell, tag_index, tag = 0x61b00000, 0x61b01000, 0x61b02000, 0x61b03000, 0x61b04000
    for index, value in enumerate((0.0, -1.5, 0.5, -16777217.0, 33554432.0, 0.125, -0.25, 1e20)):
        for caller, start, end in ((INTERNAL, INTERNAL, RETURN), *PHASE_SLICES):
            row = fixture(profile, len(rows), 0, 0, True)
            row.update(entry=start, native_entry=caller, exit_entry=end,
                       expected_calls=[0x104629] if caller == INTERNAL else (
                           [FIRST_CALL, SECOND_CALL] if caller == PHASE_ONE else [0x103633]))
            abi = row["entry_abi"]
            abi["x87_control_word"] = (0x27f, 0x67f, 0xa7f, 0xe7f)[index % 4]
            abi["eflags"] &= ~0x400
            gp = abi["gp"]
            gp[3], gp[5] = cell, cell
            sp = gp[4]
            stack = bytearray([0x39]) * 320
            stack[192:208] = word(RETURN) + word(1) + word(0) + scalar(value)
            if caller == PHASE_ONE:
                stack[212:224] = scalar(value) + scalar(-value) + scalar(0.5)
            if caller == PHASE_TWO:
                stack[240:244] = scalar(value)
                stack[256:260] = scalar(0.625)
            obj = bytearray([0xa7]) * 0x300
            obj[:4] = word(0)
            banks = [(sp - 192, stack), (0x4650a8, image.read(0x4650a8, 4)), (cell, obj)]
            if caller == INTERNAL:
                banks.extend(((0x4e78d0, word(table)), (table + 0x44, word(data)),
                              (data + 0x14, word(cell)), (0x4eb114, word(tag_index)),
                              (tag_index + 8, word(tag)), (tag + 0x2c8, word(0))))
            row["initial_banks"] = [dict(address=addr, hex=contents.hex()) for addr, contents in banks]
            rows.append(row)
    oracle = execute(dict(image="1.1", cases=rows), mapping, scratch / "callers")
    for case in oracle["cases"]:
        assert [site for site in case["instructions"] if site in (0x104629, FIRST_CALL, SECOND_CALL, 0x103633)] == case["expected_calls"]
    return rows, oracle["cases"], dict(cases=len(rows), original_xbe_sha256=pin,
        original_instructions=oracle["single_stepped_original_instructions"], original_instruction_patches=[])


def native_slice(alias, target, entries, *, phase=False):
    preamble = re.search(r"^static void run_[0-9a-f]+\(State &\);", alias, re.M)
    assert preamble is not None
    selected = alias[:preamble.start()]
    if phase:
        dispatcher = function(alias, "dispatch")
        assert re.search(r"s\.required\(site,target,tail\);\s*}$", dispatcher)
        assert "target==0x32909cu" not in dispatcher
        selected += '''static void dispatch(State& s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (target != 0x32909cu) throw std::runtime_error("The fixed continuation reached an unrelated owner");
    s.required(site, target, tail);
}
'''
        for entry, start, end in PHASE_SLICES:
            original = function(alias, f"run_{entry:x}")
            observation = r"^(?:L[0-9a-f]+: )?if\(s\.services\.instruction\)\{s\.services\.instruction\("
            lo = re.search(observation + rf"0x{start:x}u\);", original, re.M)
            hi = re.search(observation + rf"0x{end:x}u\);", original, re.M)
            assert lo is not None and hi is not None
            selected += f"static void run_{entry:x}(State &s) {{\n" + original[lo.start():hi.start()]
            selected += f'''if(s.services.instruction)s.services.instruction(0x{end:x}u);
    throw std::runtime_error("An active test observer must capture the original continuation");
}}
'''
    else:
        selected += '''static void dispatch(State&, std::uint32_t, std::uint32_t, bool) {
    throw std::runtime_error("The fixed startup fixture reached an unrelated owner");
}
static void run_1060d0(State&) { throw std::runtime_error("The fixture took the inactive transfer branch"); }
static void run_10a350(State&) { throw std::runtime_error("The fixture took the inactive transfer branch"); }
'''
        for entry in (ENTRY, INTERNAL):
            selected += function(alias, f"run_{entry:x}") + "\n"
    selected += "using AnimationSelectionState=State;\n} // namespace\n"
    public_match = re.search(rf"^void {target}\(.*?^}}", alias, re.M | re.S)
    assert public_match is not None
    public = public_match[0]
    for entry in entries:
        assert public.count(f"case 0x{entry:x}u:run_{entry:x}(s);break;") == 1
    return selected + re.sub(r"^case 0x([0-9a-f]+)u:.*\n",
                             lambda m: m[0] if int(m[1], 16) in entries else "", public, flags=re.M) + "\n} // namespace halo2\n"


ADAPTER = '''
namespace halo2 {
bool source_damage_owns_entry_1_1(std::uint32_t) { return false; }
bool source_death_world_owns_entry_1_1(std::uint32_t) { return false; }
// The public DeathObjectPhases and DeathStartup routers stay linked. Their
// unused branches have a failing body so the fixture cannot fake a result.
void source_run_damage_1_1(SourcePhysicsContactMemory&, std::uint32_t, SourceUnitAnimationRuntimeAbi&,
    SourcePhysicsFactoryFloatingPoint, const SourceUnitAnimationRuntimeServices&, const SourcePhysicsContactRecordObserver&) {
    throw std::runtime_error("Unexpected damage owner");
}
void source_run_death_world_scheduler_1_1(SourcePhysicsContactMemory&, std::uint32_t, SourceUnitAnimationRuntimeAbi&,
    SourcePhysicsFactoryFloatingPoint, const SourceDeathWorldSchedulerServices&, const SourcePhysicsContactRecordObserver&) {
    throw std::runtime_error("Unexpected world scheduler owner");
}
#define HALO2_UNREACHED(name) \\
void name(SourcePhysicsContactMemory&, std::uint32_t, SourceUnitAnimationRuntimeAbi&, \\
    SourcePhysicsFactoryFloatingPoint, const SourceUnitAnimationRuntimeServices&, const SourcePhysicsContactRecordObserver&) { \\
    throw std::runtime_error("Unexpected fixed world owner"); \\
}
HALO2_UNREACHED(source_run_unit_object_runtime_1_1)
HALO2_UNREACHED(source_run_biped_postphysics_phase_1_1)
HALO2_UNREACHED(source_run_segment_collision_1_1)
HALO2_UNREACHED(source_run_point_collision_runtime_1_1)
#undef HALO2_UNREACHED
}
'''


def driver(source):
    text = DRIVER.read_text()
    text = ('#include "halo2/death_startup_runtime.hpp"\n#include "halo2/death_object_phases.hpp"\n'
            '#include "halo2/detail/physics_scalar_memory.hpp"\n' + text)
    text = replace_once(text, 'struct FixtureMemory : frame_misc_harness::Memory {', '''
struct FixtureMemory : frame_misc_harness::Memory {
    mutable std::uint32_t active{};
    mutable Json split_reads = Json::array();
    std::uint32_t split_fault_address{};
    std::uint32_t store_fault_address{};''')
    text = replace_once(text, '    void read(std::uint32_t at, std::span<std::byte> out) const override {', '''
    void read(std::uint32_t at, std::span<std::byte> out) const override {
        if (active == 0x3290afu) {
            split_reads.push_back({at, out.size()});
            if (at == split_fault_address) throw AccessFault{at, static_cast<unsigned>(out.size()), false};
        }''')
    text = replace_once(text, '    void write(std::uint32_t at, std::span<const std::byte> in) override {', '''
    void write(std::uint32_t at, std::span<const std::byte> in) override {
        if (at && at == store_fault_address && (active == 0x3290a7u || active == 0x3290abu))
            throw AccessFault{at, static_cast<unsigned>(in.size()), true};''')
    text = replace_once(text, '    const auto mutation = row.value("mutation", Json{});', '''
    const auto mutation = row.value("mutation", Json{});
    memory.split_fault_address = row.value("split_fault_address", 0u);
    memory.store_fault_address = row.value("store_fault_address", 0u);''')
    text = replace_once(text, '        if (site == stop && fault.is_null() && repeats++ == stop_after_repeats) throw Interrupted{};', '''
        memory.active = site;
        if (site == stop && fault.is_null() && !memory.split_fault_address && !memory.store_fault_address &&
            !row.value("throw_after_store", false) && repeats++ == stop_after_repeats) throw Interrupted{};''')
    text = replace_once(text, '''{"before", encode(store.before)}, {"written", encode(store.written)}});
    };
    const physics_step_detail::FpScope''', '''{"before", encode(store.before)}, {"written", encode(store.written)}});
        if (row.value("throw_after_store", false) && store.instruction == stop) throw Interrupted{};
    };
    const physics_step_detail::FpScope''')
    text = replace_once(text, '        if (entry == pc(0x32d1cau))', '''
        if (row.contains("native_entry") || entry == 0x32909cu) {
            SourceUnitAnimationRuntimeAbi selected{};
            static_cast<SourcePhysicsContactRuntimeAbi&>(selected) = abi;
            SourceDeathWorldSchedulerServices joined;
            joined.runtime.instruction = services.instruction;
            joined.runtime.required_owner = [&](auto& bank, const auto& call, auto& incoming, const auto& observer) {
                const auto resume = physics_step_detail::r(bank, incoming.gp[4]);
                if (call.target != 0x32909cu || call.tail || resume != call.instruction + 5u || incoming.x87_depth == 0)
                    throw std::runtime_error("Bad authentic MapPack11 CRT call");
                SourceDeathWorldSchedulerServices crt_service;
                crt_service.runtime.instruction = services.instruction;
                source_run_death_startup_1_1(bank, call.target, incoming, *abi.floating_point, crt_service, observer);
            };
            const auto native_entry = row.value("native_entry", entry);
            try {
                if (native_entry == 0xc7420u || native_entry == 0x1021d0u)
                    source_run_death_object_phases_1_1(memory, native_entry, selected, *abi.floating_point, joined, observe);
                else
                    source_run_death_startup_1_1(memory, native_entry, selected, *abi.floating_point, joined, observe);
            } catch (...) {
                state.load(selected);
                throw;
            }
            state.load(selected);
        } else if (entry == pc(0x32d1cau))''')
    text = replace_once(text, '        if (instructions.empty() || instructions.back() != stop || error.width != memory.fault_width)',
                        '        const auto width = row.value("expected_fault_width", memory.fault_width);\n'
                        '        if (instructions.empty() || instructions.back() != stop || error.width != width)')
    text = replace_once(text, '    const auto exit = state.save();',
                        '    const auto exit = state.save();\n    memory.active = 0;')
    text = replace_once(text, '{"fatal_frame", fatal_frame}, {"access_fault", access_fault}};',
                        '{"fatal_frame", fatal_frame}, {"access_fault", access_fault}, {"split_reads", memory.split_reads}};')
    source.write_text(text + ADAPTER)


def access_faults(rows, count, execute, scratch):
    code = _Code(Xbe(PROFILES["mappack11"][0]), ".text")
    sites = _trace(code, ENTRY, {ENTRY}).code
    mapping = dict(address_map={}, entries={f"{ENTRY:x}": ENTRY},
                   instruction_map={f"{site:x}": site for site in sites})
    settings = ((3, FILD, "split_fault_address", 0x10, 4), (3, FILD, "split_fault_address", 0x14, 4),
                (6, FST, "store_fault_address", 0x18, 4), (2, FISTP, "store_fault_address", 0x10, 8))
    prefixes, probes = [], []
    for i, (index, site, option, offset, width) in enumerate(settings):
        fixture = dict(rows[index], id=count + i, exit_entry=site)
        stack = (fixture["entry_abi"]["gp"][4] - 4 - 0x20) & ~15
        prefixes.append(fixture)
        probes.append(dict(fixture, expected_fault_width=width, **{option: stack + offset}))
    oracle = execute(dict(image="1.1", cases=prefixes), mapping, scratch / "access-prefixes")
    return probes, oracle["cases"]


def compare(binary, direct, callers, faults, scratch):
    rows, expected = direct
    caller_rows, caller_expected = callers
    probes, prefixes = faults
    # An adapter fault leaves the frame in the captured original pre-access
    # state. FILD uses the historical low-then-high split access.
    requests = scratch / "rows.json"
    requests.write_text(json.dumps(rows + caller_rows + probes))
    pairs = json.loads(subprocess.check_output([str(binary), "mappack11", str(requests)], timeout=90))
    c1_differences = dict(provider=0, caller=0)
    compared_reads = 0
    for idx, ((raw, duplicate), physical) in enumerate(zip(pairs[:len(rows) + len(caller_rows)], expected + caller_expected, strict=True)):
        assert raw == duplicate
        for key in ("gp", "eflags", "x87_values", "x87_control_word", "xmm"):
            assert raw[key] == physical["exit"][key], (idx, key, raw[key], physical["exit"][key])
        if raw["mxcsr"] != physical["exit"]["mxcsr"]:
            raise ValueError(f"MapPack11 caller MXCSR differs on case {idx}")
        xor = raw["x87_status"] ^ physical["exit"]["x87_status"]
        assert xor in (0, FP_COMPATIBILITY), (idx, "x87_status", raw["x87_status"], physical["exit"]["x87_status"])
        c1_differences["provider" if idx < len(rows) else "caller"] += bool(xor)
        for key in ("instructions", "writes", "final_banks"):
            assert raw[key] == physical[key], (idx, key, raw[key][-3:], physical[key][-3:])
        if physical.get("observed_read_fault"):
            target = dict(physical["observed_read_fault"])
            if target["instruction"] == 0x3290af:
                target["width"] = 4
            assert raw["access_fault"] == target
        else:
            assert raw["access_fault"] is None
        split = raw["split_reads"]
        if 0x3290af in raw["instructions"] and raw["access_fault"] is None:
            assert len(split) % 2 == 0 and split
            assert all(w == 4 and size == 4 and second == first + 4 for
                       (first, w), (second, size) in zip(split[::2], split[1::2], strict=True))
            compared_reads += len(split) // 2
    for index, (probe, pair, prefix) in enumerate(zip(probes, pairs[-len(probes):], prefixes, strict=True)):
        raw, duplicate = pair
        assert raw == duplicate
        site = probe["exit_entry"]
        write = site != FILD
        address = probe["store_fault_address" if write else "split_fault_address"]
        if not write:
            reads = [[address - 4, 4], [address, 4]] if index == 1 else [[address, 4]]
            assert raw["split_reads"] == reads
        assert raw["access_fault"] == dict(instruction=site, address=address,
                                           width=probe["expected_fault_width"], write=write,
                                           instruction_retired=False)
        for key in ("gp", "eflags", "x87_values", "x87_control_word", "xmm", "mxcsr"):
            assert raw[key] == prefix["exit"][key], (index, key, raw[key], prefix["exit"][key])
        assert raw["x87_status"] ^ prefix["exit"]["x87_status"] in (0, FP_COMPATIBILITY)
        assert raw["instructions"] == [*prefix["instructions"], site]
        for key in ("writes", "final_banks"):
            assert raw[key] == prefix[key], (index, key, raw[key], prefix[key])
    return dict(provider_comparisons=len(rows), caller_comparisons=len(caller_rows),
                ordered_split_pairs=compared_reads, rejected_split_lanes=2, rejected_writes=2,
                c1_compatibility_differences=c1_differences)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report", type=Path, required=True)
    parser.add_argument("--compiler", default="clang++")
    parser.add_argument("--sanitizers", action="store_true")
    args = parser.parse_args()
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    report = dict(passed=False, scratch=str(scratch), retained_large_artifacts=[], commands=[])

    def invoke(command, timeout=180):
        command = list(map(str, command))
        report["commands"].append(command)
        check = subprocess.run(command, capture_output=True, text=True, timeout=timeout)
        if check.returncode:
            raise ValueError((check.stderr or check.stdout)[-12000:])
        return check.stdout

    try:
        execute, tracer = hardware(scratch)
        direct, expected, direct_receipt = reference("mappack11", scratch / "crt", execute)
        # Public provider callbacks cannot write the private register frame.
        # The direct-kernel check owns register-mutation and physical guard
        # probes. The public provider test supplies memory callbacks and
        # independently rejects each word of the historical split load.
        public = [(row, observed) for row, observed in zip(direct, expected, strict=True)
                  if not row.get("mutation", {}).get("gp")]
        direct, expected = zip(*public, strict=True)
        direct, expected = list(direct), list(expected)
        callers, caller_expected, caller_receipt = original_callers(scratch, execute)
        faults = access_faults(direct, len(direct) + len(callers), execute, scratch)
        report.update(original_crt=direct_receipt, original_callers=caller_receipt, tracer_sha256=tracer)
        preparer = ROOT / "tools/specialize_native_operands.py"
        fixed, phases = scratch / "fixed.cpp", scratch / "phases.cpp"
        invoke([sys.executable, "-B", preparer, "--source", ROOT / STARTUP, "--output", fixed,
                "--bind-crt-allocation", "--without-operand-specialization"])
        invoke([sys.executable, "-B", preparer, "--source", ROOT / PHASES, "--output", phases,
                "--bind-mappack-related-object", "--without-operand-specialization"])
        binding = json.loads(fixed.with_suffix(".operands.json").read_text())["native_crt_allocation_entries"]["32909c"]
        assert binding == dict(image="MapPack11", observation_sites=37, canonical_sha256=CRT_PIN)
        account, manifest = scratch / "instrumented.cpp", scratch / "manifest.json"
        accounted = invoke([sys.executable, "-B", ROOT / "tools/instrument_native_execution.py",
                            "--source", fixed, "--canonical", ROOT / STARTUP, "--output", account, "--manifest", manifest])
        account_body = function(account.read_text(), "run_32909c")
        assert "native_crt_ftol2::run" in account_body and "s.services.instruction" not in account_body
        rows = json.loads(manifest.read_text())["functions"]
        owner, = [row for row in rows if row["function_name"] == "run_32909c"]
        assert owner["literal_sites"] == 0 and owner["canonical_body_sha256"] == CRT_PIN, owner
        report.update(binding=binding, accounted=json.loads(accounted), fixed_alias_sha256=sha(fixed),
                      phased_alias_sha256=sha(phases), instrumented_alias_sha256=sha(account),
                      instrumented_owner=owner)
        flags = [args.compiler, "-std=c++20", "-O1", "-fno-fast-math", "-ffp-contract=off", "-frounding-math",
                 "-DHALO2_TEST_NATIVE_FORMATTER_FLUSH", *[f"-I{ROOT / p}" for p in ("src", "include", "tests")]]
        invoke([*flags, "-fsyntax-only", fixed], timeout=240)
        fixed_slice, phase_slice, test = (scratch / name for name in ("fixed-slice.cpp", "phases-slice.cpp", "driver.cpp"))
        fixed_slice.write_text(native_slice(fixed.read_text(), "source_run_death_startup_bodies_1_1", (ENTRY, INTERNAL)))
        phase_slice.write_text(native_slice(phases.read_text(), "source_run_death_object_phase_bodies_1_1",
                                            (PHASE_ONE, PHASE_TWO), phase=True))
        driver(test)
        binary = scratch / "map-ftol2"
        actual = flags.copy()
        if args.sanitizers:
            actual[1:1] = ["-fsanitize=address,undefined", "-fno-omit-frame-pointer", "-no-pie"]
        invoke([*actual, test, fixed_slice, phase_slice, ROOT / "src/gameplay/units/death_startup_runtime.cpp",
                ROOT / "src/gameplay/units/death_object_phases.cpp", "-o", binary], timeout=240)
        report["results"] = compare(binary, (direct, expected), (callers, caller_expected), faults, scratch)
        report["source_hashes"] = {name: sha(ROOT / name) for name in (STARTUP, PHASES,
            "src/physics/runtime/native_crt_ftol2.hpp", "tools/native_mappack11_crt_replacements.py",
            "cmake/NativeOperandSpecialization.cmake", "tools/specialize_native_operands.py",
            "tools/instrument_native_execution.py", "tools/validate_native_mappack11_ftol2.py",
            "src/gameplay/units/death_startup_runtime.cpp", "src/gameplay/units/death_object_phases.cpp",
            "src/gameplay/multiplayer/multiplayer_object_runtime.cpp", str(DRIVER.relative_to(ROOT)))}
        report["passed"] = True
    except Exception as error:
        report["error"] = repr(error)
        raise
    finally:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2) + "\n")


if __name__ == "__main__":
    main()
