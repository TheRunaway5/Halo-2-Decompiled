#!/usr/bin/env python3
"""Compare bounded UTF-16 CRT results to unchanged original i386 instructions."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import random
import struct
import subprocess

from generate_physics_live_support_tu15 import complete_body
from oracle_smg_firing_1_1 import PIN, ROOT, Xbe, _Code
from research_mp_sandbox_update_functions import NEW_DEFAULT, NEW_PIN
from validate_native_crt_bounded_utf16 import hardware_with_input_controls


RETURN = 0x63000000
DATA = 0x61201000
LEFT = DATA + 1
RIGHT = DATA + 97
ALTERNATE = DATA + 179
HEADER = "src/physics/runtime/native_tu15_crt_wide_compare.hpp"
STACK_STORE = "src/physics/runtime/native_crt_stack_store.hpp"
DRIVER = "tests/native_tu15_crt_wide_compare_tests.cpp"
PROFILES = {
    "tu15": (NEW_DEFAULT, NEW_PIN, 0, "8f91dd0faed02ecb4fbf570ca12011efe263c687ef9bd801e8ce24e963d2f10d"),
    "mappack11": (ROOT / "assets/multiplayer-map-pack/demos/update/Updates/default.xbe.03", PIN,
                 0x3b70, "995da9947db28211215bd5a530f7ab0a2a0f7eb2186077a3d807a0b4954cb775"),
}


def fixture(index, entry, left, right, count, *, identical_pointer=False):
    rng = random.Random(0x32BDE4 + index)
    stack = 0x61200800 + 4 * (index % 8)
    regs = [rng.getrandbits(32) for _ in range(8)]
    regs[4] = stack
    left_address, right_address = (LEFT, LEFT if identical_pointer else RIGHT) if count else (0, 0)
    frame = struct.pack("<IIII", RETURN, left_address, right_address, count)
    contents = bytearray(rng.randbytes(256))
    for address, units in ((LEFT, left), (RIGHT, right), (ALTERNATE, [0xFEDC])):
        at = address - DATA
        contents[at:at + 2 * len(units)] = struct.pack("<" + "H" * len(units), *units)
    return dict(id=index, entry=entry, exit_entry=RETURN, return_address=RETURN, exit={},
                initial_banks=[dict(address=stack - 64, hex=(rng.randbytes(64) + frame).hex()),
                               dict(address=DATA, hex=contents.hex())],
                entry_abi=dict(gp=regs, eflags=0x202 | (rng.getrandbits(12) & 0xCD5),
                               fs_base=0x61211000, mxcsr=0x1F80 | ((index % 4) << 13),
                               x87_control_word=0x37F, x87_status=0, x87_tag=0xFFFF,
                               x87_values=[], xmm=[f"{rng.getrandbits(128):032x}" for _ in range(8)]))


def verify(label, binary, directory, execute):
    directory.mkdir()
    path, pin, delta, listing_pin = PROFILES[label]
    assert sha256(path.read_bytes()).hexdigest() == pin
    code = _Code(Xbe(path), ".text")
    entry = 0x32BDE4 - delta
    sites = sorted(complete_body(code, entry).code)
    listing = "".join(f"{pc:08x} {code.at(pc).bytes.hex()} {code.at(pc).mnemonic} {code.at(pc).op_str}\n"
                      for pc in sites)
    assert len(sites) == 26 and sha256(listing.encode()).hexdigest() == listing_pin
    image = "1.5" if label == "tu15" else "1.1"
    selected = dict(address_map={}, entries={f"{entry:x}": entry},
                    instruction_map={f"{pc:x}": pc for pc in sites})

    rows = [fixture(0, entry, [65, 0], [65, 0], 1),
            fixture(1, entry, [], [], 0),
            fixture(2, entry, [0, 4], [0, 7], 0xFFFFFFFF),
            fixture(3, entry, [0xFFFF, 0], [0x7FFF, 0], 2),
            fixture(4, entry, [0x7FFF, 0], [0xFFFF, 0], 2),
            fixture(5, entry, [0, 3], [0x8000, 0], 2),
            fixture(6, entry, [1, 2, 3, 0], [4], 7, identical_pointer=True)]
    rng = random.Random(0x32BE0D)
    for index in range(72):
        prefix = [rng.randint(1, 65535) for _ in range(index % 18)]
        left = prefix + [rng.getrandbits(16), 0]
        right = prefix + [rng.getrandbits(16), 0]
        rows.append(fixture(len(rows), entry, left, right, 1 + rng.randrange(len(left) + 2)))

    returns = execute(dict(image=image, cases=rows), selected, directory / "returns")
    prefixes = {}
    for row, original in zip(rows, returns["cases"], strict=True):
        for site in original["instructions"]:
            if site not in prefixes:
                prefixes[site] = dict(row, id=len(rows) + len(prefixes), exit_entry=site)
    assert prefixes.keys() == set(sites), sorted(set(sites) - prefixes.keys())
    prefix_pass = execute(dict(image=image, cases=list(prefixes.values())), selected, directory / "prefixes")

    # Apply the same observer change before the original and native MOVZX.
    mutation_site = 0x32BE0F - delta
    mutation = dict(rows[0], id=len(rows) + len(prefixes),
                    mutation=dict(site=mutation_site, gp=[[1, ALTERNATE]]))
    fault_rows = []
    for address, register, write, width in ((0x32BDE4, 4, True, 4),
                                             (0x32BE0F, 1, False, 2),
                                             (0x32BE12, 2, False, 2)):
        site = address - delta
        guard = 0x61501000
        row = dict(rows[0], id=mutation['id'] + 1 + len(fault_rows), exit_entry=site,
                   mutation=dict(site=site, gp=[[register, guard + (4 if write else 0)]]),
                   fault=dict(instruction=site, address=guard, width=width, write=write))
        fault_rows.append(row)
    additional = execute(dict(image=image, cases=[mutation, *fault_rows]),
                         selected, directory / "observer-and-faults")
    requests = directory / "requests.json"
    requests.write_text(json.dumps([*rows, *prefixes.values(), mutation, *fault_rows]))
    actual = json.loads(subprocess.check_output([binary, label, requests], timeout=90))
    expected = [*returns["cases"], *prefix_pass["cases"], *additional["cases"]]
    for reference, (raw, literal) in zip(expected, actual, strict=True):
        assert raw == literal, (label, reference["id"], "raw/literal")
        assert raw["access_fault"] == reference.get("observed_read_fault"), (label, reference["id"], "fault")
        for key in ("instructions", "writes", "final_banks"):
            assert raw[key] == reference[key], (label, reference["id"], key, raw[key], reference[key])
        for key in ("gp", "eflags", "mxcsr", "x87_control_word", "x87_status", "x87_tag", "xmm"):
            assert raw[key] == reference["exit"][key], (label, reference["id"], key, raw[key], reference["exit"][key])
    return dict(image_sha256=pin, listing_sha256=listing_pin, original_sites=len(sites),
                complete_returns=len(rows), instruction_prefixes=len(prefixes), live_register_mutations=1,
                physical_faults=len(fault_rows), comparisons=len(actual) * 2,
                original_backend=returns["oracle_backend"])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report", required=True, type=Path)
    parser.add_argument("--compiler", default="g++")
    parser.add_argument("--sanitizers", action="store_true")
    args = parser.parse_args()
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    binary = scratch / "wide-compare"
    command = [args.compiler, "-std=c++20", "-O2", "-fno-fast-math", "-Isrc", "-Iinclude", "-Itests",
               DRIVER, "-o", str(binary)]
    if args.sanitizers:
        command.extend(("-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-fno-omit-frame-pointer"))
    report = dict(passed=False, command=command, owned_scratch=str(scratch), retained_large_artifacts=[],
                  source_sha256={name: sha256((ROOT / name).read_bytes()).hexdigest()
                                 for name in (HEADER, STACK_STORE, DRIVER, str(Path(__file__).relative_to(ROOT)))})
    try:
        subprocess.run(command, check=True, timeout=180, cwd=ROOT)
        execute, report['physical_tracer_sha256'] = hardware_with_input_controls(scratch)
        with ThreadPoolExecutor(len(PROFILES)) as pool:
            jobs = {label: pool.submit(verify, label, binary, scratch / label, execute) for label in PROFILES}
            report["images"] = {label: job.result() for label, job in jobs.items()}
        report["passed"] = True
    except Exception as error:
        report["diagnostic"] = repr(error)
        raise
    finally:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2) + "\n")


if __name__ == "__main__":
    main()
