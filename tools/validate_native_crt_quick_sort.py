#!/usr/bin/env python3
"""Compare generic CRT quicksort, its short sort, and two shipped comparators."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import random
import subprocess

from oracle_smg_firing_1_1 import ROOT, Xbe, _Code, _trace
from validate_native_crt_bounded_string import DRIVER
from validate_native_crt_bounded_utf16 import compare, hardware_with_input_controls, replace_once, word
from validate_native_crt_parser_integer import custom_carry
from validate_native_crt_short_sort import IMAGES, PAIRED_COMPARATORS, PROFILES, authenticate, fixture


HEADER = ROOT / "src/physics/runtime/native_crt_quick_sort.hpp"
ENTRY, SHORT, RETURN, DATA, GUARD = 0x32B560, 0x32B4F0, 0x63000000, 0x62001000, 0x62201000
TIED, SIGNED = 0x13B0E0, 0x26CF00
CALLS = (0x32B5FA, 0x32B62C, 0x32B65E, 0x32B69C, 0x32B6BC, 0x32B6D8, 0x32B73A, 0x32B75C)


def sha(path):
    return sha256(path.read_bytes()).hexdigest()


def fixtures(profile, mapped):
    delta = profile[2]
    rows = []

    def add(keys, *, target=TIED, width=8, skew=0, count=None, data=DATA):
        index = len(rows)
        row = fixture(profile, index, 0, 0, True)
        stack = row["entry_abi"]["gp"][4]
        low = data+16+skew
        rng = random.Random(ENTRY+index)
        table = bytearray(rng.randbytes(0x460))
        key_offset = 0 if target == TIED else 4
        for n, key in enumerate(keys):
            at = 16+skew+n*width+key_offset
            table[at:at+2] = word(key, 2)
        args = b"".join(map(word, (RETURN, low, len(keys) if count is None else count, width, mapped[target])))
        row.update(entry=ENTRY-delta, target=target, width=width, low=low, keys=list(keys),
            initial_banks=[dict(address=address, hex=bank.hex()) for address, bank in (
                (stack-0x160,rng.randbytes(0x160)+args+bytes(12)), (data,table), (GUARD-64,rng.randbytes(64)))])
        rows.append(row)
        return row

    add((), data=DATA)
    add((9,))
    add((1, 2, 3), width=0)
    # When (count-1)*width wraps to zero the original passes a zero extent
    # to the short sort, even though the width is nonzero.
    add((), width=0x80000000, count=3)
    add((), width=0xffffffff, count=2)
    for target, width in ((TIED, 2), (TIED, 4), (TIED, 9), (SIGNED, 6), (SIGNED, 8), (SIGNED, 12)):
        for skew in (0, 1):
            for keys in ((0, 1), (4, 1), (7, 7), (7, 7, 1, -2, 0, -1, -32768, 32767),
                         tuple(range(9)), tuple(range(8, -1, -1)), (7,)*9,
                         (8, 0, 6, 4, 0, 7, 3, 2, 1), (6, 6, 1, 6, 6, 6, 7, 6, 6),
                         tuple(range(15,-1,-1)), tuple(n%3 for n in range(17))):
                add(keys, target=target, width=width, skew=skew)
    rng = random.Random(0x32b560)
    for length in (9, 10, 13, 16, 22, 37, 51):
        for _ in range(6):
            add(tuple(rng.randrange(-7, 11) for _ in range(length)), target=TIED, width=4)
    normal = len(rows)

    repeated = (9, 1, 0, 3, 0, 7, 5, 3, 1, -1, 8, 8, 4, 2)
    row = add(repeated, width=8)
    stack = row["entry_abi"]["gp"][4]
    row["mutation"] = dict(site=CALLS[0]-delta, gp=[], words=[[stack+16,mapped[SIGNED]]])
    row = add(tuple(range(17,-1,-1)), width=4)
    row["mutation"] = dict(site=0x32B619-delta, gp=[[3, 0x09231239]])
    row = add(tuple(range(17,-1,-1)), width=4)
    row["mutation"] = dict(site=0x32B61C-delta, gp=[[2, 0x63442832]])
    row = add((4,1,2), width=8)
    row["mutation"] = dict(site=0x32B5B3-delta, gp=[], words=[[row["entry_abi"]["gp"][4]+16,mapped[SIGNED]]])
    # These padding instructions are skipped after ordinary, consistent
    # comparisons. A live observation can change the scan pointer or flags.
    row = add((0, 8, 2, 3, 4, 5, 6, 7, 9), width=4)
    row["mutation"] = dict(site=0x32B6AA-delta, gp=[[3, DATA+16+4*4]])
    row["exit_entry"] = 0x32B6B0-delta
    mutations = len(rows)-normal

    for site, address, access, write, registers in (
        (0x32B573, GUARD, 4, True, [[4, GUARD+4]]),
        (0x32B5BF, GUARD, 4, True, [[4, GUARD+4]]),
        (CALLS[0], GUARD, 4, False, [[4, GUARD-0x128]]),
        (CALLS[0], GUARD+0x3000-4, 4, True, [[4, GUARD+0x3000]]),
        (0x32B614, GUARD, 1, False, [[0, GUARD]]),
        (0x32B619, GUARD, 1, True, [[1, GUARD-(DATA+16+9*4)]]),
        (0x32B61C, GUARD, 1, True, [[0, GUARD]]),
    ):
        row = add((4, 1, 2) if site == 0x32B5BF else tuple(range(17,-1,-1)), width=4)
        if site == CALLS[0] and not write:
            row["initial_banks"].append(dict(address=GUARD-0x12c, hex=word(0x27a392f0).hex()))
        if site == CALLS[0] and write:
            row["initial_banks"].append(dict(address=address+4+0x128, hex=word(mapped[TIED]).hex()))
        row.update(exit_entry=site-delta, fault=dict(instruction=site-delta, address=address, width=access, write=write),
                   mutation=dict(site=site-delta, gp=registers))
    return rows, normal, mutations


def physical(label, folder, execute):
    profile = PROFILES[label]
    path, pin, delta = profile[:3]
    assert sha(path) == pin
    code = _Code(Xbe(path), ".text")
    mapped = {entry: PAIRED_COMPARATORS[entry] if delta else entry for entry in (TIED, SIGNED)}
    roots = {ENTRY-delta, SHORT-delta, *mapped.values()}
    sites = dict()
    for root in roots:
        sites[root] = set(_trace(code, root, roots).code)
    for canonical, count in ((ENTRY,231),(SHORT,50)):
        own = sites[canonical-delta]
        listing = "".join(f"{pc:08x} {code.at(pc).bytes.hex()} {code.at(pc).mnemonic} {code.at(pc).op_str}\n"
                          for pc in sorted(own))
        assert len(own) == count and sha256(listing.encode()).hexdigest() == IMAGES[label][canonical]
    assert code.at(0x32B5BF-delta).operands[0].imm == SHORT-delta
    assert {pc+delta for pc in sites[ENTRY-delta] if code.at(pc).mnemonic == "call" and
            code.at(pc).operands[0].type != 2} == set(CALLS)
    selected = dict(address_map={}, entries={f"{ENTRY-delta:x}": ENTRY-delta},
                    instruction_map={f"{pc:x}": pc for pc in sorted(set.union(*sites.values()))})
    rows, normal, mutations = fixtures(profile, mapped)
    image = "1.1" if delta else "1.5"
    original = execute(dict(image=image, cases=rows), selected, folder / "returns")
    # Replay a genuine frame reaching the original branch without relying on
    # which occurrence of its fallthrough target the seed takes first.
    seed = next(row for row, result in zip(rows, original["cases"], strict=True)
                if row["id"] < normal and 0x32B74A-delta in result["instructions"])
    path_changes = dict(seed, id=len(rows), mutation=dict(site=0x32B74A-delta, gp=[], carry=False))
    paths = execute(dict(image=image, cases=[path_changes]), selected, folder / "changed-flags")
    assert 0x32B74C-delta in paths["cases"][0]["instructions"]
    prefixes, counts = {}, {}
    for request, observed in zip(rows[:normal+mutations], original["cases"][:normal+mutations], strict=True):
        if request["id"] >= normal:
            assert request["mutation"]["site"] in observed["instructions"], (
                request["id"], hex(request["mutation"]["site"]+delta), hex(observed["exit_entry"]+delta))
        if request["id"] < normal and request["keys"] and request["width"]:
            start, width = request["low"]-DATA, request["width"]
            before = bytes.fromhex(request["initial_banks"][1]["hex"])
            after = bytes.fromhex(observed["final_banks"][1]["hex"])
            offsets = range(start, start+width*len(request["keys"]), width)
            prior = [before[offset:offset+width] for offset in offsets]
            result = [after[offset:offset+width] for offset in offsets]
            assert sorted(prior) == sorted(result), (label, request["id"], "damaged payload")
            key_offset = 0 if request["target"] == TIED else 4
            keys = [int.from_bytes(element[key_offset:key_offset+2], "little", signed=True) for element in result]
            if request["target"] == TIED:
                assert keys == sorted(request["keys"], key=lambda n: (n == -1,n)), (label, request["id"], keys)
        for pc in observed["instructions"]:
            counts[pc] = counts.get(pc, 0)+1
            if pc in sites[ENTRY-delta] and pc not in prefixes:
                prefixes[pc] = dict(request, exit_entry=pc, before_repeat=0, id=len(rows)+len(prefixes))
    if 0x32B74C-delta not in prefixes:
        prefixes[0x32B74C-delta] = dict(path_changes, exit_entry=0x32B74C-delta, id=len(rows)+1+len(prefixes))
    for offset, request in enumerate(prefixes.values(), len(rows)+1):
        request["id"] = offset
    assert prefixes.keys() == sites[ENTRY-delta], [hex(pc+delta) for pc in sorted(sites[ENTRY-delta]-prefixes.keys())]
    interrupted = execute(dict(image=image, cases=list(prefixes.values())), selected, folder / "prefixes")
    request = folder / "requests.json"
    request.write_text(json.dumps([*rows,path_changes,*prefixes.values()], separators=(",", ":")))
    return request, original["cases"]+paths["cases"]+interrupted["cases"], dict(image_sha256=pin,
        listing_sha256=IMAGES[label][ENTRY], normal_returns=normal, observer_mutations=mutations+1,
        hardware_faults=len(rows)-normal-mutations, interrupted_prefixes=len(prefixes),
        short_sort_calls=counts[SHORT-delta], comparator_calls={hex(pc): counts[pc] for pc in mapped.values()},
        original_instruction_patches=original["original_instruction_patches"],
        hardware_steps=sum(run["single_stepped_original_instructions"] for run in (original, paths, interrupted)))


def make_driver(scratch):
    source = replace_once(DRIVER.read_text(), '#include "native_tu15_frame_misc_harness.hpp"', '''
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/runtime/native_crt_quick_sort.hpp"
#include "physics/runtime/native_crt_short_sort.hpp"''')
    source = replace_once(source, '            if (mutation.contains("direction"))', '''
            if (mutation.contains("carry"))
                state.flags.cf = mutation.at("carry").get<bool>();
            if (mutation.contains("direction"))''')
    source = replace_once(source, 'native_tu15_crt_string::copy_bounded_bytes<Literal, Image, Stores>(state);', '''
        const auto route = [&](WorldState& child, std::uint32_t target, std::uint32_t site) {
            using namespace native_object_tick_detail::boundary;
            constexpr auto pc = native_crt_image::Addresses<Image>::crt;
            constexpr auto first = Image == SourcePhysicsContactImage::TitleUpdate15 ? 0x26cf00u : 0x269460u;
            constexpr auto second = Image == SourcePhysicsContactImage::TitleUpdate15 ? 0x13b0e0u : 0x139d70u;
            if (site != pc(0x32b512u) && std::ranges::none_of(native_crt_qsort_detail::cmp_sites, [&](auto edge) {
                    return site == pc(edge.call_pc);
                })) throw std::runtime_error("Unexpected native qsort comparator call site");
            Port<WorldState, true, Literal> port{child, nullptr, nullptr, {}};
            auto& g = child.gp;
            auto& flags = child.flags;
            const auto read = [&](auto at, unsigned width = 4u) { return physics_step_detail::r(child.memory, at, width); };
            const auto at = [&](std::uint32_t offset) { port.at(target+offset); };
            if (target == first) {
                at(0); g[eax] = read(g[esp]+4u);
                at(4); child.set(ecx, read(g[eax]+4u,2),2,0);
                at(8); g[edx] = read(g[esp]+8u);
                at(0xc); g[eax] = flags.logic(0u,4);
                at(0xe); flags.minus(g[ecx],read(g[edx]+4u,2),2);
                at(0x12); set_low_byte(g[eax],flags.sf != flags.of);
                at(0x15); g[eax] = g[eax]*2u-1u;
                port.ret(target+0x19u,0);
                return;
            }
            if (target != second) throw std::runtime_error("Unexpected native qsort comparator target");
            at(0); g[eax] = read(g[esp]+4u);
            at(4); child.set(ecx,read(g[eax],2),2,0);
            at(7); flags.minus(g[ecx],0xffffu,2);
            at(0xb); g[edx] = read(g[esp]+8u);
            at(0xf); child.set(eax,read(g[edx],2),2,0);
            at(0x12);
            const auto greater = [&] {
                at(0x19); g[eax] = 1u;
                port.ret(target+0x1eu,0);
            };
            if (flags.zf) {
                at(0x14); flags.minus(g[eax],g[ecx],2);
                at(0x17);
                if (!flags.zf) { greater(); return; }
            } else {
                at(0x1f); flags.minus(g[eax],0xffffu,2);
                at(0x23);
                if (flags.zf) {
                    at(0x25); g[eax] = flags.logic(0xffffffffu,4);
                    port.ret(target+0x28u,0);
                    return;
                }
            }
            at(0x29); flags.minus(g[ecx],g[eax],2);
            at(0x2c);
            if (!flags.zf && flags.sf == flags.of) { greater(); return; }
            at(0x2e); g[edx] = flags.logic(0u,4);
            at(0x30); flags.minus(g[ecx],g[eax],2);
            at(0x33); set_low_byte(g[edx],flags.sf == flags.of);
            at(0x36); g[edx] = flags.increment(g[edx],4,true);
            at(0x37); g[eax] = g[edx];
            port.ret(target+0x39u,0);
        };
        native_crt_quick_sort::run<Literal,Image>(state,route,[&](WorldState& child) {
            native_crt_short_sort::run<Literal,Image>(child,route);
        });''')
    path = scratch / "quick_sort_driver.cpp"
    path.write_text(source)
    return path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report", type=Path, required=True)
    parser.add_argument("--compiler", action="append")
    parser.add_argument("--sanitizers", action="store_true")
    args = parser.parse_args()
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    paths = (HEADER, Path(__file__), DRIVER, *(ROOT / item for item in (
        "src/campaign/native_tu15_crt_qsort.hpp", "src/physics/runtime/native_crt_short_sort.hpp",
        "src/physics/runtime/native_crt_stack_store.hpp", "src/physics/runtime/native_tu15_crt_divide.hpp",
        "tools/validate_native_crt_short_sort.py", "tools/validate_native_crt_bounded_utf16.py",
        "tools/sandbox_first_person_hardware_trace_tu15.cpp", "tools/oracle_sandbox_first_person_hardware_tu15.py")))
    inputs = {str(path.relative_to(ROOT)): sha(path) for path in paths}
    report = dict(passed=False, inputs=inputs, results=[], owned_scratch=str(scratch), retained_large_artifacts=[])
    try:
        report["source_census"] = authenticate()
        def allow_unretired_call(tracer, script):
            tracer, script = custom_carry(tracer, script)
            tracer = replace_once(tracer, 'allow_read_fault&&stores.empty()', 'allow_read_fault')
            return tracer, script
        execute, tracer_sha = hardware_with_input_controls(scratch, customize=allow_unretired_call)
        report["generated_tracer_sha256"] = tracer_sha
        driver = make_driver(scratch)
        report["generated_driver_sha256"] = sha(driver)
        with ThreadPoolExecutor(max_workers=2) as pool:
            work = {label: pool.submit(physical, label, scratch / label, execute) for label in PROFILES}
            corpus = {label: task.result() for label, task in work.items()}
        report["original"] = {label: data[2] for label, data in corpus.items()}
        for compiler in args.compiler or ["g++", "clang++"]:
            binary = scratch / ("quick-sort-" + Path(compiler).name)
            command = [compiler, "-std=c++20", "-O2", "-fno-fast-math", "-ffp-contract=off", "-frounding-math",
                       *[f"-I{ROOT/item}" for item in ("src", "include", "tests")], str(driver), "-o", str(binary)]
            if args.sanitizers:
                command[1:1] = ["-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-fno-omit-frame-pointer"]
            build = subprocess.run(command, capture_output=True, text=True, timeout=320)
            if build.returncode:
                raise ValueError(build.stderr[-7600:])
            report["results"].append(dict(compiler=compiler, command=command,
                profiles={label: compare(binary, label, *data[:2]) for label, data in corpus.items()}))
        assert all(sha(ROOT/path) == value for path,value in inputs.items())
        report["passed"] = True
    except Exception as error:
        report["error"] = repr(error)
        raise
    finally:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2, sort_keys=True) + "\n")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
