#!/usr/bin/env python3
"""Qualify the external TU1.5 CRC parents using a matching frozen World build."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import file_digest, sha256
import json
import os
from pathlib import Path
import random
import re
import shlex
import subprocess
import time

from generated_routine_ownership import function_bodies, literal_callbacks, masked
from native_crc32_initializer_replacements import install_external_parents, markers
from oracle_smg_firing_1_1 import ROOT, Xbe, _Code, _trace
from validate_native_arena_crc32_table import bank
from validate_native_crt_bounded_utf16 import hardware_with_input_controls, word
from validate_native_crt_descriptor_mode import PROFILES, fixture, sha


LIVE = "src/physics/physics_live_support_tu15_generated.cpp"
EFFECT = "src/rendering/effects/source_effect_particle_frame_tu15_generated.cpp"
WORLD = "src/physics/physics_live_world_tu15.cpp"
ARENA = "src/physics/physics_game_arena_runtime_generated.cpp"
MAP_WORLD = "src/runtime/source_map_world_support_tu15_generated.cpp"
DRIVER = "tests/native_tu15_crc32_external_world_tests.cpp"
HEADER = "src/physics/runtime/native_tu15_arena_crc32_update.hpp"
BINDER = "tools/native_crc32_initializer_replacements.py"
LEAF = "166a80"
RETURN = 0x63000000


def configured(scratch, mode, report, output):
    from audit_native_tu15_crc32_initializers import configure
    from collect_native_production_closure import prepare_peer_source
    from instrument_native_execution import instrument_translation
    from split_native_translation_unit import split

    sources = (LIVE, EFFECT)
    relevant = ("CMakeLists.txt", "cmake/NativeOperandSpecialization.cmake", "cmake/NativeTranslationUnits.cmake",
                "cmake/PhysicsLiveWorldTu15.cmake", "tools/specialize_native_operands.py",
                "tools/instrument_native_execution.py", "tools/native_frame_misc_replacements.py",
                "tools/native_virtual_alloc_wrapper_replacements.py",
                "src/rendering/renderer/native_tu15_virtual_alloc_observed.hpp",
                "tools/generated_routine_ownership.py", "tools/split_native_translation_unit.py", HEADER, BINDER, *sources)
    inputs = {path: sha(ROOT / path) for path in relevant}
    report.update(mode=mode, input_hashes=inputs, providers={})
    peer, _ = prepare_peer_source(ROOT / "build-perf-4k60/_seed/halo2_datachannel-src", scratch)
    build, cmake = configure(mode, scratch, output / f"activated-cmake-{mode}", peer)
    report["commands"].append(cmake)
    ninja = (build / "build.ninja").read_text().splitlines()
    compdb = {Path(row["file"]): row for row in json.loads((build / "compile_commands.json").read_text())}
    compiler_commands = []
    for source in sources:
        alias = Path("native-operands") / source.removeprefix("src/")
        command_at, = (index for index, line in enumerate(ninja) if line.startswith(f"build {alias} ") and
                       ": CUSTOM_COMMAND " in line)
        command = shlex.split(next(line.split(" = ", 1)[1] for line in ninja[command_at + 1:]
                                   if line.startswith("  COMMAND = ")))
        assert command[:3] == ["cd", str(build), "&&"]
        assert "--bind-tu15-crc32-external-parent" in command and Path(command[command.index("--output") + 1]) == build / alias
        report["commands"].append(command[3:])
        run(command[3:], build)
        alias = build / alias
        original = (ROOT / source).read_text()
        bound = alias.read_text()
        receipt = json.loads(alias.with_suffix(".operands.json").read_text())["native_tu15_crc32_external_parent_entries"][LEAF]
        assert receipt["literal_callbacks"] == (mode == "selected")
        assert f"run_required_tu15<{'true' if mode == 'selected' else 'false'}>" in bound
        assert "native_frame_misc_reference_166a80" not in bound
        accounted, accounting, _ = instrument_translation(bound, original, source, ROOT)
        row, = [row for row in accounting["functions"] if row["symbol"] == LEAF]
        assert not row["literal_sites"] and not row["dynamic_instruction_forwarders"]
        assert not any(item["symbol"].endswith(f"reference_{LEAF}") for item in accounting["functions"])
        accounted_input = scratch / alias.name
        accounted_input.write_text(accounted)
        if source == LIVE:
            directory = build / "native-translations" / alias.stem
            split_plan = split(accounted_input, directory, 32)
            entry, = (item for item in split_plan["entries"] if item["entry"] == f"run_{LEAF}")
            compiler_input = directory / f"body_{entry['chunk']:03d}.cpp"
            record = compdb[compiler_input]
        else:
            compiler_input = accounted_input
            record = compdb[alias]
        command = compile_args(record, compiler_input, scratch / f"configured-{alias.stem}.o")
        report["commands"].append(command)
        report["providers"][source] = dict(receipt=receipt, accounting=row,
            compiled_input_sha256=sha(compiler_input), compiler_alias_sha256=sha(alias),
            full_accounting_alias_sha256=sha(accounted_input), verified_preparation=accounting.get("verified_preparation"))
        compiler_commands.append((source, command))
    with ThreadPoolExecutor(max_workers=2) as pool:
        tasks = [(source, pool.submit(run, command, build)) for source, command in compiler_commands]
        for source, task in tasks:
            task.result()
            report["providers"][source]["compiled"] = True
    changed = [path for path, pin in inputs.items() if sha(ROOT / path) != pin]
    if changed:
        raise RuntimeError("Configured inputs changed during validation: " + ", ".join(changed))


def physical(scratch):
    image, pin, *_ = PROFILES["tu15"]
    assert sha(image) == pin
    code = _Code(Xbe(image), ".text")
    roots = {0x1f4700, 0x22c440, 0x166a80, 0x166ae0}
    assert [(code.at(pc).mnemonic, code.at(pc).operands[0].imm) for pc in (0x1f472f, 0x22c46f, 0x166a96)] == [
        ("call", 0x166a80), ("call", 0x166a80), ("call", 0x166ae0)]
    sites = {pc for root in roots for pc in _trace(code, root, roots).code}
    mapping = dict(address_map={}, entries={f"{pc:x}": pc for pc in roots}, instruction_map={f"{pc:x}": pc for pc in sites})
    rows = []
    for entry, published in ((0x1f4700, 0x52be6c), (0x22c440, 0x52d684)):
        for warm, interrupt in ((False, False), (True, False), (False, True)):
            case = fixture(PROFILES["tu15"], len(rows), 0, 0, True)
            case["entry"] = entry
            abi = case["entry_abi"]
            abi["x87_control_word"] = 0x027f
            abi["mxcsr"] = 0x1f80
            rng = random.Random(entry)
            sp = abi["gp"][4]
            case["initial_banks"] = [bank(sp - 80, rng.randbytes(80) + word(RETURN)),
                bank(0x4f2950, word(0x61b00000) + word(0x20)), bank(0x4f295c, word(0xc1feb872)),
                bank(published, word(0x8c60558a)), bank(0x61b00020, rng.randbytes(36)),
                bank(0x56e225, bytes([warm])), bank(0x56e258, rng.randbytes(1024))]
            case["interrupt"] = interrupt
            rows.append(case)
    execute, tracer = hardware_with_input_controls(scratch)
    complete = [row for row in rows if not row["interrupt"]]
    original = execute(dict(image="1.5", cases=complete), mapping, scratch / "complete")
    completed = {row["id"]: row for row in original["cases"]}
    interrupted = [row for row in rows if row["interrupt"]]
    for row in interrupted:
        authority = completed[row["id"] - 2]
        after, = [index + 1 for index, store in enumerate(authority["writes"])
                  if store["instruction"] == 0x166b09 and store["address"] == 0x56e258 + 4 * 7]
        row["observer_stop_after"] = after
        row["exit_entry"] = 0x166b0b
        row["before_repeat"] = 7
    stopped = execute(dict(image="1.5", cases=interrupted), mapping, scratch / "interrupted")
    results = {row["id"]: row for row in original["cases"] + stopped["cases"]}
    cases = []
    for row in rows:
        observed = results[row["id"]]
        count = sum(store["instruction"] == 0x166b09 for store in observed["writes"])
        row["expected_child_words"] = count
        assert count == (row["before_repeat"] + 1 if row.get("observer_stop_after") else
                         0 if row["initial_banks"][-2]["hex"] == "01" else 256)
        cases.append(dict(input=row, physical=observed))
    path = scratch / "world-crc-original.json"
    path.write_text(json.dumps(cases, separators=(",", ":")))
    return path, dict(image_sha256=pin, tracer_sha256=tracer, cases=len(cases), original_sites=len(sites),
                      hardware_steps=original["single_stepped_original_instructions"] + stopped["single_stepped_original_instructions"],
                      original_instruction_patches=original["original_instruction_patches"], case_input_sha256=sha(path))


def run(command, directory, timeout=420, *, env=None):
    result = subprocess.run(list(map(str, command)), cwd=directory, text=True, capture_output=True,
                            timeout=timeout, check=False, env=env)
    if result.returncode:
        raise RuntimeError(f"{shlex.join(list(map(str, command)))}\n{result.stdout[-2500:]}\n{result.stderr[-11000:]}")
    return result.stdout


def compile_args(record, source, output):
    tokens = shlex.split(record["command"])
    tokens[tokens.index("-o") + 1] = str(output)
    at = tokens.index("-c") + 1
    tokens[at] = str(source)
    return tokens


def snapshot(path, destination):
    pin = sha(path)
    # Copy only compiler inputs. The matching archive may be used directly
    # read-only while its coordinator guarantees the build remains alive.
    destination.parent.mkdir(parents=True, exist_ok=True)
    destination.write_bytes(path.read_bytes())
    assert sha(destination) == pin and sha(path) == pin
    return pin


def replacement(canonical, configured, directory, *, literal):
    original = canonical.read_text()
    stock = configured.read_text()
    candidate, registration = install_external_parents(original, stock, literal=literal)
    definitions = {owner.symbol: text for owner, text in function_bodies(candidate) if owner.symbol == LEAF}
    wrapper = definitions[LEAF]
    assert not any(literal_callbacks(masked(wrapper)))
    assert "native_frame_misc_reference_166a80" not in candidate
    output = directory / configured.name
    output.write_text(candidate)
    return output, wrapper, dict(canonical_sha256=sha(canonical), baseline_alias_sha256=sha(configured),
        candidate_alias_sha256=sha(output), receipt=registration[LEAF])


def compiled_body(stock, wrapper):
    name = f"run_{LEAF}"
    definitions = [(item, text) for item, text in function_bodies(stock) if item.function_name == name]
    (owner, body), = definitions
    # Preserve the baseline unit identity for the untouched archived objects.
    # Only the substituted function's retained-site counter changes here.
    counter = re.search(r'^static ::halo2::execution_accounting::Counter [^\n]+\n'
                        r'^::halo2::execution_accounting::Scope [^\n]+\n', body, re.M)
    if counter:
        assert counter[0].count(f'"{LEAF}",29u,') == 1
        prelude = counter[0].replace(f'"{LEAF}",29u,', f'"{LEAF}",0u,')
        wrapper = wrapper.replace("{\n", "{\n" + prelude, 1)
    if not body.startswith("static "):
        wrapper = wrapper.removeprefix("static ")
    return stock[:owner.start()] + wrapper + stock[owner.start() + len(body):], body


def archive_sha(path):
    with path.open("rb") as stream:
        return file_digest(stream, "sha256").hexdigest()


def qualifying_accounting(path):
    snapshot = json.loads(path.read_text())
    assert not any(snapshot[key] for key in ("omitted_records", "active_scopes", "registration_failures",
                                             "orphan_literal_events"))
    units, rows = snapshot["units"], snapshot["rows"]
    functions = [dict(zip(snapshot["row_fields"], row, strict=True)) for row in rows]
    result = {}
    for source, outer in ((LIVE, "1f4700"), (EFFECT, "22c440"), (MAP_WORLD, "166ae0")):
        related = [row for row in functions if units[row["unit"]][0] == source and
                   row["symbol"] in (LEAF, outer, f"native_frame_misc_reference_{LEAF}")]
        assert not any(row["symbol"].endswith(f"reference_{LEAF}") for row in related)
        if source == MAP_WORLD:
            child, = [row for row in related if row["symbol"] == outer]
            assert child["image"] == 1 and child["entries"] >= 4 and child["unwinds_without_body"] == 2
            assert not any(child[key] for key in ("literal_sites", "body_entries", "literal_statements"))
        else:
            updater, = [row for row in related if row["symbol"] == LEAF]
            assert updater["image"] == 1 and updater["entries"] >= 3 and updater["unwinds_without_body"] == 1
            assert not any(updater[key] for key in ("literal_sites", "body_entries", "literal_statements"))
            assert any(row["symbol"] == outer and row["image"] == 1 and row["entries"] >= 3 for row in related)
        result[source] = related
    return result


def choose_link(build):
    # The World test graph has the ordinary provider libraries without the
    # application's main object or renderer-specific linker wrapping.
    ninja = (build / "build.ninja").read_text()
    for name in ("physics_live_world_tu15_tests", "native_tu15_overlap_query_handoff_tests", "halo2_native"):
        match = re.search(rf"^build {name}: [^\n]+\n(?P<body>.*?)(?:\n\n|\Z)", ninja, re.M | re.S)
        if match:
            libraries = next((line.split(" = ", 1)[1] for line in match["body"].splitlines()
                              if line.startswith("  LINK_LIBRARIES = ")), "")
            if libraries:
                return name, shlex.split(libraries)
    raise ValueError("Frozen build lacks the current native World link rule")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", type=Path)
    parser.add_argument("--source", type=Path)
    parser.add_argument("--map", type=Path)
    parser.add_argument("--report", required=True, type=Path)
    parser.add_argument("--physical-only", action="store_true")
    parser.add_argument("--configured", choices=("raw", "selected"))
    parser.add_argument("--wait-seconds", type=int, default=0)
    args = parser.parse_args()
    if not args.physical_only and not args.configured and not all((args.build, args.source, args.map)):
        parser.error("Linked qualification requires the matching frozen --source, --build and prepared --map")
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    report = dict(passed=False, owned_scratch=str(scratch), retained_large_artifacts=[], commands=[])
    try:
        if args.configured:
            configured(scratch, args.configured, report, args.report.parent.resolve())
            report["passed"] = True
            return
        request, report["original"] = physical(scratch)
        if args.physical_only:
            report["passed"] = True
            return
        build, source, cache = (path.resolve(strict=True) for path in (args.build, args.source, args.map))
        config = (build / "CMakeCache.txt").read_text()
        source_path = re.search(r"^CMAKE_HOME_DIRECTORY:INTERNAL=(.+)$", config, re.M)
        assert source_path and Path(source_path[1]).resolve() == source
        accounted = bool(re.search(r"^HALO2_NATIVE_EXECUTION_ACCOUNTING:BOOL=ON$", config, re.M))
        report["frozen_source"] = str(source)
        report["frozen_build"] = str(build)
        report["map_sha256"] = archive_sha(cache)
        report["frozen_source_hashes"] = {name: sha(source / name) for name in (WORLD, LIVE, EFFECT, ARENA, MAP_WORLD)}
        report["candidate_inputs"] = {name: sha(ROOT / name) for name in (HEADER, BINDER, DRIVER)}
        compdb = json.loads((build / "compile_commands.json").read_text())
        units = build / "native-translations/physics_live_support_tu15_generated"
        manifest = json.loads((units / "manifest.json").read_text())
        owner, = [item for item in manifest["entries"] if item["entry"] == "run_166a80"]
        partition = units / f"body_{owner['chunk']:03d}.cpp"
        live_alias = build / "native-operands" / LIVE.removeprefix("src/")
        effect_alias = build / "native-operands" / EFFECT.removeprefix("src/")
        effect_file = effect_alias if effect_alias.is_file() else source / EFFECT
        effect_configured, = (Path(record["file"]) for record in compdb
                              if Path(record["file"]).name == effect_file.name)
        selected = bool(re.search(r"^HALO2_SPECIALIZE_NATIVE_OPERANDS:BOOL=ON$", config, re.M))
        _, live_wrapper, report["live_support"] = replacement(source / LIVE, live_alias, scratch, literal=selected)
        partition_input = Path(manifest["source"])
        assert partition_input.name == live_alias.name and partition_input.is_relative_to(build)
        assert manifest["source_sha256"] == sha(partition_input)
        report["live_support"]["frozen_partition_input_sha256"] = sha(partition_input)
        _, effect_wrapper, report["effect_particle_frame"] = replacement(source / EFFECT, effect_file, scratch, literal=selected)
        report["effect_particle_frame"]["frozen_compiled_input_sha256"] = sha(effect_configured)

        # Keep the frozen partition placement and every other emitted body
        # exactly where the matching archive compiled it. Only this one
        # definition moves to a separately linked candidate object.
        partition_copy = scratch / "live-partition" / partition.name
        common = partition_copy.parent / "common.hpp"
        report["frozen_partition_hashes"] = {str(partition): snapshot(partition, partition_copy),
                                             str(units / "common.hpp"): snapshot(units / "common.hpp", common)}
        partition_native, old = compiled_body(partition_copy.read_text(), live_wrapper)
        assert sha256((old[old.index("\n"):] + "\n").encode()).hexdigest() == owner["body_sha256"]
        include = '#include "physics/runtime/native_tu15_arena_crc32_update.hpp"\n'
        partition_copy.write_text(include + partition_native)
        report["live_support"]["linked_partition_sha256"] = sha(partition_copy)
        effect_native, _ = compiled_body(effect_configured.read_text(), effect_wrapper)
        if selected:
            begin, end, _, _ = markers(LEAF)
            assert effect_native.count(begin) == effect_native.count(end) == 1
            effect_native = effect_native[:effect_native.index(begin)] + effect_native[effect_native.index(end) + len(end):]
        effect_copy = scratch / "effect" / effect_configured.name
        effect_copy.parent.mkdir()
        effect_copy.write_text(include + effect_native)
        report["effect_particle_frame"]["linked_alias_sha256"] = sha(effect_copy)
        # Include lookup for both overridden units uses exactly this header.
        override = scratch / "include" / HEADER.removeprefix("src/")
        snapshot(ROOT / HEADER, override)
        records = {Path(record["file"]): record for record in compdb}
        jobs = []
        for old_input, new in ((partition, partition_copy), (effect_configured, effect_copy)):
            key = old_input
            if key not in records:
                key, = [path for path in records if path.resolve() == key.resolve()]
            output = scratch / ("external-" + new.stem + ".o")
            command = compile_args(records[key], new, output)
            command[1:1] = [f"-I{scratch / 'include'}"]
            jobs.append((command, output))
        compiler = jobs[0][0][0]
        driver_object = scratch / "crc-world-test.o"
        fixture_cmd = [compiler, "-std=c++20", "-O1", "-pthread", "-fno-fast-math", "-ffp-contract=off",
                       "-frounding-math", f"-I{source / 'src'}", f"-I{source / 'include'}", "-c", ROOT / DRIVER,
                       "-o", driver_object]
        report["commands"].extend([list(map(str, command)) for command, _ in jobs] + [list(map(str, fixture_cmd))])
        with ThreadPoolExecutor(max_workers=3) as pool:
            tasks = [pool.submit(run, command, build) for command, _ in jobs]
            tasks.append(pool.submit(run, fixture_cmd, build))
            for task in tasks:
                task.result()
        report["object_hashes"] = {output.name: sha(output) for _, output in jobs}
        target, libraries = choose_link(build)
        report["link_rule"] = target
        required_libraries = [build / name for name in libraries if not name.startswith("-")]
        deadline = time.monotonic() + args.wait_seconds
        while missing := [path for path in required_libraries if not path.is_file()]:
            if time.monotonic() >= deadline:
                raise FileNotFoundError(f"The matching frozen engine link graph is missing {missing[:10]}")
            time.sleep(5)
        interesting = tuple(build / name for name in ("libhalo2_systems.a", "libhalo2_physics_world_runtime.a"))
        report["linked_world_archive_hashes"] = {path.name: archive_sha(path) for path in interesting}
        executable = scratch / "native-crc-world"
        link = [compiler, "-pthread", *(output for _, output in jobs), driver_object, "-o", executable, *libraries]
        report["commands"].append(list(map(str, link)))
        run(link, build)
        runtime_accounting = scratch / "runtime-accounting.json"
        output = run([executable, cache, request], build, timeout=120,
                     env=dict(os.environ, HALO2_NATIVE_EXECUTION_REPORT=str(runtime_accounting)))
        outputs = [line for line in output.splitlines()
                   if line not in ("Shutdown handler: initialize.", "Shutdown handler: cleanup.")]
        report["world"] = json.loads("\n".join(outputs))
        if accounted:
            report["runtime_accounting"] = qualifying_accounting(runtime_accounting)
        assert report["linked_world_archive_hashes"] == {path.name: archive_sha(path) for path in interesting}
        assert all(sha(source / path) == pin for path, pin in report["frozen_source_hashes"].items())
        assert all(sha(ROOT / path) == pin for path, pin in report["candidate_inputs"].items())
        report["passed"] = True
    except Exception as error:
        report["error"] = str(error) or type(error).__name__
        raise
    finally:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2, sort_keys=True) + "\n")


if __name__ == "__main__":
    main()
