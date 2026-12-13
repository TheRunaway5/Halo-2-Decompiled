#!/usr/bin/env python3
"""Replay both CRT originals through the installed legacy public entry points."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from copy import deepcopy
import json
import os
from pathlib import Path
import re
import subprocess

from native_crt_allocation_replacements import install as bind_world
from native_crt_bounded_bytes_legacy_replacements import install as bind_legacy
from native_model_marker_lookup_replacements import function
from native_object_lookup_production import bind_lookup
from validate_native_crt_bounded_string import (
    DRIVER, HEADER, LEGACY_PROVIDERS, PROFILES, ROOT, compare, hardware_with_input_controls, physical, sha,
)


def public_slice(path, owner):
    raw = path.read_text()
    if owner == "world":
        alias, _ = bind_world(raw, raw, specialized=False)
        public = "source_run_physics_world_runtime_impl"
    elif owner == "pool":
        alias, _ = bind_legacy(raw, raw, owner=owner, specialized=False)
        public = "source_run_physics_pool_startup_runtime"
    else:
        alias, _ = bind_lookup(raw, owner, prepared=False)
        alias, _ = bind_legacy(raw, alias, owner=owner, specialized=False)
        public = "source_run_unit_object_graph_1_1"

    head = re.search(r"^static void run_[0-9a-f]+\(\w+ &\);$", alias, re.M)
    assert head is not None
    entry = function(alias, public)
    assert entry.count("case 0x326970u:run_326970(s);break;") == 1
    entry = re.sub(r"^case 0x([0-9a-f]+)u:.*\n", lambda m: m[0] if m[1] == "326970" else "", entry, flags=re.M)
    unit_alias = "using AnimationSelectionState=State;\n" if owner == "unit_object" else ""
    result = alias[:head.start()] + function(alias, "run_326970") + "\n" + unit_alias + "} // namespace\n" + entry + "\n"
    if owner == "world":
        for name in ("source_run_physics_world_runtime", "source_run_physics_world_runtime_selected_observations"):
            result += function(alias, name) + "\n"
    return result + "} // namespace halo2\n"


def run_public(binary, folder, corpus, provider, oracle_image, *, tu15=False, canonical_stores=False):
    # Public services expose PCs but cannot replace the provider's private
    # register file. The direct kernel proof covers live changes and faults
    # whose setup requires those changes.
    original_path, physical_rows, _ = corpus[oracle_image]
    rows = [row for row in json.loads(original_path.read_text()) if "mutation" not in row]
    expected = deepcopy([row for row in physical_rows if "mutation" not in row])
    assert [row["id"] for row in rows] == [case["id"] for case in expected]
    for row in rows:
        row.update(public_provider=provider, tu15_public_image=tu15)
    if canonical_stores:
        assert oracle_image == "tu15"
        for row in expected:
            for store in row["writes"]:
                store["instruction"] -= PROFILES["mappack11"][2]
    name = f"{provider}-{oracle_image}-{'tu15' if tu15 else 'default'}"
    path = folder / (name + ".json")
    path.write_text(json.dumps(rows, separators=(",", ":")))
    return dict(provider=provider, observation_image=oracle_image, runtime_image="tu15" if tu15 else "mappack11",
                canonical_stores=canonical_stores, cases=len(rows), **compare(binary, oracle_image, path, expected))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report", type=Path, required=True)
    parser.add_argument("--compiler", default="g++")
    args = parser.parse_args()
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    inputs = {str(path.relative_to(ROOT)): sha(path) for path in (
        Path(__file__), DRIVER, HEADER, ROOT / "src/physics/runtime/native_crt_stack_store.hpp",
        ROOT / "tools/native_crt_bounded_bytes_legacy_replacements.py", ROOT / "tools/native_crt_allocation_replacements.py",
        ROOT / "tools/native_object_lookup_production.py", *(ROOT / "src" / path for path in LEGACY_PROVIDERS),
    )}
    report = dict(passed=False, inputs=inputs, owned_scratch=str(scratch), results=[], retained_large_artifacts=[])
    try:
        execute, tracer_sha = hardware_with_input_controls(scratch)
        with ThreadPoolExecutor(max_workers=2) as pool:
            jobs = {label: pool.submit(physical, label, scratch / label, execute, tracer_sha) for label in PROFILES}
            units = []
            for source, owner in zip(LEGACY_PROVIDERS, ("pool", "world", "unit_object"), strict=True):
                unit = scratch / (owner + ".cpp")
                unit.write_text(public_slice(ROOT / "src" / source, owner))
                units.append(unit)
            binary = scratch / "byte-copy-public"
            command = [args.compiler, "-std=c++20", "-O2", "-fno-fast-math", "-ffp-contract=off", "-frounding-math",
                       "-DHALO2_TEST_BOUNDED_STRING_LEGACY_PUBLIC", *[f"-I{ROOT/p}" for p in ("src", "include", "tests")],
                       str(DRIVER), *map(str, units), "-o", str(binary)]
            build = subprocess.run(command, capture_output=True, text=True, timeout=220)
            if build.returncode:
                raise ValueError(build.stderr[-8000:])
            corpus = {label: job.result() for label, job in jobs.items()}
        report.update(command=command, public_slice_sha256={unit.name: sha(unit) for unit in units},
                      original={label: data[2] for label, data in corpus.items()})
        for provider, profile, tu15, canonical_stores in (
            ("pool", "mappack11", False, False), ("pool", "tu15", True, True),
            ("world-canonical", "mappack11", False, False), ("world-canonical", "mappack11", True, False),
            ("world-selected", "mappack11", False, False), ("world-selected", "tu15", True, False),
            ("unit-object", "mappack11", False, False),
        ):
            report["results"].append(run_public(binary, scratch, corpus, provider, profile,
                                                tu15=tu15, canonical_stores=canonical_stores))
        assert all(sha(ROOT / path) == expected for path, expected in inputs.items())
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
