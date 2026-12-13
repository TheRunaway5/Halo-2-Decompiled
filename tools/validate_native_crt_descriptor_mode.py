#!/usr/bin/env python3
"""Compare native CRT routines with both unchanged i386 images."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
import os
from pathlib import Path
import random
import subprocess

from oracle_sandbox_first_person_hardware_tu15 import execute
from oracle_smg_firing_1_1 import PIN, ROOT, Xbe, _Code, _trace
from research_mp_sandbox_update_functions import NEW_DEFAULT, NEW_PIN

HEADER = ROOT / "src/physics/runtime/native_tu15_crt_descriptor_mode.hpp"
CHARACTER = ROOT / "src/physics/runtime/native_tu15_crt_character_conversion.hpp"
STREAM_BUFFER = ROOT / "src/physics/runtime/native_tu15_crt_stream_buffer.hpp"
HEAP = ROOT / "include/halo2/detail/native_world_heap_allocation.hpp"
CRT_ALLOCATION = ROOT / "include/halo2/detail/native_crt_allocation.hpp"
STARTUP = ROOT / "include/halo2/detail/native_process_startup.hpp"
DRIVER = ROOT / "tests/native_tu15_crt_descriptor_mode_tests.cpp"
RETURN = 0x63000000
PROFILES = {
    "tu15": (
        NEW_DEFAULT, NEW_PIN, 0, 0x573740, 0x573840, 0x48C920,
        "a6faada88a68f9b73fc65c05082cbb0d8ffc26c3fdcbe4d8a0a5cdaa45a09b28",
    ),
    "mappack11": (
        ROOT / "assets/multiplayer-map-pack/demos/update/Updates/default.xbe.03",
        PIN, 0x3B70, 0x56B820, 0x56B920, 0x487620,
        "9b8a35d5c8c2cf831752a42903f978697a5f06e5509b98607222b6cc98ffab15",
    ),
}
CHARACTER_PINS = {
    "tu15": "2c1e8ae8c7dd0851b9774287b1766e6c28ffe065c530b301702012c7b4d63486",
    "mappack11": "7cd1af6af70f311823b7aac9459d1c5443482fe4c3c0cbdce5e842f92769beb5",
}
BUFFER_PINS = {
    "tu15": (
        "588c24d7c8963b4f5d24ebe62857aae15b5f632dda22a31d577cc68757b6ccc8",
        "2bea4f265c6017c27c11412a79a9f4b4fd467f6c5662ee034594e34b090bb37e",
        "73b63c8e4da8745e8a8afe25b84005c802b6cfea638f2c09fe4b3f964726f9ce",
        "27fe317ef313993e83585506b0fd7e08a9c63f0422c1ed5695e7557da1bdb0d8",
        "5851cbf73d2e425979a471d6aba46698ff02fdfa3f3fff9263b4971b5051a3ec",
        "53514e95c130f3e2e17e5b5a5c94701748f90303ef91929660adbd2a3f39fb15",
        "d6ea1949e2c56f6aff3c54d920d1a8904e752ba8c6a11651ededc025ce5c0313",
        "8e56b3724cbc226b3b0323fa5d44a7bc50ad7a47907259c41e97eaf71557811c",
        "dfed8feddb80cd725d9190901c5b5bdbda5db1893be2b14cdfd87c5f2d2660b9",
        "993ed02963c78eb3da67b24470a188851fa7bf74ebebf8de6ec4b835dd7d21f0",
    ),
    "mappack11": (
        "ed5a7514c8eef1c66122b38785243deaa715d11cbd25b19967846c12060db335",
        "1190335639ad9f00d832b43984e44b1759603814bcf1b4953c21ae5f2e8f1640",
        "793dea50520dbe4121db4a666ad77caedf3449f61e203655e44e6115498526cc",
        "f95e1e4637f50e2e6e425e32dc5e893d854da50a43a2358f0328a5346d376ee4",
        "d7ca6cdde97a7c46ab3b45c267b15f9e21168fd287f1b72e85bf2b64499e16e1",
        "f22810682db9356f60013328805420ef408505f46acd61eb5ade0811e9f363c6",
        "7fe2f26131aeee7c7ca0868cd26b1e42508933a503e0ac0f6ba0e7e4c5aa56b8",
        "de879d31578b5e3d1306de253b7b5471563e5252c7a803b5d4f7bd82de599d06",
        "f7f7fd4e60d63d2357925da07a6624b6ce476edba022cb219e35ac5b77c59d8f",
        "a2a1984a01440013143d2939ea4b0f510e458d4a956271596e9b1ec7f4413d54",
    ),
}


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def fixture(profile, n, mode, initial_mode, character):
    _, _, delta, table, context, index, _ = profile
    random_state = random.Random(0x333DA7 + n)
    stack, fs, thread, tls, local, text_row, tls_entries = (
        0x61200800, 0x61201000, 0x61202000, 0x61203000,
        0x61204000, 0x61205000, 0x61206000,
    )
    descriptor = [0, 31, 32, 63, 0x7FF, -1][n % 6]
    flag_address = text_row + (descriptor & 31) * 40 + 4
    table_slot = table + (descriptor >> 5) * 4
    banks = []

    def bank(address, size, data=None):
        if data is None:
            data = bytearray(random_state.randbytes(size))
        banks.append({"address": address, "hex": data.hex()})

    def word(value):
        return (value & 0xffffffff).to_bytes(4, "little")

    def words(*values):
        return b"".join(word(value) for value in values)

    bank(stack - 32, 32)
    if character:
        # Preserve one-byte store boundaries, including the cdecl argument
        # alias and the earliest NULL destination short-circuit.
        output = 0 if initial_mode == 0 else stack + 8 if initial_mode == 1 else text_row
        bank(stack, 12, words(RETURN, output, mode))
        bank(text_row, 8)
    else:
        bank(stack, 12, words(RETURN, descriptor, mode))
        bank(table_slot, 4, word(text_row))
        bank(flag_address, 1, bytes([initial_mode]))
    bank(fs + 4, 4, word(tls_entries))
    bank(fs + 0x24, 8, words(n & 1, thread))
    bank(thread + 0x28, 4, word(n & 1))
    bank(index, 4, word(3))
    bank(tls_entries + 12, 4, word(tls))
    bank(tls + 12, 4, word(local))
    bank(context, 4, word(local))
    bank(local + 8, 4)

    initial = [random_state.getrandbits(32) for _ in range(8)]
    initial[4] = stack
    depth = n % 3
    return dict(
        id=n, entry=(0x3305B9 if character else 0x333DA7)-delta, exit_entry=RETURN, return_address=RETURN,
        exit={}, initial_banks=banks,
        entry_abi=dict(
            gp=initial, eflags=0x202 | (random_state.getrandbits(12) & 0xCD5),
            fs_base=fs, mxcsr=0x1F80 | ((n % 4) << 13), x87_control_word=0x37F,
            x87_status=((8-depth) & 7) << 11, x87_tag=((1 << ((8-depth)*2))-1),
            x87_values=["0000000000000080ff3f", "00000000000000800040"][:depth],
            xmm=[f"{random_state.getrandbits(128):032x}" for _ in range(8)],
        ),
    )


def run_original(label, folder, mode):
    if mode == "stream-buffer":
        return run_buffer_original(label, folder)
    character = mode == "character"
    profile = PROFILES[label]
    path, pin, delta = profile[:3]
    assert sha(path) == pin
    code = _Code(Xbe(path), ".text")
    entries = tuple(pc-delta for pc in ((0x3305B9 if character else 0x333DA7), 0x32F1E5, 0x330179))
    root = entries[0]
    owners = {entry: _trace(code, entry, set(entries)).code for entry in entries}
    sites = {pc for body in owners.values() for pc in body}
    listing = "".join(f"{pc:x} {code.at(pc).bytes.hex()} {code.at(pc).mnemonic} {code.at(pc).op_str}\n"
                      for pc in sorted(owners[root]))
    listing_pin = CHARACTER_PINS[label] if character else profile[-1]
    assert len(owners[root]) == (16 if character else 34)
    assert hashlib.sha256(listing.encode()).hexdigest() == listing_pin
    selected = dict(address_map={}, entries={f"{root:x}":root},
                    instruction_map={f"{pc:x}":pc for pc in sorted(sites)})
    modes = (0, 1, 0x7f, 0x80, 0xff, 0x100, 0xff00, 0xffff, 0xffff00ff, 0xffffffff) if character else (
        0x8000, 0x4000, 0, 0xC000, 0x8001, 0xffffffff)
    rows = [fixture(profile, n, mode, sign_mode, character)
            for n, (mode, sign_mode) in enumerate((mode, sign_mode)
                for mode in modes for sign_mode in (0, 1, 0x2e, 0x7f, 0x80, 0x81, 0xae, 0xff))]
    image = "1.5" if label == "tu15" else "1.1"
    completed = execute(dict(image=image, cases=rows), selected, folder / "returns")
    # Stop before every reached original PC with that exact seed the first
    # time. The physical observer executes the unchanged child on invalid
    # mode, through the global and TLS errno context routes.
    initial_rows = {row["id"]: row for row in rows}
    prefixes = {}
    for case in completed["cases"]:
        for pc in case["instructions"]:
            if pc not in prefixes:
                prefixes[pc] = dict(initial_rows[case["id"]], exit_entry=pc, id=len(rows)+len(prefixes))
    assert set(owners[root]) <= prefixes.keys()
    interrupted = execute(dict(image=image, cases=list(prefixes.values())), selected, folder / "prefixes")
    corpus = completed["cases"] + interrupted["cases"]
    request = folder / "requests.json"
    request.write_text(json.dumps(rows+list(prefixes.values()), separators=(",",":")))
    authority = {
        "image_sha256": pin, "listing_sha256": listing_pin, "native_entry": hex(root),
        "errno_accessor": hex(entries[1]), "thread_context": hex(entries[2]),
        "returns": len(rows), "interrupted_prefixes": len(prefixes),
        "root_sites": len(owners[root]), "observed_sites": len(prefixes),
        "original_instruction_patches": completed["original_instruction_patches"],
        "original_instruction_count": (completed["single_stepped_original_instructions"] +
                                       interrupted["single_stepped_original_instructions"]),
        "reference_backend": completed["oracle_backend"],
        "hardware_tool_sha256": completed["hardware_tool_sha256"],
        "trace_observer_sha256": completed["trace_observer_sha256"],
    }
    return request, corpus, authority


def buffer_fixture(profile, number, success):
    # Retain heap/CRT inputs directly. The success path takes one existing
    # sorted-list block. The failure path has no virtual-heap capability, so
    # it returns zero without an imported call. Both run the real allocator.
    _, _, delta, *_ = profile
    image_address = lambda later, earlier: earlier if delta else later
    heap, free, stream, thread = 0x61300000, 0x61301000, 0x61304000, 0x61305000
    row = fixture(profile, number, 0, 0, True)
    abi = row["entry_abi"]
    sp, fs = abi["gp"][4], abi["fs_base"]
    banks = []
    rng = random.Random(0x3305e4 + number)

    def integer(value, width=4):
        return value.to_bytes(width, "little")

    def bank(address, contents):
        banks.append({"address": address, "hex": contents.hex()})

    stack = bytearray(rng.randbytes(520))
    stack[512:520] = integer(RETURN) + integer(stream)
    bank(sp - 512, stack)
    bank(fs, integer(0xffffffff))
    bank(fs + 0x20, integer(thread))
    bank(thread + 0x250, integer(0))
    bank(image_address(0x48d540, 0x488240), integer(
        (0, 1, 0xffffffff, 0x7fffffff, 0x80000000, 0x12345678)[number % 6]))
    bank(image_address(0x48d6f8, 0x4883f8), integer(number & 1))
    bank(image_address(0x48d4fc, 0x4881fc), integer(0))
    bank(image_address(0x573720, 0x56b800), integer(number & 1))
    bank(image_address(0x56ee28, 0x566f08), integer(heap))
    bank(stream, rng.randbytes(0x1c))
    header = bytearray(0x188)
    header[0x18:0x1c] = integer(1)
    header[0x1c:0x20] = integer(0x200 if success else 0)
    header[0x30:0x34] = integer(0x101 if success else 0)
    head = heap + 0x180
    head_link = free + 8 if success else head
    header[0x180:0x188] = integer(head_link) * 2
    bank(heap, header)
    # The successful block is exactly (0x1000 + 0x1f) & ~0xf bytes.
    if success:
        block = bytearray(16)
        block[:2] = integer(0x101, 2)
        block[5] = 0x10 if number & 1 else 0
        block[8:16] = integer(head) * 2
        bank(free, block)
    row.update(entry=0x3305e4-delta, initial_banks=banks,
               expected_buffer=free+16 if success else stream+0x14, allocated=success)
    return row


def run_buffer_original(label, folder):
    path, pin, delta, *_ = PROFILES[label]
    assert sha(path) == pin
    heap_delta = 0x3ab0 if delta else 0
    entries = (0x3305e4-delta, 0x32cf16-delta, 0x32ceea-delta, 0x32cec3-delta,
               0x32cf28-delta, 0x2db419-heap_delta, 0x2de70e-heap_delta,
               0x32a6e4-delta, 0x32a71f-delta, 0x2dee76-heap_delta)
    counts = (19, 6, 16, 14, 13, 2, 563, 19, 9, 5)
    root = entries[0]
    code = _Code(Xbe(path), ".text")
    bodies = {entry: _trace(code, entry, set(entries)).code for entry in entries}
    pinned = {}
    for entry, count, expected in zip(entries, counts, BUFFER_PINS[label], strict=True):
        listing = "".join(f"{pc:08x} {code.at(pc).bytes.hex()} {code.at(pc).mnemonic} {code.at(pc).op_str}\n"
                          for pc in sorted(bodies[entry]))
        observed = hashlib.sha256(listing.encode()).hexdigest()
        assert len(bodies[entry]) == count and observed == expected
        pinned[f"{entry:08x}"] = dict(sites=count, listing_sha256=observed)
    sites = {pc for body in bodies.values() for pc in body}
    selected = dict(address_map={}, entries={f"{root:x}":root},
                    instruction_map={f"{pc:x}":pc for pc in sorted(sites)})
    rows = [buffer_fixture(PROFILES[label], number, success)
            for number, success in enumerate([True] * 12 + [False] * 12)]
    image = "1.5" if label == "tu15" else "1.1"
    returns = execute(dict(image=image, cases=rows), selected, folder / "returns")
    prefixes = {}
    for case in returns["cases"]:
        assert case["exit"]["gp"][0] == case["expected_buffer"]
        for pc in case["instructions"]:
            if pc in bodies[root] and pc not in prefixes:
                prefixes[pc] = dict(rows[case["id"]], exit_entry=pc, id=len(rows)+len(prefixes))
    assert set(prefixes) == set(bodies[root])
    interrupted = execute(dict(image=image, cases=list(prefixes.values())), selected, folder / "prefixes")
    corpus = returns["cases"] + interrupted["cases"]
    request = folder / "requests.json"
    request.write_text(json.dumps(rows+list(prefixes.values()), separators=(",",":")))
    return request, corpus, dict(
        image_sha256=pin, native_entry=hex(root), allocator=hex(entries[1]),
        authenticated_bodies=pinned, returns=len(rows), heap_buffers=12, inline_buffers=12,
        interrupted_prefixes=len(prefixes), root_sites=len(prefixes),
        observed_sites=len({pc for case in corpus for pc in case["instructions"]}),
        original_instruction_patches=returns["original_instruction_patches"],
        original_instruction_count=returns["single_stepped_original_instructions"]+
            interrupted["single_stepped_original_instructions"],
        reference_backend=returns["oracle_backend"], hardware_tool_sha256=returns["hardware_tool_sha256"],
        trace_observer_sha256=returns["trace_observer_sha256"])


def verify(binary, label, mode, request, expected):
    output = subprocess.check_output([str(binary), label, str(request), mode], timeout=90)
    native = json.loads(output)
    for case, pair in zip(expected, native, strict=True):
        if pair[0] != pair[1]:
            raise ValueError(f"Raw and literal callbacks differ in {label} case {case['id']}")
        actual = pair[0]
        for key in ("gp", "eflags", "mxcsr", "x87_control_word", "x87_status", "x87_values", "xmm"):
            if actual[key] != case["exit"][key]:
                raise ValueError(f"{label} case {case['id']} stop {case['exit_entry']:x} {key}: "
                                 f"native {actual[key]} != original {case['exit'][key]}")
        for key in ("instructions", "writes", "final_banks"):
            if actual[key] != case[key]:
                raise ValueError(f"{label} case {case['id']} {key} differs")
        delta = PROFILES[label][2]
        site, target = {"character": (0x3305cf,0x32f1e5), "descriptor": (0x333e03,0x32f1e5),
                        "stream-buffer": (0x3305ef,0x32cf16)}[mode]
        children = [target-delta] if (site-delta) in case["instructions"] else []
        if actual["children"] != children:
            raise ValueError(f"{label} case {case['id']} authenticated child differs")
    return dict(comparisons=2*len(expected), stream_sha256=hashlib.sha256(output).hexdigest())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report", type=Path, required=True)
    parser.add_argument("--compiler", action="append")
    parser.add_argument("--sanitizers", action="store_true")
    parser.add_argument("--mode", choices=("character","descriptor","stream-buffer"), default="descriptor")
    args = parser.parse_args()
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    inputs = (HEADER, CHARACTER, STREAM_BUFFER, HEAP, CRT_ALLOCATION, STARTUP, DRIVER, Path(__file__))
    report = dict(passed=False, mode=args.mode, owned_scratch=str(scratch), retained_large_artifacts=[],
                  inputs={str(path.relative_to(ROOT)):sha(path) for path in inputs},
                  original={}, results=[])
    try:
        with ThreadPoolExecutor(max_workers=2) as pool:
            jobs = {label:pool.submit(run_original,label,scratch/label,args.mode) for label in PROFILES}
            results = {label:job.result() for label,job in jobs.items()}
        report["original"] = {label:value[2] for label,value in results.items()}
        for compiler in (args.compiler or ["g++","clang++"]):
            binary = scratch / ("descriptor-mode-"+Path(compiler).name)
            command = [compiler, "-std=c++20", "-O2", "-fno-fast-math", "-ffp-contract=off",
                       "-frounding-math", *("-I"+str(ROOT/part) for part in ("src","include","tests")),
                       str(DRIVER), "-o", str(binary)]
            if args.sanitizers:
                command[1:1] = ["-fsanitize=address,undefined", "-fno-omit-frame-pointer"]
            compiled = subprocess.run(command, text=True, capture_output=True, timeout=180)
            if compiled.returncode:
                raise ValueError(compiled.stderr[-7000:])
            report["results"].append({"compiler":compiler,"command":command,"profiles":{
                label:verify(binary,label,args.mode,*value[:2]) for label,value in results.items()}})
        if any(sha(ROOT/path) != digest for path, digest in report["inputs"].items()):
            raise ValueError("CRT proof inputs changed")
        report["passed"] = True
    except Exception as error:
        report["error"] = str(error)
        raise
    finally:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2, sort_keys=True)+"\n")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
