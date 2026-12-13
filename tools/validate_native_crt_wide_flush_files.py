#!/usr/bin/env python3
"""Exercise selected TU1.5 wide and byte flush providers through real arena files."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import shlex
import subprocess
import sys

from native_model_marker_lookup_replacements import function
from split_native_translation_unit import BODY, BODY_START, NATIVE_WRAPPER
from validate_native_crt_descriptor_mode import sha
from validate_native_profile_binding_wide_public import COMBAT, ROOT, SUPPORT, native_sources


DRIVER = "tests/native_tu15_crt_wide_flush_files_tests.cpp"
WORLD = "src/physics/runtime/physics_world_runtime_generated.cpp"
ARENA_DEPS = (
    "src/platform/source_process_heap_runtime_generated.cpp", "src/physics/native_tu15_lazy_heap.cpp",
    "src/physics/native_tu15_physical_allocation.cpp", "src/physics/native_tu15_physical_callbacks.cpp",
    "src/physics/native_tu15_memory_pressure.cpp", "src/physics/physics_game_arena_native.cpp",
    "src/physics/physics_game_arena_runtime_generated.cpp", "src/physics/physics_physical_storage_host.cpp",
    "src/platform/native_tu15_world_memory.cpp", "src/physics/physics_platform_call.cpp",
    "src/physics/physics_platform_locks.cpp", "src/platform/native_tu15_heap_data.cpp",
    "src/platform/source_process_heap_platform.cpp", "src/runtime/source_runtime_host_virtual_memory.cpp",
    "src/runtime/source_runtime_host_storage.cpp", "src/runtime/source_runtime_host_physical_memory.cpp",
    "src/runtime/source_runtime_memory.cpp", "src/campaign/ai/native_campaign_checkpoint_write_progress_tu15.cpp",
    "src/campaign/ai/native_campaign_checkpoint_write_request_tu15.cpp",
)
CRT_PUBLIC = ("330b6c", "33042c", "3326ea", "3300b3", "330ac1", "32d0b1", "32ca07", "2e0c80")
PINNED_LIVE_BODIES = {
    "330ac1": "write_descriptor", "330936": "write_unlocked_descriptor", "2dc21e": "write_file_handle",
    "32d0b1": "flush_character", "32ca07": "flush_buffer", "3326ea": "open_descriptor",
    "3300b3": "close_descriptor", "33042c": "initialize_descriptor_table",
}
CRT_CLOSURE = (*CRT_PUBLIC, *PINNED_LIVE_BODIES, "3305e4", "332274", "331900", "332383", "33160c",
               "33188e", "2dc131", "3335cd", "333da7", "2dc2f4", "331984", "331987", "332454", "33272f",
               "330032", "330127", "33012a", "33066e", "330628", "3306b7", "3306f8", "33078c", "33078f",
               "330798", "3307ba", "33088d", "330893", "33092d", "330b45", "330b48", "330bde", "330bf0",
               "330c87", "330c90", "2dbe2a",
               "2dc640", "32f1e5", "32f1ee", "32f1f7", "2dbc2e", "2dbc56", "2dbc84", "32ed91", "32ede0",
               "330179", "2dc124", "2dc378", "332a86", "33273f", "33274f", "332783", "332791")


def provider_slice(path, owner, factory_public, runtime_entries):
    text = path.read_text()
    first_declaration = re.search(r"^static void run_[0-9a-f]+\(WorldState &\);", text, re.M)
    preamble = text[:first_declaration.start()]
    # The production partition grammar also authenticates every complete body
    # in these aliases. Keep local dispatch for the selected closure.
    starts = list(BODY_START.finditer(text))
    bodies = {}
    for start, end in zip(starts, [*starts[1:], None]):
        stop = end.start() if end else len(text)
        match = BODY.match(text, start.start(), stop) or NATIVE_WRAPPER.match(text, start.start(), stop)
        if match:
            bodies[start[1].removeprefix("run_")] = match[0]
    entries = set(runtime_entries)
    pending = list(entries)
    while pending:
        entry = pending.pop()
        for child in set(re.findall(r"\brun_([0-9a-f]+)\b", bodies[entry])) - entries:
            entries.add(child)
            pending.append(child)

    dispatch = function(text, "dispatch")
    assert re.search(r"s.required\(site,target,tail\);(?:return;)?\s*}+$", dispatch)
    filtered = re.sub(r"(?:(?:if\([^{}]+?\)\{)|(?:case 0x[0-9a-f]+u:))run_([0-9a-f]+)\(s\);return;\}?",
                      lambda match: match[0] if match[1] in entries else "", dispatch)
    if owner == "source_run_combat_action_tu15":
        assert not re.search(r"\brun_(?:330ac1|331900|3305e4|332274)\(s\)", dispatch)
        assert "flush_wide_character" in bodies["330491"]
    else:
        for entry, implementation in PINNED_LIVE_BODIES.items():
            assert implementation + "<" in bodies[entry], entry
            assert f"run_{entry}(s);return;" in filtered, entry
    assert set(re.findall(r"\brun_([0-9a-f]+)\(s\)", filtered)) <= entries
    root = function(text, owner)
    assert all(root.count(f"case 0x{entry}u:run_{entry}(s);break;") == 1 for entry in factory_public)
    root = re.sub(r"^case 0x([0-9a-f]+)u:.*\n", lambda m: m[0] if m[1] in factory_public else "", root, flags=re.M)
    is_entry = owner.replace("source_run_", "source_") + "_owns_entry"
    ownership = function(text, is_entry)
    ownership = re.sub(r"case 0x([0-9a-f]+)u:", lambda m: m[0] if m[1] in factory_public else "", ownership)
    public_entries = sorted(factory_public)
    assert sorted(re.findall(r"case 0x([0-9a-f]+)u:", ownership)) == public_entries
    closures = {entry: bodies[entry] for entry in sorted(entries)}
    declarations = [f"static void run_{entry}(WorldState &);" for entry in closures]
    source = "\n".join((preamble, *declarations, filtered, *closures.values(), "} // namespace", root, ownership,
                        "} // namespace halo2\n"))
    return source, {entry: sha256(body.encode()).hexdigest() for entry, body in closures.items()}


def archive_dependencies(root):
    # Use the same existing link graph as the qualified cold-bank savefile
    # probe for ancillary non-CRT symbols. The exercised owners are compiled
    # individually from the frozen cohort and precede every archive.
    build = root / "build"
    graph = (build / "build.ninja").read_text()
    target = "native_tu15_overlap_query_handoff_tests"
    rule = graph.split(f"build {target}:", 1)[1].split("\n\n", 1)[0]
    libraries = shlex.split(next(line.split("=", 1)[1] for line in rule.splitlines() if line.startswith("  LINK_LIBRARIES =")))
    return build, libraries, sha256(graph.encode()).hexdigest()


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--report", type=Path, required=True)
    cli.add_argument("--compiler", default="g++")
    cli.add_argument("--mode", choices=("raw", "selected"), action="append")
    args = cli.parse_args()
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    report = {"passed": False, "owned_scratch": str(scratch), "retained_large_artifacts": [],
              "results": {}, "commands": []}

    def run(command, cwd=None):
        command = list(map(str, command))
        report["commands"].append(command)
        result = subprocess.run(command, cwd=cwd, capture_output=True, text=True, timeout=900)
        if result.returncode:
            raise RuntimeError(f"{Path(command[0]).name} failed ({result.returncode}): {result.stderr[-7500:]}")
        return result.stdout

    try:
        source, hashes = native_sources(ROOT, scratch, (DRIVER, COMBAT, SUPPORT, WORLD, *ARENA_DEPS))
        report["frozen_sha256"] = sha256(json.dumps(hashes, sort_keys=True).encode()).hexdigest()
        report["source_hashes"] = {key: hashes[key] for key in (DRIVER, COMBAT, SUPPORT, WORLD, *ARENA_DEPS,
                                  "src/physics/runtime/native_tu15_crt_wide_flush.hpp",
                                  "src/platform/native_crt_file_services.hpp", "tools/specialize_native_operands.py",
                                  "tools/native_frame_misc_replacements.py", "tools/validate_native_crt_wide_flush_files.py")}
        build, libraries, report["ancillary_archive_graph_sha256"] = archive_dependencies(ROOT)
        compiler = [args.compiler, "-std=c++20", "-O0", "-pthread", "-Wno-ignored-attributes", "-fno-fast-math",
                    "-ffp-contract=off", "-frounding-math", *[f"-I{source / folder}" for folder in ("src", "include")]]

        def prepare(relative, directory, options):
            path = directory / Path(relative).name
            run([sys.executable, "-B", source / "tools/specialize_native_operands.py", "--source", source / relative,
                 "--output", path, *options], source)
            return path

        def compile_unit(unit, directory):
            target = directory / (unit.stem + ".o")
            run([*compiler, "-c", unit, "-o", target])
            return target

        def compile_bootstrap():
            alias = prepare(WORLD, scratch, ["--bind-crt-allocation"])
            report["bootstrap_world_alias_sha256"] = sha(alias)
            return compile_unit(alias, scratch)

        def compile_owner(mode, relative, owner, stage, public, closures):
            directory = scratch / mode
            directory.mkdir(exist_ok=True)
            flags = [stage, "--without-operand-specialization"] if mode == "raw" else [stage]
            alias = prepare(relative, directory, flags)
            sliced, entries = provider_slice(alias, owner, public, closures)
            unit = directory / (owner + ".cpp")
            unit.write_text(sliced)
            object_file = compile_unit(unit, directory)
            return object_file, {"alias_sha256": sha(alias), "slice_sha256": sha(unit), "body_sha256": entries}

        modes = args.mode or ["raw", "selected"]
        with ThreadPoolExecutor(max_workers=5) as pool:
            bootstrap = pool.submit(compile_bootstrap)
            procedures = {mode: (pool.submit(compile_owner, mode, COMBAT, "source_run_combat_action_tu15",
                                             "--bind-combat-native-entries", ("330491",), ("330491",)),
                                 pool.submit(compile_owner, mode, SUPPORT, "source_run_physics_live_support_tu15",
                                             "--bind-live-support-native-entries", CRT_PUBLIC, CRT_CLOSURE)) for mode in modes}
            dependencies = [pool.submit(compile_unit, source / unit, scratch) for unit in (DRIVER, *ARENA_DEPS)]
            objects = [item.result() for item in dependencies]
            objects.append(bootstrap.result())
            for mode, (combat, live) in procedures.items():
                combat_object, combat_receipt = combat.result()
                live_object, live_receipt = live.result()
                binary = scratch / mode / "wide-flush-files"
                run([args.compiler, "-pthread", *objects, combat_object, live_object, "-o", binary, *libraries], build)
                # Each mode runs on its own real files. The owning test runner
                # removes both file pairs, all emitted sources and all objects.
                env = os.environ | {"HALO2_TEST_SCRATCH": str(scratch / mode)}
                result = subprocess.run([binary], text=True, capture_output=True, env=env, timeout=30)
                report["results"][mode] = {"passed": result.returncode == 0, "stdout": result.stdout,
                                           "stderr": result.stderr, "combat_action": combat_receipt,
                                           "live_support": live_receipt}
                if result.returncode:
                    raise RuntimeError(result.stderr[-6000:])
        assert all(sha(source / path) == digest for path, digest in hashes.items())
        report["passed"] = True
    except Exception as error:
        report["error"] = repr(error)
        raise
    finally:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2) + "\n")


if __name__ == "__main__":
    main()
