#!/usr/bin/env python3
"""Check the fixed World call through the public MapPack11 CRT free owner."""

import argparse
from hashlib import sha256
import json
import os
from pathlib import Path
import shlex
import struct
import subprocess
import sys

from native_model_marker_lookup_replacements import digest, function
from validate_native_tu15_crt_free_tail import ABI_KEYS, DRIVER, HEADER, PROFILES, RETURN, frozen_input
from generate_physics_live_support_tu15 import complete_body
from oracle_sandbox_first_person_hardware_tu15 import execute
from oracle_smg_firing_1_1 import Xbe, _Code


WORLD = Path("src/physics/runtime/physics_world_runtime_generated.cpp")
DEATH = Path("src/gameplay/units/death_startup_runtime_generated.cpp")
DISPATCH = "static void dispatch(ObservedWorldState &s,std::uint32_t target,std::uint32_t site,bool tail){"
ARM = """
    if(target==0x327909u && s.image==SourcePhysicsContactImage::MapPack11) {
        halo2::native_tu15_crt_exit::tail_free_crt_block<false, SourcePhysicsContactImage::MapPack11>(s,
            [](ObservedWorldState &state, std::uint32_t callee, std::uint32_t origin, bool is_tail) {
                dispatch(state,callee,origin,is_tail);
            });
        return;
    }
"""
CALLER = 0x27db30
CALLER_PIN = "c71ef84906afc8b1fd7d68c07ad4b89359f1755491e1ed4be1fa18ecd9e34a6a"
DISPATCH_PIN = "c5ea0c5e4c241d9a0b448bea12cb9fc24cc8a208b0d861a57d22dd9dc0fc143c"
WORLD_ENTRY = 0x327909
FREE_ENTRY = 0x32b221


def prepare(source, destination, flags, scratch):
    command = [sys.executable, "-B", "tools/specialize_native_operands.py", "--source", str(source), "--output",
               str(destination), "--bind-crt-allocation", *flags]
    log = scratch/(destination.stem+"-prepare.log")
    with log.open("w") as output:
        ran = subprocess.run(command, stdout=output, stderr=subprocess.STDOUT, timeout=180)
    if ran.returncode:
        print(log.read_text()[-4000:], file=sys.stderr)
        ran.check_returncode()
    return json.loads(destination.with_suffix(".operands.json").read_text())


def verify(binary, scratch):
    path, pin, _, _ = PROFILES["mappack11"]
    assert sha256(path.read_bytes()).hexdigest() == pin
    code = _Code(Xbe(path), ".text")
    call = code.at(0x27db69)
    assert call.bytes.hex() == "e89b9d0a00" and int(call.op_str, 16) == WORLD_ENTRY
    word = lambda value: struct.pack("<I", value).hex()
    rows = []
    for index in range(12):
        deleting = bool(index & 1)
        mode = (index // 2) % 4
        stop = (0x80000115 if mode == 3 else 0x2db3d9) if deleting else RETURN
        row = frozen_input(index, CALLER, stop, 0x56b800, mode, int(deleting))
        obj = 0x61202000+4*index
        row["entry_abi"]["gp"][1] = obj
        # The real high bit selects the unavailable unrelated virtual-method
        # branch away. The actual caller still controls the deleting decision.
        row["initial_banks"].append(dict(address=obj, hex=word(1)+"00"*12+word(0x80000000)+"00"*8+word(0x11223344)))
        row["initial_banks"].extend(dict(address=address, hex=word(value)) for address, value in (
            (0x566f08, 0x61204000), (0x469aa0, 0x61203000), (0x417be0, 0x80000115)))
        row["linked_world"] = True
        rows.append(row)
    mapper = {f"{CALLER:x}": CALLER}
    sites = set(complete_body(code, CALLER).code)
    for entry in (WORLD_ENTRY, 0x326b74, 0x326baf, 0x2d7969, 0x2d7952, 0x32d120):
        sites.update(complete_body(code, entry).code)
    paired = dict(address_map={}, entries=mapper, instruction_map={f"{pc:x}":pc for pc in sites})
    reference = execute(dict(image="1.1", cases=rows), paired, scratch/"hardware")
    requests = scratch/"world-input.json"
    requests.write_text(json.dumps(rows, separators=(",", ":")))
    output = scratch/"world-output.json"
    capture = subprocess.run([binary, "mappack11", requests, output], text=True, capture_output=True, timeout=90)
    assert capture.returncode == 0 and output.is_file(), (capture.returncode, capture.stdout[-1000:], capture.stderr[-1000:])
    actual = json.loads(output.read_text())
    for original, (raw, literal) in zip(reference["cases"], actual, strict=True):
        assert raw == literal, original["id"]
        for key in ABI_KEYS:
            assert raw[key] == original["exit"][key], (original["id"], key, raw[key], original["exit"][key])
        for key in ("instructions", "writes", "final_banks"):
            assert raw[key] == original[key], (original["id"], key)
        calls = []
        if original["exit_entry"] != RETURN:
            boundary_site = 0x32d146 if original["exit_entry"] == 0x80000115 else 0x2d795e
            calls = [[WORLD_ENTRY, FREE_ENTRY, True], [boundary_site, original["exit_entry"], False]]
        assert raw["calls"] == calls, (original["id"], raw["calls"], calls)
    return dict(original_backend=reference["oracle_backend"], image_sha256=pin, cases=len(actual),
                original_steps=reference["single_stepped_original_instructions"], original_caller=hex(CALLER),
                independent_owner=hex(FREE_ENTRY), original_instruction_patches=reference["original_instruction_patches"])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", default="g++")
    parser.add_argument("--support-build", type=Path, default=Path("build"),
                        help="Existing configured build supplying unrelated provider link dependencies")
    parser.add_argument("--staged", action="store_true",
                        help="Insert the proposed guarded dispatcher arm into the private compiler alias")
    parser.add_argument("--report", required=True, type=Path)
    args = parser.parse_args()
    if "HALO2_TEST_SCRATCH" not in os.environ:
        parser.error("Run through tools/run_test.py")
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"])
    base = [args.compiler, "-std=c++20", "-O0", "-fno-fast-math", "-ffunction-sections", "-fdata-sections",
            "-Iinclude", "-Isrc", "-Itests"]
    aliases = [scratch/WORLD.name, scratch/DEATH.name]
    outcome = dict(passed=False, owned_scratch=str(scratch), retained_large_artifacts=[], source_sha256={
        str(path): sha256(Path(path).read_bytes()).hexdigest() for path in (WORLD, DEATH, HEADER, DRIVER, __file__)})
    args.report.parent.mkdir(parents=True, exist_ok=True)
    try:
        original = WORLD.read_text()
        assert digest(function(original, "run_27db30")) == CALLER_PIN
        assert digest(function(original, "dispatch")) == DISPATCH_PIN
        world_receipt = prepare(WORLD, aliases[0], [], scratch)
        death_receipt = prepare(DEATH, aliases[1], ["--without-operand-specialization"], scratch)
        assert death_receipt["native_crt_allocation_entries"]["32b221"]["observation_sites"] == 24
        world = aliases[0].read_text()
        assert world.count(DISPATCH) == 1
        allocation = world_receipt["native_crt_allocation_entries"]
        if args.staged:
            assert "tail_free_crt_block<" not in world and "327909" not in allocation
            world = '#include "physics/runtime/native_tu15_crt_exit.hpp"\n'+world.replace(DISPATCH, DISPATCH+ARM, 1)
            aliases[0].write_text(world)
        else:
            assert function(world, "dispatch").count(ARM) == 1
        outcome["staged"] = args.staged
        outcome["guarded_dispatch_arm_sha256"] = digest(ARM)
        outcome["alias_sha256"] = {path.name: sha256(path.read_bytes()).hexdigest() for path in aliases}
        outcome["world_receipt"] = allocation
        output = scratch/"fixed-world"
        # Read the existing link configuration. The two CRT-bearing objects
        # under test are compiled from the current aliases, and no archive or
        # executable stored in the configured build is changed or copied.
        support = args.support_build.resolve()
        commands = subprocess.check_output(["ninja", "-C", support, "-t", "commands",
                                            "multiplayer_death_cycle_tests"], text=True, timeout=30).splitlines()
        tokens = shlex.split(commands[-1])
        start = tokens.index("-o")+2
        dependency_flags = [str(support/token) if token.startswith(("libhalo2_", "_deps/", "online-protocol/", "eos-sdk/"))
                            else token for token in tokens[start:] if token not in ("&&", ":")]
        link = [*base, "-fuse-ld=lld", "-DHALO2_CRT_FREE_LINKED_WORLD", DRIVER, *(str(path) for path in aliases),
                "src/gameplay/units/death_startup_runtime.cpp", "-Wl,--gc-sections", "-o", str(output), *dependency_flags]
        outcome["compile_command"] = link
        logfile = scratch/"fixed-world-link.log"
        with logfile.open("w") as log:
            linked = subprocess.run(link, stdout=log, stderr=subprocess.STDOUT, timeout=480)
        if linked.returncode:
            outcome["link_diagnostic_tail"] = logfile.read_text()[-5500:]
            print(outcome["link_diagnostic_tail"], file=sys.stderr)
            linked.check_returncode()
        outcome["physical"] = verify(output, scratch)
        outcome["passed"] = True
    except BaseException as error:
        outcome["error"] = repr(error)
        raise
    finally:
        args.report.write_text(json.dumps(outcome, indent=2, sort_keys=True)+"\n")


if __name__ == "__main__":
    main()
