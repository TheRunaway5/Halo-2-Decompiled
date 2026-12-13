#!/usr/bin/env python3
"""Qualify the folded Arena CRC table against both original i386 images."""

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

from oracle_smg_firing_1_1 import ROOT, Xbe, _Code, _trace
from validate_native_crt_bounded_utf16 import compare, hardware_with_input_controls, word
from validate_native_crt_descriptor_mode import PROFILES, fixture, sha


ENTRY = 0x165700
CALL = 0x1656B6
STORE = 0x165729
RETURN = 0x63000000
TABLE = 0x61700000
GUARD = 0x61801000
HEADER = ROOT / "src/physics/runtime/native_tu15_arena_crc32_table.hpp"
DRIVER = ROOT / "tests/native_arena_crc32_table_tests.cpp"
SOURCES = (
    ("src/physics/physics_game_arena_runtime_generated.cpp",
     "source_run_physics_game_arena_runtime", "3caea39fd19ea03225ba63ab718cd37b80112d5b292ac44f709880d732f4e576"),
    ("src/gameplay/units/death_startup_runtime_generated.cpp",
     "source_run_death_startup_bodies_1_1", "d91ef1de0408d06746cc76003ed3d9d321d8788e54e6e574a80726f2c14cc571"),
)
LISTINGS = {
    "tu15": (0x13e0, "51e9901c0d310ebe5eff0c2351390e0559a23871a4cde3b0105866a9f5c62b21"),
    "mappack11": (0, "9115601a5ef47fb493578c86b326b4f3199b3c0c10b7e6da9c0d2b446b18d1b5"),
}
PARENT = 0x1656A0
PARENT_INPUTS = {
    "tu15": (0x56e225, 0x56e258),
    "mappack11": (0x566305, 0x566338),
}


def bank(address, data):
    return dict(address=address, hex=data.hex())


def make_cases(label):
    delta, _ = LISTINGS[label]
    rows = []

    def add(destination=TABLE, *, stack=None, data=None, fault=None, mutation=None, observer=None):
        case = fixture(PROFILES[label], len(rows), 0, 0, True)
        case["entry"] = ENTRY + delta
        abi = case["entry_abi"]
        rng = random.Random(ENTRY + len(rows))
        sp = abi["gp"][4]
        abi["gp"][2] = destination
        if len(rows) & 1:
            abi["eflags"] |= 0x400
        banks = [bank(sp - 32, rng.randbytes(32) + word(RETURN) + rng.randbytes(12)),
                 bank(TABLE, rng.randbytes(0x1008))]
        if stack is not None:
            sp, first, last = stack
            abi["gp"][4] = sp
            banks[0] = bank(first, rng.randbytes(last - first))
            if first <= sp < last:
                raw = bytearray.fromhex(banks[0]["hex"])
                raw[sp - first:sp - first + 4] = word(RETURN)
                banks[0] = bank(first, raw)
        if data is not None:
            banks.append(bank(data[0], rng.randbytes(data[1])))
        if fault is not None:
            pc, address, write = fault
            case.update(exit_entry=pc + delta, fault=dict(instruction=pc + delta, address=address,
                                                           width=4, write=write))
        if mutation is not None:
            pc, repetition, registers = mutation
            case["mutation"] = dict(site=pc + delta, skip=repetition, gp=registers)
        if observer is not None:
            pc, repetition, count = observer
            case.update(exit_entry=pc + delta, before_repeat=repetition, observer_stop_after=count)
        case["initial_banks"] = banks
        rows.append(case)

    add()
    add(TABLE + 1)
    add(TABLE + 0x803)  # Cross a mapped page end during the table.
    add(TABLE + 0xbff)
    add(mutation=(0x165717, 3, [[0, 0x7191387c]]))
    add(mutation=(STORE, 1, [[0, 0x000005fa], [2, TABLE + 8]]))
    add(mutation=(0x165730, 2, [[7, 6]]))
    add(mutation=(0x165727, 0, [[6, 3]]))
    # Observer exceptions occur after a retired write. Stop the original
    # just before its next instruction, with the same memory and CPU state.
    add(observer=(0x165701, 0, 1))
    add(observer=(0x165702, 0, 2))
    add(observer=(0x16572b, 17, 20))
    add(0, fault=(STORE, 0, True))
    add(GUARD - 8, data=(GUARD - 16, 16), fault=(STORE, GUARD, True))
    add(GUARD - 5, data=(GUARD - 16, 16), fault=(STORE, GUARD, True))
    add(stack=(0x61901000, 0x61901000, 0x61901010), fault=(ENTRY, 0x61900ffc, True))
    add(stack=(0x61901004, 0x61901000, 0x61901010), fault=(ENTRY + 1, 0x61900ffc, True))
    add(mutation=(0x165732, 0, [[4, 0x61a00000]]), fault=(0x165732, 0x61a00000, False))
    add(mutation=(0x165734, 0, [[4, 0x61a00000]]), fault=(0x165734, 0x61a00000, False))
    return rows


def physical(label, scratch, execute, tracer_sha):
    path, pin, *_ = PROFILES[label]
    delta, listing_pin = LISTINGS[label]
    assert sha(path) == pin
    code = _Code(Xbe(path), ".text")
    entry = ENTRY + delta
    sites = sorted(_trace(code, entry, {entry}).code)
    listing = "".join(f"{pc:x} {code.at(pc).bytes.hex()} {code.at(pc).mnemonic} {code.at(pc).op_str}\n"
                      for pc in sites)
    assert len(sites) == 23 and sha256(listing.encode()).hexdigest() == listing_pin
    call = code.at(CALL + delta)
    assert call.mnemonic == "call" and call.operands[0].imm == entry and call.bytes.hex() == "e845000000"
    selected = dict(address_map={}, entries={f"{entry:x}": entry},
                    instruction_map={f"{pc:x}": pc for pc in sites})
    image = "1.5" if label == "tu15" else "1.1"
    rows = make_cases(label)
    baseline = execute(dict(image=image, cases=rows), selected, scratch / "returns")
    sites_covered = set(baseline["cases"][0]["instructions"])
    assert sites_covered == set(sites)
    prefixes = [dict(rows[0], id=len(rows) + n, exit_entry=pc) for n, pc in enumerate(sites)]
    interrupted = execute(dict(image=image, cases=prefixes), selected, scratch / "prefixes")
    request = scratch / "requests.json"
    request.write_text(json.dumps(rows + prefixes, separators=(",", ":")))
    return request, baseline["cases"] + interrupted["cases"], dict(
        entry=hex(entry), image_sha256=pin, listing_sha256=listing_pin, original_sites=len(sites),
        original_caller=hex(0x1656a0 + delta), original_call_site=hex(call.address),
        original_call_bytes=call.bytes.hex(), original_resume=hex(call.address + call.size),
        returns=sum(row["exit_entry"] == RETURN for row in rows),
        register_mutations=sum("mutation" in row for row in rows),
        observer_faults=sum("observer_stop_after" in row for row in rows),
        physical_faults=sum("fault" in row for row in rows), interrupted_prefixes=len(prefixes),
        hardware_steps=sum(r["single_stepped_original_instructions"] for r in (baseline, interrupted)),
        original_instruction_patches=baseline["original_instruction_patches"],
        original_backend=baseline["oracle_backend"], generated_tracer_sha256=tracer_sha)


def authenticate_providers():
    from generated_routine_ownership import function_bodies

    result = {}
    for name, public, body_pin in SOURCES:
        path = ROOT / name
        source = path.read_text()
        bodies = {function.symbol: body for function, body in function_bodies(source)
                  if function.symbol in ("1656a0", "165700")}
        assert bodies["1656a0"].count("run_165700(s);") == 1
        assert source.count("case 0x165700u:run_165700(s);break;") == 1
        assert source.count(f"void {public}(") == 1
        # Pins without any leading namespace, counter or generated path.
        assert sha256(bodies["165700"].encode()).hexdigest() == body_pin
        result[name] = dict(source_sha256=sha(path), canonical_body_sha256=body_pin,
                            public_entry=public, canonical_internal_caller="1656a0")
    return result


def physical_parent(label, scratch, execute, *, complete=False, linked=False):
    path, pin, *_ = PROFILES[label]
    delta, _ = LISTINGS[label]
    gate, table = PARENT_INPUTS[label]
    parent, leaf = PARENT + delta, ENTRY + delta
    assert sha(path) == pin
    code = _Code(Xbe(path), ".text")
    sites = {pc for owner in (parent, leaf) for pc in _trace(code, owner, {parent, leaf}).code}
    assert len(sites) == 52
    case_rows = []
    input_address, checksum = 0x61b00008, 0x61b00101
    for index, (count, ready, data) in enumerate((
        (0, 0, b""), (-1, 0, b""), (1, 0, b"\x80"), (9, 0, b"123456789"),
        (0, 1, b""), (1, 1, b"\xff"), (9, 0x83, bytes(range(9))),
        (22, 1, bytes(255 - value for value in range(22))),
    )):
        case = fixture(PROFILES[label], index, 0, 0, True)
        case["entry"] = parent
        regs = case["entry_abi"]["gp"]
        sp = regs[4]
        regs[0], regs[7] = (input_address if data else 0), count & 0xffffffff
        rng = random.Random(PARENT + index)
        case["initial_banks"] = [bank(sp - 32, rng.randbytes(32) + word(RETURN) + word(checksum)),
                                 bank(checksum, rng.randbytes(4)), bank(gate, bytes([ready])),
                                 bank(table, rng.randbytes(1024))]
        if data:
            case["initial_banks"].append(bank(input_address, data))
        case_rows.append(case)
    pairing = dict(address_map={}, entries={f"{pc:x}": pc for pc in (parent, leaf)},
                   instruction_map={f"{pc:x}": pc for pc in sites})
    image = "1.5" if label == "tu15" else "1.1"
    original = execute(dict(image=image, cases=case_rows), pairing, scratch / "original")
    for row, observed in zip(case_rows, original["cases"], strict=True):
        cold = row["initial_banks"][2]["hex"] == "00"
        assert observed["instructions"].count(leaf) == int(cold)
        crc_stores = [event for event in observed["writes"] if event["instruction"] == STORE + delta]
        assert [event["address"] for event in crc_stores] == ([table + 4 * n for n in range(256)] if cold else [])
    observed = original["cases"]
    fault_cases = 0
    prefix_cases = 0
    steps = original["single_stepped_original_instructions"]
    if complete:
        extra = []

        def add(template, at=None, *, registers=None, count=None, fault=None, observer=None,
                alias=None, mutation=None, before_repeat=0):
            row = json.loads(json.dumps(case_rows[template]))
            row["id"] = len(case_rows) + len(extra)
            if registers:
                for reg, value in registers:
                    row["entry_abi"]["gp"][reg] = value
            if count is not None:
                row["entry_abi"]["gp"][7] = count
            if at is not None:
                row.update(exit_entry=at + delta, before_repeat=before_repeat)
            if fault is not None:
                address, width, write = fault
                row["fault"] = dict(instruction=at + delta, address=address, width=width, write=write)
            if observer is not None:
                row["observer_stop_after"] = observer
            if alias is not None:
                # The pointer argument aliases existing seeded words rather
                # than adding a second overlapping fixture bank.
                stack_bank = row["initial_banks"][0]
                stack_bank["hex"] = stack_bank["hex"][:-8] + word(alias).hex()
            if mutation is not None:
                pc, repetition, replacements = mutation
                row["mutation"] = dict(site=pc + delta, skip=repetition, gp=replacements)
            extra.append(row)

        add(3, alias=table)
        add(3, alias=input_address)
        add(6, alias=table + 512)
        add(6, alias=input_address + 1)
        add(6, 0x1656d2, registers=[(0, 0)], fault=(0, 1, False))
        add(6, 0x1656c4, alias=0, fault=(0, 4, False))
        add(6, 0x1656a0, registers=[(4, 0x61a00004)], fault=(0x61a00000, 4, True))
        add(3, 0x1656a1, observer=1)
        add(3, 0x1656a6, observer=2)
        add(3, ENTRY, observer=3)
        add(3, 0x1656c2, observer=262)  # Parent pushes, CALL, 258 child stores, ready flag.
        add(6, 0x1656f0, observer=3)
        if not linked:
            add(3, mutation=(0x1656c9, 0, [(7, 1)]))
            add(3, mutation=(0x1656d2, 1, [(6, input_address + 8)]), count=2)
            add(6, mutation=(0x1656e7, 1, [(1, 0x4119a663)]))
            add(6, mutation=(0x1656ed, 0, [(5, table)]))
            add(6, 0x1656dc, fault=(0x61c00000, 4, False),
                mutation=(0x1656dc, 0, [(1, (0x61c00000 - table) // 4)]))
            add(6, 0x1656ed, fault=(0x61a00000, 4, True), mutation=(0x1656ed, 0, [(5, 0x61a00000)]))
        for pc in sorted(_trace(code, parent, {parent, leaf}).code):
            add(3, pc - delta)
            prefix_cases += 1
        authority = execute(dict(image=image, cases=extra), pairing, scratch / "expanded")
        fault_cases = sum("fault" in row for row in extra)
        observed += authority["cases"]
        case_rows += extra
        steps += authority["single_stepped_original_instructions"]
    return case_rows, observed, dict(cases=len(case_rows), cold_cases=4, warm_cases=4,
        alias_cases=4 if complete else 0, physical_faults=fault_cases, interrupted_prefixes=prefix_cases,
        image_sha256=pin, hardware_steps=steps,
        sites=len(sites), original_instruction_patches=original["original_instruction_patches"],
        actual_parent=hex(parent), actual_child=hex(leaf), actual_store_pc=hex(STORE + delta),
        canonical_observed_store_pc=hex(STORE))


def slice_public(alias, public, *, fixed=False, update=False):
    from generated_routine_ownership import function_bodies

    start = re.search(r"^static void run_[0-9a-f]+\(\w+ &\);", alias, re.M)
    entry = re.search(rf"^void {public}\(.*?^}}", alias, re.M | re.S)
    symbols = {"1656a0", "165700"}
    bodies = {function.symbol: body for function, body in function_bodies(alias) if function.symbol in symbols}
    assert start and entry and bodies.keys() == symbols
    assert "native_arena_crc32_table::run<" in bodies["165700"]
    if update:
        assert "native_arena_crc32_update::run<" in bodies["1656a0"]
        assert ">(s, run_165700);" in bodies["1656a0"]
    else:
        assert bodies["1656a0"].count("run_165700(s);") == 1
    assert all(entry[0].count(f"case 0x{symbol}u:run_{symbol}(s);break;") == 1 for symbol in symbols)
    retained = re.sub(r"^case 0x([0-9a-f]+)u:.*\n", lambda match: match[0] if match[1] in symbols else "",
                      entry[0], flags=re.M)
    state_alias = 'using AnimationSelectionState=State;\n' if fixed else ''
    return (alias[:start.start()] + bodies["165700"] + "\n" + bodies["1656a0"] + "\n" + state_alias +
            "} // namespace\n" + retained + "\n} // namespace halo2\n")


def create_alias(scratch, mode, source_name, public, fixed=False, update=False):
    unit = scratch / (public + "-alias.cpp")
    source = ROOT / source_name
    command = [sys.executable, str(ROOT / "tools/specialize_native_operands.py"),
               "--source", str(source), "--output", str(unit),
               "--bind-crt-allocation" if fixed else "--bind-arena-crc32-table"]
    if fixed or mode == "raw":
        command.append("--without-operand-specialization")
    emitted = subprocess.run(command, capture_output=True, text=True, timeout=100)
    if emitted.returncode:
        raise ValueError(emitted.stderr[-8000:])
    receipt = json.loads(emitted.stdout)
    receipt_key = "native_crt_allocation_entries" if fixed else "native_arena_crc32_entries"
    binding = receipt[receipt_key]["165700"]
    alias = unit.read_text()
    assert alias.count(f"native_arena_crc32_table::run<{'false' if fixed or mode == 'raw' else 'true'}>(s);") == 1
    alias_sha = sha(unit)
    slice_path = scratch / (public + "-public.cpp")
    slice_path.write_text(slice_public(alias, public, fixed=fixed, update=update))
    return slice_path, dict(generation_command=command, source_sha256=sha(source), alias_sha256=alias_sha,
                            binding=binding, update_binding=receipt[receipt_key].get("1656a0"),
                            linked_public_slice_sha256=sha(slice_path), fixed_reference_abi=fixed)


def compile_and_compare_linked(compiler, scratch, parent_cases, sanitizers, update):
    rows = []
    for mode in ("raw", "selected"):
        directory = scratch / mode
        directory.mkdir()
        prepared = [create_alias(directory, mode, name, public, fixed=index == 1, update=update)
                    for index, (name, public, _) in enumerate(SOURCES)]
        binary = directory / "arena-crc32-public"
        command = [compiler, "-std=c++20", "-O2", "-fno-fast-math", "-ffp-contract=off", "-frounding-math",
                   "-DHALO2_TEST_LINKED_ARENA_CRC32_TABLE", *[f"-I{ROOT / name}" for name in ("src", "include", "tests")],
                   str(DRIVER), *[str(path) for path, _ in prepared], "-o", str(binary)]
        if sanitizers:
            command[1:1] = ["-fsanitize=address,undefined", "-fno-omit-frame-pointer"]
        built = subprocess.run(command, capture_output=True, text=True, timeout=180)
        if built.returncode:
            raise ValueError(built.stderr[-8000:])
        results = {}
        for label, (case_rows, corpus, _) in parent_cases.items():
            shapes = [("arena", case_rows)]
            if label == "mappack11":
                shapes.append(("fixed_startup", [dict(case, fixed_startup=True) for case in case_rows]))
            for shape, requests in shapes:
                request = directory / f"{label}-{shape}.json"
                request.write_text(json.dumps(requests, separators=(",", ":")))
                result = compare(binary, label, request, corpus)
                result["comparisons"] = len(corpus)  # One real linked provider per invocation.
                results[f"{label}-{shape}"] = result
        rows.append(dict(mode=mode, compiler=compiler, command=command,
                         profiles=results, providers=[receipt for _, receipt in prepared]))
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report", required=True, type=Path)
    parser.add_argument("--compiler", action="append")
    parser.add_argument("--sanitizers", action="store_true")
    parser.add_argument("--linked", action="store_true")
    parser.add_argument("--update", action="store_true")
    args = parser.parse_args()
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    report = dict(passed=False, owned_scratch=str(scratch), retained_large_artifacts=[], results=[])
    paths = (HEADER, DRIVER, Path(__file__), ROOT / "src/physics/runtime/native_crt_stack_store.hpp",
             ROOT / "src/physics/runtime/native_tu15_crt_divide.hpp",
             ROOT / "src/rendering/renderer/native_tu15_crc32_table_init_systems.hpp",
             ROOT / "tools/validate_native_crt_bounded_utf16.py",
             ROOT / "tools/oracle_sandbox_first_person_hardware_tu15.py",
             ROOT / "tools/sandbox_first_person_hardware_trace_tu15.cpp")
    if args.linked:
        paths += tuple(ROOT / "tools" / name for name in (
            "specialize_native_operands.py", "native_frame_misc_replacements.py",
            "native_crt_allocation_replacements.py", "native_mappack11_crt_replacements.py",
            "generated_routine_ownership.py"))
    if args.update:
        paths += (HEADER.with_name("native_tu15_arena_crc32_update.hpp"),
                  ROOT / "src/rendering/renderer/native_tu15_crc32_update_systems.hpp")
    report["inputs"] = {str(path.relative_to(ROOT)): sha(path) for path in paths}
    try:
        report["providers"] = authenticate_providers()
        execute, tracer_sha = hardware_with_input_controls(scratch)
        with ThreadPoolExecutor(max_workers=2) as pool:
            if args.linked or args.update:
                pending = {label: pool.submit(physical_parent, label, scratch / label, execute,
                                              complete=args.update, linked=args.linked) for label in LISTINGS}
            else:
                pending = {label: pool.submit(physical, label, scratch / label, execute, tracer_sha) for label in LISTINGS}
            cases = {label: task.result() for label, task in pending.items()}
        report["original"] = {label: result[2] for label, result in cases.items()}
        if args.update and not args.linked:
            requests = {}
            for label, (case_rows, corpus, info) in cases.items():
                path = scratch / f"{label}-requests.json"
                path.write_text(json.dumps(case_rows, separators=(",", ":")))
                requests[label] = (path, corpus, info)
            cases = requests
        for compiler in args.compiler or ["g++", "clang++"]:
            if args.linked:
                linked_scratch = scratch / Path(compiler).name
                linked_scratch.mkdir()
                report["results"].extend(compile_and_compare_linked(compiler, linked_scratch, cases,
                                                                    args.sanitizers, args.update))
                continue
            binary = scratch / ("arena-crc32-" + Path(compiler).name)
            command = [compiler, "-std=c++20", "-O3", "-fno-fast-math", "-ffp-contract=off", "-frounding-math",
                       *[f"-I{ROOT / name}" for name in ("src", "include", "tests")], str(DRIVER), "-o", str(binary)]
            if args.sanitizers:
                command[1:1] = ["-fsanitize=address,undefined", "-fno-omit-frame-pointer"]
            built = subprocess.run(command, capture_output=True, text=True, timeout=220)
            if built.returncode:
                raise ValueError(built.stderr[-8000:])
            report["results"].append(dict(compiler=compiler, command=command, profiles={
                label: compare(binary, label, *result[:2]) for label, result in cases.items()}))
        assert report["providers"] == authenticate_providers()
        assert all(sha(ROOT / path) == expected for path, expected in report["inputs"].items())
        report["passed"] = True
    except Exception as error:
        report["error"] = str(error)
        raise
    finally:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2, sort_keys=True) + "\n")


if __name__ == "__main__":
    main()
