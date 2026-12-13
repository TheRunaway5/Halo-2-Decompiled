#!/usr/bin/env python3
"""Check CRT 64-bit word helpers against physical i386."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import random
import signal
import struct
import subprocess

from generate_physics_live_support_tu15 import complete_body
from oracle_sandbox_first_person_hardware_tu15 import execute
from oracle_smg_firing_1_1 import PIN, ROOT, Xbe, _Code
from research_mp_sandbox_update_functions import NEW_DEFAULT, NEW_PIN

HEADER = "src/physics/runtime/native_tu15_crt_divide.hpp"
MULTIPLY_HEADER = "src/physics/runtime/native_tu15_crt_multiply.hpp"
SIGNED_HEADER = "src/physics/runtime/native_tu15_crt_signed_divide.hpp"
CATEGORY_HEADER = "src/physics/runtime/native_tu15_crt_double_category.hpp"
DRIVER = "tests/native_tu15_crt_divide_tests.cpp"
RETURN = 0x63000000
PROFILES = {
    "tu15": (NEW_DEFAULT, NEW_PIN, 0, (
        "74c19c49aa244b6ef8b5277971bd6b89a4304f99251f2c4880f6726e814c3603",
        "67b17a70ee371592deca1d8283c5ed4d04a3941bfafe8e2ace3cd9e79ed2cc57")),
    "mappack11": (ROOT / "assets/multiplayer-map-pack/demos/update/Updates/default.xbe.03", PIN,
        0x3b70, ("87e0e9ba0673ada5103cb22f89d9d94b83e621c8ca22b3b6bdcc7b15ad666366",
                 "64da38937ae79eed1298a5db9f1a95845e0f5bd96073488537e3e378aca4469b")),
}
CATEGORY_PINS = {
    "tu15": "2dd0601bf4c6083ffbf4ac5b6ae9c2d008c70ecd215c6b54cc45666e5c020238",
    "mappack11": "c22ab5e665e662616c7bdd9e5fbc388d6a83d744e7795a40fc09def7c890d4a8",
}
MULTIPLY_PINS = {
    "tu15": "25c5e8aa03016034d43061e9f5b49cf8536ff9da14d2b0629f92382711c6877f",
    "mappack11": "70ef2f00b5ebb59cee6b35f6a69fb562215cacee9820b21d190317e15e578593",
}
SIGNED_PINS = {
    "tu15": "ae8d9d293cf5cbbb6963d62c4d8ab38e5982fdd7363d1b8c8884079f7fab9534",
    "mappack11": "66714ca5b75c0f703ff08c9de396ce3871b461e238c7d59262ae1d55204f89a3",
}
HELPERS = {
    "quotient-remainder": (0x3322a0, 58, (0x3322b3, 0x3322bb, 0x3322eb),
        (0x3322b5, 0x3322bd, 0x3322c5, 0x3322cd, 0x3322ed, 0x3322f3, 0x3322fb)),
    "quotient-only": (0x32ae00, 43, (0x32ae14, 0x32ae1c, 0x32ae3c),
        (0x32ae16, 0x32ae1e, 0x32ae3e, 0x32ae44, 0x32ae4c)),
}


def fixture(index, entry, numerator, divisor):
    rng = random.Random(0x3322A0 + index)
    stack = 0x61200800 + 4 * (index % 8)
    regs = [rng.getrandbits(32) for _ in range(8)]
    regs[4] = stack
    depth = index % 3
    frame = struct.pack("<IQQ", RETURN, numerator, divisor)
    return dict(id=index, entry=entry, exit_entry=RETURN, return_address=RETURN, exit={},
        numerator=numerator, divisor=divisor, action="normal",
        initial_banks=[dict(address=stack-64, hex=(rng.randbytes(64) + frame).hex())],
        entry_abi=dict(gp=regs, eflags=0x202 | (rng.getrandbits(12) & 0xcd5), fs_base=0x61211000,
            mxcsr=0x1f80 | ((index % 4) << 13), x87_control_word=0x37f, x87_status=((8-depth) & 7) << 11,
            x87_tag=(1 << ((8-depth)*2))-1, x87_values=["0000000000000080ff3f", "00000000000000800040"][:depth],
            xmm=[f"{rng.getrandbits(128):032x}" for _ in range(8)]))


def inputs():
    maxword = (1 << 32) - 1
    maxquad = (1 << 64) - 1
    for denom in (1, 2, 3, 31, 1024, 0x80000000, maxword, maxword+1, maxword+2, 1 << 63, maxquad):
        for numerator in (0, 1, denom-1, denom, min(maxquad, denom+1), maxquad):
            yield numerator, denom
    # Product correction via carry, high-word compare, and low-word compare.
    yield 0xfffffffffff12fea, 0x10008fe23
    yield 0x516bd287ca1edfd6, 0x10001b91d
    yield 0xb8c3d17732a40fc1, 0x10003d8fd
    rng = random.Random(0x6110)
    for i in range(40):
        yield rng.getrandbits(64), rng.getrandbits(32 if i & 1 else 64) or 1


ABI_KEYS = ("gp", "eflags", "mxcsr", "x87_control_word", "x87_status", "x87_tag", "x87_values", "xmm")


def category_inputs():
    for sign in (0, 1 << 63):
        for bits in (0, 1, 1 << 51, (1 << 52) - 1, 1 << 52, 0x3ff0000000000000, 0x7fefffffffffffff,
                     0x7ff0000000000000, 0x7ff0000000000001, 0x7ff00000ffffffff, 0x7ff0000100000000,
                     0x7ff7ffffffffffff, 0x7ff8000000000000, 0x7ff8000000000001, 0x7fffffffffffffff):
            yield bits | sign
    rng = random.Random(0x32ebc3)
    for i in range(32):
        bits = rng.getrandbits(64)
        yield bits if i % 2 else bits | 0x7ff0000000000000


def classify_bits(bits):
    if bits & 0x7ff0000000000000 != 0x7ff0000000000000:
        return 0
    if bits & 0xfffffffffffff == 0:
        return 2 if bits >> 63 else 1
    return 3 if bits & (1 << 51) else 4


def verify_category(label, binary, directory):
    directory.mkdir()
    path, pin, delta, _ = PROFILES[label]
    assert sha256(path.read_bytes()).hexdigest() == pin
    entry = 0x32ebc3-delta
    code = _Code(Xbe(path), ".text")
    sites = sorted(complete_body(code, entry).code)
    listing = "".join(f"{pc:08x} {code.at(pc).bytes.hex()} {code.at(pc).mnemonic} {code.at(pc).op_str}\n" for pc in sites)
    assert len(sites) == 37 and sha256(listing.encode()).hexdigest() == CATEGORY_PINS[label]
    selected = dict(address_map={}, entries={f"{entry:x}":entry}, instruction_map={f"{pc:x}":pc for pc in sites})
    image = "1.5" if label == "tu15" else "1.1"
    rows = [dict(fixture(i, entry, bits, 0x89abcdef0526dcba ^ i), category=classify_bits(bits))
            for i,bits in enumerate(category_inputs())]
    returns = execute(dict(image=image,cases=rows),selected,directory/"returns")
    prefixes = {}
    for row, reference in zip(rows, returns["cases"], strict=True):
        for pc in reference["instructions"]:
            if pc not in prefixes:
                prefixes[pc] = dict(row, id=len(rows)+len(prefixes), exit_entry=pc, action="prefix")
    assert set(prefixes) == set(sites), sorted(set(sites)-prefixes.keys())

    # The callback redirects just the unaligned dword read. A second
    # callback restores EBP once that read has executed so the ABI can return.
    mutation_site, restore_site = 0x32ebed-delta, 0x32ebf0-delta
    mutation = dict(rows[0], id=len(rows)+len(prefixes), category=3)
    alternate = 0x61201000
    mutation["initial_banks"] = [*mutation["initial_banks"],
                                 dict(address=alternate+0xe, hex=struct.pack("<I",0xc1237ff8).hex())]
    captured, = execute(dict(image=image,cases=[dict(mutation, exit_entry=mutation_site)]),
                        selected,directory/"before-mutation")["cases"]
    frame = captured["exit"]["gp"][5]
    mutation["read_frame_mutation"] = dict(site=mutation_site, ebp=alternate, restore_site=restore_site, restore_ebp=frame)
    state = dict(captured["exit"], gp=list(captured["exit"]["gp"]), fs_base=mutation["entry_abi"]["fs_base"])
    state["gp"][5] = alternate
    redirected, = execute(dict(image=image,cases=[dict(mutation, entry=mutation_site, exit_entry=restore_site,
        entry_abi=state, initial_banks=captured["final_banks"])]),selected,directory/"one-read")["cases"]
    state = dict(redirected["exit"], gp=list(redirected["exit"]["gp"]), fs_base=mutation["entry_abi"]["fs_base"])
    state["gp"][5] = frame
    resumed, = execute(dict(image=image,cases=[dict(mutation, entry=restore_site, entry_abi=state,
        initial_banks=redirected["final_banks"])]),selected,directory/"after-mutation")["cases"]
    for key in ("instructions","writes"):
        resumed[key] = captured[key]+redirected[key]+resumed[key]

    interrupted = execute(dict(image=image,cases=list(prefixes.values())),selected,directory/"prefixes")
    requests = directory/"requests.json"
    requests.write_text(json.dumps([*rows,*prefixes.values(),mutation],separators=(",", ":")))
    actual = json.loads(subprocess.check_output([binary,label,requests],timeout=90))
    for reference,(raw,literal) in zip([*returns["cases"],*interrupted["cases"],resumed],actual,strict=True):
        context = (label, reference["id"], hex(reference["exit_entry"]))
        assert raw == literal, (context,"callback modes")
        for key in ABI_KEYS:
            assert raw[key] == reference["exit"][key], (context,key,raw[key],reference["exit"][key])
        for key in ("instructions","writes","final_banks"):
            assert raw[key] == reference[key], (context,key)
    return dict(image_sha256=pin, original_entry=hex(entry), original_listing_sha256=CATEGORY_PINS[label],
        original_returns=len(rows), original_prefixes=len(prefixes), original_sites=len(sites),
        live_register_mutations=1, each_callback_mode_native_comparisons=len(actual),
        ordered_full_return_stores=sum(len(row["writes"]) for row in returns["cases"]),
        original_instruction_patches=returns["original_instruction_patches"], backend=returns["oracle_backend"],
        original_instruction_steps=returns["single_stepped_original_instructions"]+
            interrupted["single_stepped_original_instructions"])


def check_hardware_fault(code, pc, gp, directory, number):
    # The shared stop-before oracle captures the original full fault frame.
    # Run the unchanged DIV bytes with that EDX:EAX and divisor in a private
    # i386 process to confirm the fault without changing the shared tracer.
    instruction = code.at(pc)
    assert instruction.mnemonic == "div" and instruction.op_str in ("ecx", "ebx")
    source = directory/f"divide-fault-{number}.s"
    obj = source.with_suffix(".o")
    binary = source.with_suffix("")
    source.write_text(".global _start\n.text\n_start:\n" + "".join(
        f"movl ${gp[index]},%{reg}\n" for index, reg in enumerate(("eax", "ecx", "edx", "ebx"))) +
        ".byte " + ",".join(hex(byte) for byte in instruction.bytes) + "\nmovl $1,%eax\nxorl %ebx,%ebx\nint $0x80\n")
    subprocess.run(["as", "--32", source, "-o", obj], check=True, timeout=15)
    subprocess.run(["ld", "-melf_i386", obj, "-o", binary], check=True, timeout=15)
    status = subprocess.run([binary], timeout=15).returncode
    assert status == -signal.SIGFPE, (hex(pc), status)


def verify(label, binary, directory, helper):
    if helper == "double-category":
        return verify_category(label,binary,directory)
    directory.mkdir()
    path, pin, delta, listing_pins = PROFILES[label]
    if helper == "multiply-low":
        canonical, site_count, fault_sites, flag_sites = 0x32acd0, 19, (), (0x32ace6, 0x32acec, 0x32acf6, 0x32acfe)
        listing_pin = MULTIPLY_PINS[label]
        operands = [(left, right) for left in (0, 1, 0xffffffff, 1 << 32, 0xffffffffffffffff)
                    for right in (0, 1, 0xffffffff, 1 << 32, 0xffffffffffffffff)]
    elif helper == "signed-quotient":
        canonical, site_count, fault_sites = 0x32ae70, 70, (0x32aebb, 0x32aec3, 0x32aee3)
        flag_sites = (0x32aebd, 0x32aec5, 0x32aee5, 0x32aeeb, 0x32aef3, 0x32af11)
        listing_pin = SIGNED_PINS[label]
        values = (1, 2, 0xffffffff, 1 << 32, (1 << 32) + 1, 1 << 62, (1 << 63) - 1, 1 << 63)
        mask = (1 << 64) - 1
        operands = [(sign_a * a & mask, sign_b * b & mask) for a in (0, *values) for b in values
                    for sign_a, sign_b in ((1, 1), (1, -1), (-1, 1), (-1, -1))]
    else:
        canonical, site_count, fault_sites, flag_sites = HELPERS[helper]
        listing_pin = listing_pins[helper == "quotient-only"]
        operands = []
    operands.extend(inputs())
    assert sha256(path.read_bytes()).hexdigest() == pin
    code = _Code(Xbe(path), ".text")
    entry = canonical-delta
    sites = sorted(complete_body(code, entry).code)
    listing = "".join(f"{pa:08x} {code.at(pa).bytes.hex()} {code.at(pa).mnemonic} {code.at(pa).op_str}\n" for pa in sites)
    assert len(sites) == site_count and sha256(listing.encode()).hexdigest() == listing_pin
    selected = dict(address_map={}, entries={f"{entry:x}":entry}, instruction_map={f"{pc:x}":pc for pc in sites})
    image = "1.5" if label == "tu15" else "1.1"
    rows = [fixture(i, entry, a, b) for i, (a,b) in enumerate(operands)]
    returns = execute(dict(image=image,cases=rows), selected, directory/"returns")
    observed = set()
    prefixes = []
    flag_pcs = {pc-delta for pc in flag_sites}
    for row, original in zip(rows, returns["cases"], strict=True):
        for site in original["instructions"]:
            if site not in observed or (site in flag_pcs and row["id"] % 3 == 0):
                prefixes.append(dict(row, id=len(rows)+len(prefixes), exit_entry=site, action="prefix"))
            observed.add(site)
    assert observed == set(sites), sorted(set(sites)-observed)
    faults = []
    divide_fault_inputs = [(0x100000000, 0, None), (0xfffffffffffffffe, 3, 3),
                           (0xffffffffffffffff, 0x100000000, 0xffffffff)]
    for site, (numerator, divisor, edx) in zip(fault_sites, divide_fault_inputs):
        row = fixture(len(rows)+len(prefixes)+len(faults), entry, numerator, divisor)
        row.update(exit_entry=site-delta, action="fault")
        if edx is not None:
            row["fault_edx"] = edx
        faults.append(row)
    interrupted = execute(dict(image=image,cases=[*prefixes,*faults]), selected, directory/"prefixes")
    all_original = returns["cases"] + interrupted["cases"]
    requests = directory/"requests.json"
    requests.write_text(json.dumps([*rows,*prefixes,*faults],separators=(",", ":")))
    actual = json.loads(subprocess.check_output([binary,label,requests],timeout=90))
    for reference, (raw,literal) in zip(all_original, actual, strict=True):
        context = (label, reference["id"], hex(reference["exit_entry"]))
        assert raw == literal, (context, "callback modes")
        gp = reference["exit"]["gp"]
        source_sites = reference["instructions"]
        if reference["action"] == "fault":
            source_sites = [*source_sites, reference["exit_entry"]]
            if "fault_edx" in reference:
                gp[2] = reference["fault_edx"]
            divide_register = ("eax", "ecx", "edx", "ebx").index(code.at(reference["exit_entry"]).op_str)
            assert gp[2] >= gp[divide_register], (context, "invalid divide-fault fixture")
            check_hardware_fault(code, reference["exit_entry"], gp, directory, reference["id"])
        for key in ABI_KEYS:
            assert raw[key] == reference["exit"][key], (context, key, raw[key], reference["exit"][key])
        assert raw["instructions"] == source_sites, (context, "instruction sequence")
        for key in ("writes", "final_banks"):
            assert raw[key] == reference[key], (context, key)
    return dict(image_sha256=pin, original_entry=hex(entry), original_listing_sha256=listing_pin,
        original_returns=len(rows), original_prefixes=len(prefixes), all_original_sites=len(sites),
        verified_before_divide_faults=len(faults), original_div_instructions_raising_sigfpe=len(faults),
        each_callback_mode_native_comparisons=len(actual), undefined_flag_packets_compared=True,
        original_instruction_patches=returns["original_instruction_patches"], backend=returns["oracle_backend"],
        original_instruction_steps=returns["single_stepped_original_instructions"]+
            interrupted["single_stepped_original_instructions"])


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--compiler", default="g++")
    p.add_argument("--sanitizers", action="store_true")
    p.add_argument("--helper", choices=(*HELPERS, "multiply-low", "signed-quotient", "double-category"),
                   default="quotient-remainder")
    p.add_argument("--report", required=True, type=Path)
    args = p.parse_args()
    if "HALO2_TEST_SCRATCH" not in os.environ:
        p.error("Run through tools/run_test.py")
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"])
    binary = scratch/"native-crt-divide"
    command = [args.compiler, "-std=c++20", "-O2", "-fno-fast-math", "-Isrc", "-Iinclude", "-Itests",
               DRIVER, "-o", str(binary)]
    if args.sanitizers:
        command += ["-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-fno-omit-frame-pointer"]
    outcome = dict(passed=False, helper=args.helper, owned_scratch=str(scratch), retained_large_artifacts=[], compile_command=command,
        source_sha256={name:sha256((ROOT/name).read_bytes()).hexdigest() for name in (
            HEADER, MULTIPLY_HEADER, SIGNED_HEADER, CATEGORY_HEADER, DRIVER, str(Path(__file__).relative_to(ROOT)),
            "tools/oracle_sandbox_first_person_hardware_tu15.py",
            "src/physics/runtime/physics_world_runtime_internal.hpp", "tests/native_tu15_frame_misc_harness.hpp")})
    args.report.parent.mkdir(parents=True, exist_ok=True)
    try:
        built = subprocess.run(command, capture_output=True, text=True, timeout=180, cwd=ROOT)
        if built.returncode:
            outcome["compiler_diagnostics"] = built.stderr[-4000:]
            print(outcome["compiler_diagnostics"])
            built.check_returncode()
        with ThreadPoolExecutor(2) as pool:
            jobs = {label:pool.submit(verify,label,binary,scratch/label,args.helper) for label in PROFILES}
            outcome["images"] = {label:job.result() for label,job in jobs.items()}
        outcome["passed"] = True
    except BaseException as error:
        outcome["error"] = repr(error)
        raise
    finally:
        args.report.write_text(json.dumps(outcome, indent=2, sort_keys=True)+"\n")


if __name__ == "__main__":
    main()
