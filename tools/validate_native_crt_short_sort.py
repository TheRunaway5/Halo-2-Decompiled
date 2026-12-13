#!/usr/bin/env python3
"""Compare short-sort and a real shipped comparator on i386 in both images."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import random
import subprocess

from native_frame_misc_replacements import body, digest
from oracle_smg_firing_1_1 import ROOT, Xbe, _Code, _trace
from validate_native_crt_bounded_string import DRIVER
from validate_native_crt_bounded_utf16 import compare, hardware_with_input_controls, replace_once, word
from validate_native_crt_descriptor_mode import PROFILES, fixture, sha


HEADER = ROOT / "src/physics/runtime/native_crt_short_sort.hpp"
ENTRY, RETURN, DATA, GUARD = 0x32B4F0, 0x63000000, 0x62001000, 0x62201000
CALL = 0x32B512
COMPARATOR = {"tu15": 0x26CF00, "mappack11": 0x269460}
COMPARATOR_SHA = "da4d93cfeb3f593a8d936a5a04be2fc4911704a33adda5aaa07ac59ee5ad8a7f"
PAIRED_COMPARATORS = {
    0x1AF2E0: 0x1AA050, 0x1A61E0: 0x19FF30, 0x26CF00: 0x269460,
    0x273AB0: 0x270010, 0x13B0E0: 0x139D70, 0x27E720: 0x27AC80,
}
IMAGES = {
    "tu15": {ENTRY: "3a75090395e285a4bc0b3433477e5ca754cde59dde7efc901a5dc65645e71749",
             0x32B560: "df84e5dc94767751a3aeef788bb9e8c7c3d6a098de1b5dc505edf6ba1262fdf9"},
    "mappack11": {ENTRY: "ecc39b5f07e4721d9d9e6d2e0dbcfdb5e5ba27e5a4b8541e6f6bd0b07af8283c",
                  0x32B560: "861b75e35e5c72026eee1c444429978656e34f1fb2661155930e9a31a328925a"},
}
OWNERS = {
    "src/campaign/source_level_handles_new_map_tu15_generated.cpp": {
        "32b560": "92fe255564c1fedfbb20cf994906e897e02fa3e87991904194a2e5fb59ba69c5"},
    "src/campaign/ai/source_ai_frame_tu15_generated.cpp": {
        "32b560": "32f1614c395238392669779c392d815ff7f121758e76b0299c3a3b3dadd09926"},
    "src/gameplay/units/source_combat_action_tu15_generated.cpp": {
        "32b560": "8fa6281d54356b883686d53e28bd7fbc33f038aaba5a15535b80a647deef6e7b",
        "32b4f0": "098c254832596e97954127f7a927969be97a343db88673616a20f92dbaec8b0b"},
}
PARENTS = (
    (0x1ADFEE, 0x1ADFDB, 0x1AF2E0, 0x60), (0x1A60E2, 0x1A60D2, 0x1A61E0, 4),
    (0x26D134, 0x26D121, 0x26CF00, 8), (0x2738AB, 0x273894, 0x273AB0, 16),
    (0x13B20C, 0x13B1FE, 0x13B0E0, 4), (0x27E89D, 0x27E88A, 0x27E720, 12),
)


def authenticate():
    owners = {}
    for path, pins in OWNERS.items():
        source = (ROOT / path).read_text()
        for entry, pin in pins.items():
            assert digest(body(source, entry, complete_cfg=True)) == pin
        owners[path] = dict(original_sha256=sha(ROOT / path), retained_bodies=pins)
    decoder = _Code(Xbe(PROFILES["tu15"][0]), ".text")
    mappack = _Code(Xbe(PROFILES["mappack11"][0]), ".text")
    parents = []
    for site, operand, target, width in PARENTS:
        call, comparator = decoder.at(site), decoder.at(operand)
        assert call.mnemonic == "call" and call.operands[0].imm == 0x32B560
        assert comparator.mnemonic == "push" and comparator.operands[0].imm == target
        paired = PAIRED_COMPARATORS[target]
        tu_sites = sorted(_trace(decoder, target, {target}).code)
        mp_sites = sorted(_trace(mappack, paired, {paired}).code)
        assert len(tu_sites) == len(mp_sites)
        tu_bytes = b"".join(decoder.at(site).bytes for site in tu_sites)
        mp_bytes = b"".join(mappack.at(site).bytes for site in mp_sites)
        if target != 0x1AF2E0:
            assert tu_bytes == mp_bytes
        parents.append(dict(call=hex(site), resume=hex(site + call.size), comparator=hex(target), width=width,
                            mappack_comparator=hex(paired), comparator_sites=len(tu_sites),
                            tu15_comparator_sha256=sha256(tu_bytes).hexdigest(),
                            mappack_comparator_sha256=sha256(mp_bytes).hexdigest()))
    return dict(owners=owners, tu15_direct_parents=parents)


def cases_for(label):
    profile, comparator = PROFILES[label], COMPARATOR[label]
    delta = profile[2]
    rows = []

    def add(keys, width=8, skew=0, high=None):
        index = len(rows)
        row = fixture(profile, index, 0, 0, True)
        row["entry"] = ENTRY - delta
        abi = row["entry_abi"]
        stack = abi["gp"][4]
        low = DATA + 16 + skew
        abi["gp"][0] = low + (len(keys) - 1) * width if high is None else high
        rng = random.Random(ENTRY + index)
        table = bytearray(rng.randbytes(0x100))
        for n, key in enumerate(keys):
            at = low - DATA + n * width + 4
            table[at:at + 2] = word(key, 2)
        row["initial_banks"] = [dict(address=at, hex=content.hex()) for at, content in (
            (stack - 40, rng.randbytes(40) + b"".join(map(word, (RETURN, low, width, comparator)))),
            (DATA, table), (GUARD - 64, rng.randbytes(64)))]
        rows.append(row)
        return row

    for skew in range(3):
        for width in (6, 8, 12):
            for keys in ((0,), (1, 3), (3, 1), (7, 7), (3, -1, -8, 1, 3, -32768, 32767, 0),
                         tuple(range(8)), tuple(range(7, -1, -1)), (7,) * 8):
                add(keys, width, skew)
    add((3, 4), high=DATA)
    add((3, 4), width=8, high=DATA + 17)
    returns = len(rows)

    for site, registers, words in (
        (CALL, [], [[DATA + 20, 0x7fff]]),
        (0x32B51F, [], [[DATA + 28, 0x7fff]]),
        (0x32B545, [[3, 0x4329]], []),
        (0x32B542, [[2, 0xDEADBEEF]], []),
        (0x32B548, [[2, 0xAABBCCDF]], []),
    ):
        row = add((1, 5, 7))
        row["mutation"] = dict(site=site - delta, gp=registers, words=words)
    mutations = len(rows) - returns

    def fault(site, address, width, write, registers=None):
        row = add((1, 5, 7))
        row.update(exit_entry=site, fault=dict(instruction=site, address=address, width=width, write=write))
        if registers is not None:
            row["mutation"] = dict(site=site, gp=registers)

    fault(CALL - delta, GUARD, 4, False, [[4, GUARD - 0x24]])
    fault(comparator + 4, GUARD, 2, False, [[0, GUARD - 4]])
    fault(0x32B540 - delta, GUARD, 1, False, [[0, GUARD]])
    fault(0x32B545 - delta, GUARD, 1, True, [[1, GUARD - (DATA + 32)]])
    fault(0x32B548 - delta, GUARD, 1, True, [[0, GUARD]])
    fault(0x32B510 - delta, GUARD, 4, True, [[4, GUARD + 4]])
    return rows, returns, mutations


def physical(label, folder, execute, tracer_sha):
    path, image_pin, delta = PROFILES[label][:3]
    assert sha(path) == image_pin
    code = _Code(Xbe(path), ".text")
    starts = {root - delta for root in IMAGES[label]}
    image = "1.5" if label == "tu15" else "1.1"
    roots = {}
    sites = set()
    for root, pin in IMAGES[label].items():
        selected_entry = root - delta
        instructions = sorted(_trace(code, selected_entry, starts).code)
        listing = "".join(f"{pc:08x} {code.at(pc).bytes.hex()} {code.at(pc).mnemonic} {code.at(pc).op_str}\n"
                          for pc in instructions)
        assert sha256(listing.encode()).hexdigest() == pin
        if root == ENTRY:
            sites.update(instructions)
        roots[hex(selected_entry)] = dict(sites=len(instructions), listing_sha256=pin,
            direct_calls=[dict(site=hex(pc), target=code.at(pc).op_str) for pc in instructions
                          if code.at(pc).mnemonic == "call" and code.at(pc).operands[0].type == 2],
            indirect_calls=[hex(pc) for pc in instructions
                            if code.at(pc).mnemonic == "call" and code.at(pc).operands[0].type != 2])
    comparator = COMPARATOR[label]
    cmp_sites = sorted(_trace(code, comparator, starts | {comparator}).code)
    assert len(cmp_sites) == 8 and sha256(b"".join(code.at(site).bytes for site in cmp_sites)).hexdigest() == COMPARATOR_SHA
    sites.update(cmp_sites)
    entry = ENTRY - delta
    selected = dict(address_map={}, entries={f"{pc:x}": pc for pc in (entry, comparator)},
                    instruction_map={f"{pc:x}": pc for pc in sorted(sites)})
    rows, normal, mutations = cases_for(label)
    complete = execute(dict(image=image, cases=rows), selected, folder / "returns")
    for row, observed in zip(rows[normal:normal + mutations], complete["cases"][normal:normal + mutations], strict=True):
        assert row["mutation"]["site"] in observed["instructions"], row["mutation"]
    prefixes = {}
    for original in complete["cases"][:normal]:
        hits = {}
        for pc in original["instructions"]:
            count = hits.get(pc, 0)
            hits[pc] = count + 1
            if count in (0, 1, 3) and (pc, count) not in prefixes:
                prefixes[pc, count] = dict(rows[original["id"]], id=len(rows) + len(prefixes),
                                           exit_entry=pc, before_repeat=count)
    assert {pc for pc, _ in prefixes} == sites
    interrupted = execute(dict(image=image, cases=list(prefixes.values())), selected, folder / "prefixes")
    request = folder / "requests.json"
    request.write_text(json.dumps(rows + list(prefixes.values()), separators=(",", ":")))
    return request, complete["cases"] + interrupted["cases"], dict(
        image_sha256=image_pin, roots=roots, comparator=hex(comparator), comparator_sha256=COMPARATOR_SHA,
        returns=normal, observer_mutations=mutations, faults=len(rows) - normal - mutations,
        interrupted_prefixes=len(prefixes),
        original_instruction_patches=complete["original_instruction_patches"], generated_tracer_sha256=tracer_sha,
        hardware_steps=sum(run["single_stepped_original_instructions"] for run in (complete, interrupted)))


def test_driver(scratch):
    source = DRIVER.read_text()
    source = replace_once(source, '#include "native_tu15_frame_misc_harness.hpp"',
        '#include "native_tu15_frame_misc_harness.hpp"\n#include "physics/runtime/native_crt_short_sort.hpp"')
    source = replace_once(source, 'native_tu15_crt_string::copy_bounded_bytes<Literal, Image, Stores>(state);', r'''
        const auto compare = [&](WorldState& child, std::uint32_t target, std::uint32_t site) {
            constexpr auto pc = native_crt_image::Addresses<Image>::crt;
            constexpr auto expected = Image == SourcePhysicsContactImage::TitleUpdate15 ? 0x26cf00u : 0x269460u;
            if (target != expected || site != pc(0x32b512u)) throw std::runtime_error("Unexpected comparator route");
            using namespace native_object_tick_detail::boundary;
            Port<WorldState, true, Literal> port{child, nullptr, nullptr, {}};
            auto& g = child.gp;
            const auto read = [&](auto at, unsigned width = 4) { return physics_step_detail::r(child.memory, at, width); };
            port.at(target); g[eax] = read(g[esp] + 4u);
            port.at(target + 4u); child.set(ecx, read(g[eax] + 4u, 2), 2, 0);
            port.at(target + 8u); g[edx] = read(g[esp] + 8u);
            port.at(target + 0xcu); g[eax] = child.flags.logic(0, 4);
            port.at(target + 0xeu); child.flags.minus(g[ecx], read(g[edx] + 4u, 2), 2);
            port.at(target + 0x12u); set_low_byte(g[eax], child.flags.sf != child.flags.of);
            port.at(target + 0x15u); g[eax] = g[eax] * 2u - 1u;
            port.ret(target + 0x19u, 0);
        };
        native_crt_short_sort::run<Literal, Image>(state, compare);''')
    driver = scratch / "short_sort_driver.cpp"
    driver.write_text(source)
    return driver


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report", type=Path, required=True)
    parser.add_argument("--compiler", action="append")
    parser.add_argument("--sanitizers", action="store_true")
    args = parser.parse_args()
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    files = (HEADER, DRIVER, Path(__file__), ROOT / "tools/validate_native_crt_bounded_utf16.py",
             ROOT / "src/physics/runtime/native_crt_stack_store.hpp")
    inputs = {str(path.relative_to(ROOT)): sha(path) for path in files}
    report = dict(passed=False, inputs=inputs, results=[], owned_scratch=str(scratch), retained_large_artifacts=[])
    try:
        report["source_census"] = authenticate()
        def diagnose(tracer, script):
            # An indirect CALL has an uncommitted return-address write when
            # its target operand faults. The tracer may have read its preimage.
            tracer = replace_once(tracer, 'allow_read_fault&&stores.empty()', 'allow_read_fault')
            tracer = replace_once(tracer, 'check(fault.is_null()||read_fault_observed,"Declared unmapped read fault was not observed");',
                'if (!fault.is_null() && !read_fault_observed) throw std::runtime_error("Missing physical fault " + std::to_string(id) + " " + fault.dump());')
            return tracer, script
        execute, tracer_sha = hardware_with_input_controls(scratch, customize=diagnose)
        driver = test_driver(scratch)
        report["generated_driver_sha256"] = sha(driver)
        with ThreadPoolExecutor(max_workers=2) as pool:
            tasks = {label: pool.submit(physical, label, scratch / label, execute, tracer_sha) for label in PROFILES}
            cases = {label: task.result() for label, task in tasks.items()}
        report["original"] = {label: data[2] for label, data in cases.items()}
        for compiler in args.compiler or ["g++", "clang++"]:
            binary = scratch / ("short-sort-" + Path(compiler).name)
            command = [compiler, "-std=c++20", "-O2", "-fno-fast-math", "-ffp-contract=off", "-frounding-math",
                       *[f"-I{ROOT/p}" for p in ("src", "include", "tests")], str(driver), "-o", str(binary)]
            if args.sanitizers:
                command[1:1] = ["-fsanitize=address,undefined", "-fno-omit-frame-pointer"]
            build = subprocess.run(command, capture_output=True, text=True, timeout=240)
            if build.returncode:
                raise ValueError(build.stderr[-7500:])
            report["results"].append(dict(compiler=compiler, command=command, profiles={
                label: compare(binary, label, *data[:2]) for label, data in cases.items()}))
        assert all(sha(ROOT / path) == value for path, value in inputs.items())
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
