#!/usr/bin/env python3
"""Check bounded byte-copy and selected CRT providers in the CMake graph."""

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

from build_launcher_engine import freeze_source, source_hashes
from collect_native_production_closure import prepare_peer_source
from generated_routine_ownership import function_bodies, literal_callbacks, masked
from split_native_translation_unit import split
from validate_native_crt_bounded_string import LEGACY_PROVIDERS, PROVIDERS, ROOT, sha


LIVE = "physics/physics_live_support_tu15_generated.cpp"
WORLD = "physics/runtime/physics_world_runtime_generated.cpp"
SOURCES = {path: "32a4e0" for path in PROVIDERS} | {path: "326970" for path in LEGACY_PROVIDERS}
VIRTUAL_ALLOC_SOURCES = {
    path: "33b3ac" for path in PROVIDERS
    if Path(path).name not in {"source_recorded_animation_tu15_generated.cpp",
                              "source_level_handles_new_map_tu15_generated.cpp"}
} | {"gameplay/objects/source_sandbox_special_tu15_generated.cpp": "33b3ac"}
PARTITIONS = "native-translations/physics_live_support_tu15_generated"
REVERSE_SEARCH = "campaign/source_campaign_completion_tu15_generated.cpp"
SINGLE_BYTE_WIDEN = "gameplay/units/source_combat_action_tu15_generated.cpp"
AI_FRAME = "campaign/ai/source_ai_frame_tu15_generated.cpp"
AI_FRAME_PARTITIONS = "native-translations/source_ai_frame_tu15_generated"
QUICK_SORT = ("32b560", "native_crt_quick_sort_entries", 231, 231, "native_crt_quick_sort::run<",
              "native_crt_quick_sort.hpp")
SCOPED_LEAVES = {
    "virtual-alloc": (None, "33b3ac", "native_virtual_alloc_entries", 19, 19,
                     "native_virtual_alloc_wrapper_detail::run_observed<",
                     "rendering/renderer/native_tu15_virtual_alloc_observed.hpp"),
    "reverse-search": (REVERSE_SEARCH, "32c0a0", "native_reverse_byte_search_entries",
                       25, 23, "native_crt_reverse_byte_search::run<", "native_crt_reverse_byte_search.hpp"),
    "single-byte-widen": (SINGLE_BYTE_WIDEN, "330389", "native_combat_entries",
                          22, 22, "native_crt_single_byte_widen::convert<", "native_crt_single_byte_widen.hpp"),
    "short-sort": (SINGLE_BYTE_WIDEN, "32b4f0", "native_combat_entries",
                   50, 50, "native_crt_short_sort::run<", "native_crt_short_sort.hpp"),
    "bounded-wide-format": (SINGLE_BYTE_WIDEN, "32bff9", "native_combat_entries",
                            45, 45, "format_bounded_wide_buffer<", "native_tu15_crt_bounded_wide_formatter.hpp"),
    "multiply-low": ("gameplay/multiplayer/source_multiplayer_engines_tu15_generated.cpp",
                     "32acd0", "native_multiplayer_crt_entries", 19, 19, "multiply_low_64<",
                     "native_tu15_crt_multiply.hpp"),
    "signed-divide": ("gameplay/multiplayer/source_multiplayer_engines_tu15_generated.cpp",
                      "32ae70", "native_multiplayer_crt_entries", 70, 70, "quotient_signed_64<",
                      "native_tu15_crt_signed_divide.hpp"),
    "lock-cleanup": ("gameplay/units/death_startup_runtime_generated.cpp",
                     "32d045", "native_crt_allocation_entries", 16, 16, "release_dynamic_locks<",
                     "native_tu15_crt_lock_cleanup.hpp"),
    "initialization-lock-acquire": ("gameplay/units/death_startup_runtime_generated.cpp",
                                    "32a866", "native_crt_allocation_entries", 4, 4, "initialization_lock<",
                                    "native_tu15_crt_lock_cleanup.hpp"),
    "initialization-lock-release": ("gameplay/units/death_startup_runtime_generated.cpp",
                                    "32a86f", "native_crt_allocation_entries", 4, 4, "initialization_lock<",
                                    "native_tu15_crt_lock_cleanup.hpp"),
    "substring-search": ("gameplay/multiplayer/source_multiplayer_engines_tu15_generated.cpp",
                         "32b8c0", "native_multiplayer_crt_entries", 153, 153, "native_crt_substring_search::run<",
                         "native_crt_substring_search.hpp"),
    "variadic-format": ("gameplay/multiplayer/source_multiplayer_engines_tu15_generated.cpp",
                        "32a895", "native_multiplayer_crt_entries", 36, 36, "format_variadic_buffer<",
                        "native_tu15_crt_bounded_formatter.hpp"),
    "array-destruction": ("rendering/renderer/source_scene_device_constructor_tu15_generated.cpp",
                          "32ce01", "native_scene_crt_entries", 20, 20, "native_crt_array_destruction::destroy<",
                          "native_crt_array_destruction.hpp"),
    "remaining-array-destruction": (WORLD, "329233", "native_crt_allocation_entries", 14, 14,
                                     "native_crt_array_destruction::destroy_remaining<",
                                     "native_crt_array_destruction.hpp"),
    "vehicle-stack-probe": ("physics/vehicles/physics_vehicle_runtime_generated.cpp", "326af0",
                            "native_full_stack_probe_entries", 27, 27,
                            "native_stack_probe_detail::run_vehicle_probe<", "native_tu15_stack_probe_observed.hpp"),
    "array-construction": (WORLD, "3292f1", "native_crt_allocation_entries", 22, 22,
                           "native_crt_array_destruction::construct<", "native_crt_array_destruction.hpp"),
    "throwing-allocation": (WORLD, "32684b", "native_crt_allocation_entries", 16, 16,
                            "native_crt_allocation::allocate_or_throw<", "native_crt_allocate_or_throw.hpp"),
    "cache-language": ("assets/source_cache_startup_tu15_generated.cpp", "33a4a6", "native_cache_language_entries",
                       24, 24, "native_xbox_get_language_detail::run<", "assets/native_tu15_xbox_get_language.hpp"),
    "crc32-arena": ("physics/physics_game_arena_runtime_generated.cpp", "165700", "native_arena_crc32_entries",
                    23, 23, "native_arena_crc32_table::run<", "native_tu15_arena_crc32_table.hpp"),
    "crc32-startup": ("gameplay/units/death_startup_runtime_generated.cpp", "165700", "native_crt_allocation_entries",
                      23, 23, "native_arena_crc32_table::run<", "native_tu15_arena_crc32_table.hpp"),
    "crc32-update-arena": ("physics/physics_game_arena_runtime_generated.cpp", "1656a0", "native_arena_crc32_entries",
                          29, 29, "native_arena_crc32_update::run<", "native_tu15_arena_crc32_update.hpp"),
    "crc32-update-startup": ("gameplay/units/death_startup_runtime_generated.cpp", "1656a0", "native_crt_allocation_entries",
                            29, 29, "native_arena_crc32_update::run<", "native_tu15_arena_crc32_update.hpp"),
    "quick-sort-combat": (SINGLE_BYTE_WIDEN, *QUICK_SORT),
    "quick-sort-level": ("campaign/source_level_handles_new_map_tu15_generated.cpp", *QUICK_SORT),
    "quick-sort-ai": (AI_FRAME, *QUICK_SORT),
}
WIDE_CHILDREN = {
    "32bf34": (80, "put_wide_character<", "native_tu15_crt_put_wide_character.hpp"),
    "32da9e": (15, "native_tu15_crt_wide_output::emit_character<", "native_tu15_crt_wide_output.hpp"),
    "32dac3": (17, "native_tu15_crt_wide_output::emit_repeat<", "native_tu15_crt_wide_output.hpp"),
    "32dae8": (27, "native_tu15_crt_wide_output::emit_span<", "native_tu15_crt_wide_output.hpp"),
    "330491": (112, "flush_wide_character<", "native_tu15_crt_wide_flush.hpp"),
    "32db25": (603, "run_wide_formatter_parser<", "native_tu15_crt_wide_formatter_parser.hpp"),
}
INPUTS = (
    "CMakeLists.txt", "cmake/NativeOperandSpecialization.cmake", "cmake/NativeTranslationUnits.cmake",
    "cmake/PhysicsLiveWorldTu15.cmake", "cmake/PhysicsPoolStartup.cmake", "cmake/PhysicsWorldRuntime.cmake",
    "tools/specialize_native_operands.py", "tools/native_frame_misc_replacements.py",
    "tools/native_live_support_leaves_replacements.py", "tools/native_crt_allocation_replacements.py",
    "tools/native_object_lookup_production.py", "tools/native_crt_bounded_bytes_legacy_replacements.py",
    "tools/generated_routine_ownership.py", "tools/split_native_translation_unit.py",
    "src/physics/runtime/native_tu15_crt_bounded_string.hpp", "src/physics/runtime/native_crt_stack_store.hpp",
)


def run(command, timeout):
    process = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=timeout)
    if process.returncode:
        raise RuntimeError(f"{shlex.join(map(str, command))}\n{process.stdout[-9000:]}")
    return process.stdout


def bodies(source):
    translated = set()
    for signature, text in function_bodies(source):
        if re.fullmatch(r"[0-9a-f]+", signature.symbol) and any(literal_callbacks(masked(text))):
            translated.add(signature.symbol)
    return translated


def compile_input(entry, selected, compiler):
    path = Path(entry["file"])
    tokens = shlex.split(entry["command"])
    begin = next(i for i, token in enumerate(tokens) if Path(token).name in {"c++", "g++", "clang++"})
    tokens = tokens[begin:]
    output = tokens.index("-o")
    del tokens[output:output + 2]
    tokens.remove("-c")
    if compiler:
        tokens[0] = compiler
    # Use the actual CMake target flags and source. Syntax validation instantiates
    # the native wrappers while avoiding an unrelated full engine link.
    command = [*tokens, "-fsyntax-only"]
    result = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                            text=True, timeout=350, cwd=entry['directory'])
    if result.returncode:
        errors = [line for line in result.stdout.splitlines() if 'error:' in line]
        raise RuntimeError(f'{shlex.join(command)} exited with {result.returncode}:\n'
                           + ('\n'.join(errors[:20]) or result.stdout[-9000:]))
    return dict(compiler=command[0], command=command, source=str(path.relative_to(selected)),
                warnings=result.stdout[-4000:])


def validate_mode(mode, scratch, source, report_dir, peer, compiler, jobs, leaf, wide_children):
    report_dir = report_dir / ("cmake-" + mode)
    command = [sys.executable, "-B", str(source / "tools/run_tests.py"), "--build-worker", "--build-only",
               "--source", str(source),
               "--output", str(report_dir), "--target", "help", "--cmake-arg=-G", "--cmake-arg=Ninja",
               "--cmake-arg=-DCMAKE_EXPORT_COMPILE_COMMANDS=ON", f"--cmake-arg=-DPython3_EXECUTABLE={sys.executable}",
               "--cmake-arg=-DHALO2_STAGE_CUSTOM_ASSETS=OFF", "--cmake-arg=-DFETCHCONTENT_FULLY_DISCONNECTED=ON",
               f"--cmake-arg=-DFETCHCONTENT_SOURCE_DIR_HALO2_DATACHANNEL={peer}",
               "--cmake-arg=-DHALO2_SPECIALIZE_NATIVE_OPERANDS=" + ("ON" if mode == "selected" else "OFF")]
    run(command, timeout=480)
    selected = scratch / "build"
    compdb = json.loads((selected / "compile_commands.json").read_text())
    # Use the literal custom commands selected by CMake. Running Ninja on
    # only the aliases also traverses target-level order-only build edges.
    ninja = (selected / "build.ninja").read_text().splitlines()
    preparations = {}
    sources = VIRTUAL_ALLOC_SOURCES if leaf and leaf[0] is None else {leaf[0]: leaf[1]} if leaf else SOURCES
    for path in sources:
        target = "native-operands/" + path
        records = [i for i, line in enumerate(ninja) if line.startswith(f"build {target} ") and ": CUSTOM_COMMAND " in line]
        assert len(records) == 1, path
        first = records[0]
        settings = ninja[first + 1:]
        command_line = next(line.split(" = ", 1)[1] for line in settings if line.startswith("  COMMAND = "))
        tokens = shlex.split(command_line)
        assert tokens[:1] == ["cd"] and tokens[2] == "&&" and Path(tokens[1]) == selected, path
        assert Path(tokens[tokens.index("--output") + 1]) == selected / target, path
        preparations[path] = tokens[3:]
    with ThreadPoolExecutor(max_workers=jobs) as pool:
        requests = {path: pool.submit(run, prepare, 420) for path, prepare in preparations.items()}
        for request in requests.values():
            request.result()
    owner = None
    if LIVE in sources:
        manifest = split(selected / "native-operands" / LIVE, selected / PARTITIONS, 32)
        owner = next(row for row in manifest["entries"] if row["entry"] == "run_" + sources[LIVE])
    if AI_FRAME in sources:
        manifest = split(selected / "native-operands" / AI_FRAME, selected / AI_FRAME_PARTITIONS, 12)
        owner = next(row for row in manifest["entries"] if row["entry"] == "run_32b560")
    result = {}
    with ThreadPoolExecutor(max_workers=jobs) as pool:
        work = {}
        for path, entry in sources.items():
            raw = (source / "src" / path).read_text()
            alias = selected / "native-operands" / path
            text = alias.read_text()
            receipt = json.loads(alias.with_suffix(".operands.json").read_text())
            group = leaf[2] if leaf else {"32a4e0": "native_bounded_byte_entries"}.get(entry)
            proof = receipt[group or ("native_crt_allocation_entries" if path == WORLD else "native_bounded_bytes_entries")][entry]
            original = [body for sig, body in function_bodies(raw) if sig.symbol == entry]
            bound = [body for sig, body in function_bodies(text) if sig.symbol == entry]
            assert len(original) == len(bound) == 1, path
            before = sum(1 for _ in literal_callbacks(masked(original[0])))
            after = sum(1 for _ in literal_callbacks(masked(bound[0])))
            expected_sites, expected_observations, token = leaf[3:6] if leaf else (109, 109, "copy_bounded_bytes<")
            assert (before, after) == (expected_sites, 0) and token in bound[0], path
            assert proof["observation_sites"] == expected_observations, (path, proof)
            fixed_startup = path == "gameplay/units/death_startup_runtime_generated.cpp"
            uses_literal_callbacks = mode == "selected" and not fixed_startup and entry not in {"326970", "329233", "3292f1", "32684b"}
            assert proof.get("literal_callbacks", False) == uses_literal_callbacks, (path, proof)
            partition = {LIVE: PARTITIONS, AI_FRAME: AI_FRAME_PARTITIONS}.get(path)
            compiler_path = selected / partition / f"body_{owner['chunk']:03d}.cpp" if partition else alias
            matches = [item for item in compdb if Path(item["file"]) == compiler_path]
            assert matches, path
            body_census = bodies(text)
            assert entry not in body_census
            result[path] = dict(receipt=proof, original_sites=before, retained_sites=after,
                                other_translated_functions=len(body_census), canonical_sha256=sha(source / "src" / path),
                                compiler_input_sha256=sha(alias), compiled_path=str(compiler_path.relative_to(selected)),
                                cmake_preparation=preparations[path])
            work[path] = pool.submit(compile_input, matches[0], selected, compiler)
            if leaf:
                from instrument_native_execution import instrument
                _, accounting = instrument(text, raw, "src/" + path)
                row, = [item for item in accounting["functions"] if item["symbol"] == entry]
                assert row["literal_sites"] == 0 and not row["dynamic_instruction_forwarders"]
                result[path]["execution_accounting"] = row
                if entry == "33a4a6":
                    thunk = "2e101c"
                    before_thunk, = [code for sig,code in function_bodies(raw) if sig.symbol == thunk]
                    after_thunk, = [code for sig,code in function_bodies(text) if sig.symbol == thunk]
                    assert len(list(literal_callbacks(masked(before_thunk)))) == 1
                    assert not list(literal_callbacks(masked(after_thunk)))
                    assert "native_nv_setting_thunk_detail::run<" in after_thunk
                    thunk_row, = [item for item in accounting["functions"] if item["symbol"] == thunk]
                    assert thunk_row["literal_sites"] == 0 and not thunk_row["dynamic_instruction_forwarders"]
                    assert receipt[group][thunk]["observation_sites"] == 1
                    result[path]["import_thunk"] = dict(original_sites=1,retained_sites=0,
                        receipt=receipt[group][thunk],execution_accounting=thunk_row)
                if entry in {"32ce01", "3292f1"}:
                    cleanup, kernel = {"32ce01": ("32ce49", "finish"),
                                       "3292f1": ("32933b", "finish_construction")}[entry]
                    base, = [code for sig,code in function_bodies(raw) if sig.symbol == cleanup]
                    installed, = [code for sig,code in function_bodies(text) if sig.symbol == cleanup]
                    assert len(list(literal_callbacks(masked(base)))) == 8
                    assert not list(literal_callbacks(masked(installed)))
                    assert f"native_crt_array_destruction::{kernel}<" in installed
                    cleanup_row, = [item for item in accounting["functions"] if item["symbol"] == cleanup]
                    assert cleanup_row["literal_sites"] == 0 and not cleanup_row["dynamic_instruction_forwarders"]
                    cleanup_binding = receipt[group][cleanup]
                    assert cleanup_binding["observation_sites"] == 8
                    result[path]["cleanup"] = dict(original_sites=8,retained_sites=0,
                        receipt=cleanup_binding,execution_accounting=cleanup_row)
                if wide_children:
                    entries = receipt[group]
                    bound_bodies = {sig.symbol: text for sig, text in function_bodies(text)}
                    coverage = {item["symbol"]: item for item in accounting["functions"]}
                    checks = {}
                    for child, (sites, binding, _) in WIDE_CHILDREN.items():
                        assert binding in bound_bodies[child]
                        assert entries[child]["observation_sites"] == sites
                        assert coverage[child]["literal_sites"] == 0 and not coverage[child]["dynamic_instruction_forwarders"]
                        checks[child] = dict(binding=entries[child], accounting=coverage[child])
                    result[path]["wide_children"] = checks
                if entry == "32b4f0":
                    clock = receipt[group]["33b590"]
                    clock_row, = [item for item in accounting["functions"] if item["symbol"] == "33b590"]
                    assert clock["observation_sites"] == 3 and clock_row["literal_sites"] == 0
                    assert not clock_row["dynamic_instruction_forwarders"]
                    result[path]["fixed_millisecond_clock"] = dict(receipt=clock, execution_accounting=clock_row)
        for path, job in work.items():
            result[path]["syntax"] = job.result()
    return dict(providers=result, build_mode=mode, live_support_partition=owner,
                cmake_command=command, translated_sites_removed=sum(
                    row["original_sites"]+row.get("cleanup", {}).get("original_sites",0)+
                    row.get("import_thunk", {}).get("original_sites",0) for row in result.values()),
                live_game_launches=0)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report", type=Path, required=True)
    parser.add_argument("--compiler")
    parser.add_argument("--mode", required=True, choices=("raw", "selected"))
    parser.add_argument("--freeze", action="store_true")
    scope = parser.add_mutually_exclusive_group()
    scope.add_argument("--reverse-search", action="store_const", const="reverse-search", dest="leaf")
    scope.add_argument("--single-byte-widen", action="store_const", const="single-byte-widen", dest="leaf")
    scope.add_argument("--short-sort", action="store_const", const="short-sort", dest="leaf")
    scope.add_argument("--bounded-wide-format", action="store_const", const="bounded-wide-format", dest="leaf")
    scope.add_argument("--multiply-low", action="store_const", const="multiply-low", dest="leaf")
    scope.add_argument("--signed-divide", action="store_const", const="signed-divide", dest="leaf")
    scope.add_argument("--lock-cleanup", action="store_const", const="lock-cleanup", dest="leaf")
    scope.add_argument("--initialization-lock", choices=("acquire", "release"))
    scope.add_argument("--substring-search", action="store_const", const="substring-search", dest="leaf")
    scope.add_argument("--vehicle-stack-probe", action="store_const", const="vehicle-stack-probe", dest="leaf")
    scope.add_argument("--virtual-alloc", action="store_const", const="virtual-alloc", dest="leaf")
    scope.add_argument("--variadic-format", action="store_const", const="variadic-format", dest="leaf")
    scope.add_argument("--array-destruction", action="store_const", const="array-destruction", dest="leaf")
    scope.add_argument("--remaining-array-destruction", action="store_const", const="remaining-array-destruction", dest="leaf")
    scope.add_argument("--array-construction", action="store_const", const="array-construction", dest="leaf")
    scope.add_argument("--throwing-allocation", action="store_const", const="throwing-allocation", dest="leaf")
    scope.add_argument("--cache-language", action="store_const", const="cache-language", dest="leaf")
    scope.add_argument("--crc32", choices=("arena", "startup", "update-arena", "update-startup"))
    scope.add_argument("--quick-sort", choices=("combat", "level", "ai"))
    parser.add_argument("--wide-formatter-children", action="store_true")
    parser.add_argument("--jobs", type=int, default=2)
    parser.add_argument("--peer-source", type=Path, default=ROOT / "build-perf-4k60/_seed/halo2_datachannel-src")
    args = parser.parse_args()
    if args.quick_sort:
        args.leaf = "quick-sort-" + args.quick_sort
    if args.crc32:
        args.leaf = "crc32-" + args.crc32
    if args.initialization_lock:
        args.leaf = "initialization-lock-" + args.initialization_lock
    if args.wide_formatter_children and args.leaf != "bounded-wide-format":
        parser.error("--wide-formatter-children requires --bounded-wide-format")
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    leaf = SCOPED_LEAVES.get(args.leaf)
    providers = VIRTUAL_ALLOC_SOURCES if args.leaf == "virtual-alloc" else {leaf[0]} if leaf else SOURCES
    paths = (*INPUTS, str(Path(__file__).relative_to(ROOT)), *("src/" + path for path in providers))
    if leaf:
        header = leaf[6] if "/" in leaf[6] else "physics/runtime/" + leaf[6]
        paths += ("src/" + header, "tools/instrument_native_execution.py")
    if args.leaf == "virtual-alloc":
        paths += ("tools/native_virtual_alloc_wrapper_replacements.py",
                  "src/rendering/renderer/native_tu15_virtual_alloc_wrapper_systems.hpp")
    if args.wide_formatter_children:
        wide_headers = {record[2] for record in WIDE_CHILDREN.values()}
        wide_headers.update(path.name for path in (ROOT / "src/physics/runtime").glob("native_tu15_crt_wide_parser_*.hpp"))
        wide_headers.add("native_tu15_crt_parser_count.hpp")
        paths += tuple("src/physics/runtime/" + header for header in sorted(wide_headers))
    if args.leaf == "short-sort":
        paths += ("src/platform/native_tu15_millisecond_clock_entry.hpp",)
    if args.leaf in {"multiply-low", "signed-divide"} or args.quick_sort:
        paths += ("src/physics/runtime/native_tu15_crt_divide.hpp",)
    if args.leaf == "throwing-allocation":
        paths += ("include/halo2/detail/native_crt_allocation.hpp", "include/halo2/detail/native_process_startup.hpp")
    if args.leaf == "cache-language":
        paths += tuple("src/assets/native_tu15_" + name + ".hpp" for name in
                       ("xbox_get_language_systems", "nv_setting_thunk", "nv_setting_thunk_systems"))
    if args.leaf == "lock-cleanup" or args.initialization_lock:
        paths += ("tools/native_mappack11_crt_replacements.py", "src/physics/runtime/native_tu15_crt_exit.hpp")
    if args.leaf == "vehicle-stack-probe":
        paths += ("tools/native_stack_probe_replacements.py",)
    if args.crc32:
        paths += ("tools/native_mappack11_crt_replacements.py",
                  "src/physics/runtime/native_tu15_crt_divide.hpp",
                  "src/rendering/renderer/native_tu15_crc32_table_init_systems.hpp")
        if args.crc32.startswith("update-"):
            paths += ("src/physics/runtime/native_tu15_arena_crc32_table.hpp",
                      "src/rendering/renderer/native_tu15_crc32_update_systems.hpp")
    if args.quick_sort:
        paths += ("src/physics/runtime/native_crt_short_sort.hpp", "src/campaign/native_tu15_crt_qsort.hpp")
    source = scratch / "source" if args.freeze else ROOT
    report = dict(passed=False, source_root=str(source), owned_scratch=str(scratch), retained_large_artifacts=[])
    try:
        if args.freeze:
            frozen = freeze_source(ROOT, source)
            report["frozen_source"] = dict(files=len(frozen), inventory_sha256=sha256(
                json.dumps(frozen, sort_keys=True, separators=(",", ":")).encode()).hexdigest())
        inputs = {path: sha(source / path) for path in paths}
        report["inputs"] = inputs
        peer, receipt = prepare_peer_source(args.peer_source, scratch)
        report.update(dependencies=receipt)
        report.update(validate_mode(args.mode, scratch, source, args.report.parent, peer, args.compiler,
                                    args.jobs, leaf, args.wide_formatter_children))
        assert all(sha(source / path) == value for path, value in inputs.items()), "Qualified inputs changed during validation"
        if args.freeze:
            assert source_hashes(source) == frozen, "Frozen source bytes changed during validation"
        report["passed"] = True
    except Exception as error:
        report["error"] = str(error)
        raise
    finally:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2, sort_keys=True) + "\n")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
