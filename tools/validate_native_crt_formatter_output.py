#!/usr/bin/env python3
"""Compare the formatter emitters with original i386 execution."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
import os
from pathlib import Path
import random
import re
import subprocess

from native_frame_misc_replacements import body, digest
from oracle_sandbox_first_person_hardware_tu15 import execute
from oracle_smg_firing_1_1 import ROOT, Xbe, _Code, _trace
from validate_native_crt_descriptor_mode import PROFILES, fixture, sha

HEADER = ROOT / "src/physics/runtime/native_tu15_crt_formatter_output.hpp"
FLUSH_HEADER = ROOT / "src/physics/runtime/native_tu15_crt_formatter_flush.hpp"
FATAL_HEADER = ROOT / "src/physics/runtime/native_tu15_crt_missing_float.hpp"
BOUNDED_HEADER = ROOT / "src/physics/runtime/native_tu15_crt_bounded_formatter.hpp"
DRIVER = ROOT / "tests/native_tu15_crt_formatter_output_tests.cpp"
PROVIDER = ROOT / "src/physics/physics_live_support_tu15_generated.cpp"
ENTRIES = (0x32d1ca, 0x32d1fd, 0x32d221, 0x32d0b1)
COUNTS = (23, 16, 23, 105)
FLUSH_SOURCE_PIN = "f1b2560a896524ebc0a3450046cb7a4ef82387617630883d5c7bbe6a2b7b2eff"
LISTING_PINS = {
    "tu15": (
        "0b9e32053e5391ce24116c85980574d2e41ffc888b48e409040ca0ca31f62ae9",
        "c9d69b6d13e41506aca21083f1974e8f2ad2e5163d4093eb26c953b53e03dce6",
        "701475b880a0f75c352716608fec837531f92d60525f9ad7c7f27551966f9b47",
        "0130253ac6995fd878cd707262c6c87c34ffe20428a09f84658142f693b27850",
    ),
    "mappack11": (
        "2c91b1d6257cc429fd52407f7967585158f5297b498391502cb0c7e54a5f7dcf",
        "af854741d87c04bd14dcb4cda6470f2dd2f39fc282464888896c83a36eadc7f6",
        "19eb19e4b2a1abad2e7298140bedd6d33b91fc7fc1176cf9e0014d1a32df3e06",
        "0932bb72ce4cb83f62d9ae3d7a3265fcdeca6c2f0738ea5b069ef641ba0a20e5",
    ),
}
COLD_PINS = {
    "tu15":"c8157eccbdb2c51bdf5f19f39f8192ec2a9726d0e5663be0cb76def22112ab52",
    "mappack11":"9e962d237390421b7f72b3fab135d8c4866a07736081f9cf9b07f51c9b6fad6d",
}
BOUNDED_PINS = {
    "tu15": (
        "06353668c41a43781763a64c38b2fc947830b7955dcac515e9b868350694c586",
        "6c3e8a0a7a38e6234c27e9a578535c6587815c8220ec2ac70a54b9288bee85c2",
    ),
    "mappack11": (
        "912efca63f46f6c007d57488df639d2144f21d0f1d7b6fc158ce306c6fe63923",
        "92b7979f0e8c857ec1d70e3e34d77a484009b7015b892e9a959a7d64494a4121",
    ),
}
PARSER_SOURCE_PIN = "9c966b093f944eac844912db2d533113dbb887ea938d05e33f064da619eea616"
RETURN = 0x63000000
STREAM, BUFFER, COUNTER, INPUT = 0x61301000, 0x61302000, 0x61303000, 0x61304000


def word(value):
    return (value & 0xffffffff).to_bytes(4, "little")


def extract_flush(folder):
    original = body(PROVIDER.read_text(), "32d0b1", complete_cfg=True)
    assert digest(original) == FLUSH_SOURCE_PIN
    source = original[0].replace("static void run_32d0b1(WorldState &s)",
                                 "template<SourcePhysicsContactImage Image>\n"
                                 "void run_original_formatter_flush(WorldState &s)")
    source = re.sub(r"(?<![a-zA-Z0-9_])0x32d[0-1][0-9a-f]{2}u",
                    lambda m: f"image.crt({m[0]})", source)
    source = source.replace(" {\n", " {\n    constexpr native_crt_image::Addresses<Image> image{};\n", 1)
    source = source.replace("0x46ea60u", "image.data(0x46ea60u, 0x4699a0u)")
    (folder / "original_formatter_flush.inc").write_text(source + "\n")


def extract_bounded_parser(folder):
    original = body(PROVIDER.read_text(),"32d258",complete_cfg=True)
    assert digest(original) == PARSER_SOURCE_PIN
    source = original[0].replace("static void run_32d258(WorldState &s)", """
template<SourcePhysicsContactImage Image, class Emit, class Repeat, class Span>
void run_original_formatter_parser(WorldState &s, Emit run_32d1ca,
                                   Repeat run_32d1fd, Span run_32d221)""".strip())
    source = source.replace(" {\n", " {\n    constexpr native_crt_image::Addresses<Image> image{};\n", 1)
    source = re.sub(r"(?<![a-zA-Z0-9_])0x32d[0-9a-f]{3}u",
                    lambda m: f"image.crt({m[0]})",source)
    source = re.sub(r"canonical_branch\((r\(s.memory,.*?\)),s.image\)",
                    r"\1",source)
    source = source.replace("dispatch(s,target,","unexpected_parser_dispatch(s,target,")
    for later,earlier in ((0x41f7a8,0x41bd38),(0x41f7c8,0x41bd58),(0x46e8e0,0x469820),
                          (0x41f82c,0x41bdbc),(0x41f824,0x41bdb4),(0x46ec80,0x469bc0),
                          (0x46ec8c,0x469bcc),(0x46ec84,0x469bc4)):
        source = source.replace(f"0x{later:x}u",f"image.data(0x{later:x}u, 0x{earlier:x}u)")
    (folder/"original_formatter_parser.inc").write_text(source+"\n")


def request(profile, index, entry, count, capacity, flags, initial_count, ch):
    delta = profile[2]
    row = fixture(profile, index, 0, 0, True)
    row["entry"] = entry - delta
    abi = row["entry_abi"]
    sp = abi["gp"][4]
    rng = random.Random(0x32d1ca + index)
    mode = entry - ENTRIES[0]
    stream = STREAM + (4 if index & 1 else 0)
    output = BUFFER + (4 if index & 1 else 0)
    count_only = flags & 0x40 and capacity == 0x7fffffff
    data_base = 0 if count_only else output
    if mode == 0:
        abi["gp"][0] = (abi["gp"][0] & ~0xff) | ch
        abi["gp"][1] = stream
        abi["gp"][6] = COUNTER
        arguments = []
    elif entry == ENTRIES[1]:
        abi["gp"][0] = COUNTER
        arguments = [ch, count, stream]
    else:
        abi["gp"][0], abi["gp"][1], abi["gp"][7] = COUNTER, INPUT, stream
        arguments = [count]
    stack = rng.randbytes(128) + word(RETURN) + b"".join(map(word, arguments)) + rng.randbytes(16)
    row["initial_banks"] = [
        {"address":address, "hex":data.hex()}
        for address, data in (
            (sp-128, stack), (stream, b"".join(map(word, (output, capacity, data_base, flags, -1, 0, 4)))),
            (BUFFER, rng.randbytes(32)), (COUNTER, word(initial_count)), (INPUT, rng.randbytes(16)),
            (0x4699a4 if delta else 0x46ea64, b"\0"),
        )
    ]
    return row


def fixtures(profile):
    rows = []
    for entry in ENTRIES[:3]:
        for count, capacity, flags in (
            (1,1,0), (3,7,2), (2,1,0x42), (1,0x7fffffff,0x40), (4,0x7fffffff,0x40),
            (4,0,0x0a), (3,0,0), (4,0,0x4a),
            (0,3,2), (-1,1,2), (0,0x7fffffff,0x40), (-1,0x7fffffff,0x40),
        ):
            for ch, initial in ((0,0), (0x80,0x7fffffff), (0xff,0xffffffff)):
                rows.append(request(profile, len(rows), entry, count, capacity, flags, initial, ch))
    # The existing before-instruction callback may change the next store's
    # target and live AL. Every preceding instruction is identical.
    old = request(profile, len(rows), ENTRIES[0], 1, 4, 2, 3, 0x41)
    rows.append(old)
    new = request(profile, len(rows), ENTRIES[0], 1, 4, 2, 3, 0x81)
    new.update(entry_abi=json.loads(json.dumps(old["entry_abi"])),
               initial_banks=json.loads(json.dumps(old["initial_banks"])))
    new["entry_abi"]["gp"][0] = (old["entry_abi"]["gp"][0] & ~0xff) | 0x81
    rows.append(new)
    return rows


def original(label, folder):
    path, pin, delta, *_ = PROFILES[label]
    assert sha(path) == pin
    code = _Code(Xbe(path), ".text")
    entries = tuple(e-delta for e in ENTRIES)
    bodies = {entry:_trace(code, entry, set(entries)).code for entry in entries}
    authority = {}
    for entry, count, expected in zip(entries, COUNTS, LISTING_PINS[label], strict=True):
        listing = "".join(f"{pc:08x} {code.at(pc).bytes.hex()} {code.at(pc).mnemonic} {code.at(pc).op_str}\n"
                          for pc in sorted(bodies[entry]))
        assert len(bodies[entry]) == count and hashlib.sha256(listing.encode()).hexdigest() == expected
        authority[f"{entry:08x}"] = dict(sites=count, listing_sha256=expected)
    all_sites = {pc for owner in bodies.values() for pc in owner}
    selected = dict(address_map={}, entries={f"{e:x}":e for e in entries[:3]},
                    instruction_map={f"{p:x}":p for p in sorted(all_sites)})
    rows = fixtures(PROFILES[label])
    image = "1.5" if label == "tu15" else "1.1"
    completed = execute(dict(image=image,cases=rows), selected, folder/"returns")
    prefixes = []
    root_coverage = {}
    for entry in entries[:3]:
        root_sites = set(bodies[entry])
        sites = set()
        for case in completed["cases"]:
            if case["entry"] != entry:
                continue
            for pc in case["instructions"]:
                if pc in sites:
                    continue
                sites.add(pc)
                prefixes.append(dict(rows[case["id"]], exit_entry=pc, id=len(rows)+len(prefixes)))
        assert root_sites <= sites
        root_coverage[f"{entry:x}"] = len(sites)
    stopped = execute(dict(image=image,cases=prefixes), selected, folder/"prefixes")
    corpus = completed["cases"] + stopped["cases"]
    # Original control for the live mutation uses the same input with AL
    # replaced at entry. The original prefix proves AL is unchanged until
    # the byte store; only the store address is redirected in the callback.
    old = rows[-2]
    control = completed["cases"][-1]
    assert control["instructions"] == completed["cases"][-2]["instructions"]
    mutation_site = 0x32d1dd-delta
    mutation = dict(old, id=len(corpus), mutation={
        "site":mutation_site,
        "gp":[[0,control["entry_abi"]["gp"][0]],[2,BUFFER+12]],
    })
    expected = json.loads(json.dumps(control))
    expected["id"] = mutation["id"]
    store = next(event for event in expected["writes"] if event["instruction"] == mutation_site)
    bank = next(row for row in expected["final_banks"] if row["address"] == BUFFER)
    data = bytearray.fromhex(bank["hex"])
    old_offset = store["address"] - BUFFER
    data[old_offset] = int(store["before"],16)
    store["address"], store["before"] = BUFFER+12, f"{data[12]:02x}"
    data[12] = int(store["written"],16)
    bank["hex"] = data.hex()
    expected["exit"]["gp"][2] = BUFFER+12
    requests = folder / "requests.json"
    requests.write_text(json.dumps(rows+prefixes+[mutation],separators=(",",":")))
    report = dict(image_sha256=pin, authenticated_bodies=authority, returns=len(rows),
                  interrupted_prefixes=len(prefixes), covered_sites_per_entry=root_coverage,
                  original_instruction_patches=completed["original_instruction_patches"],
                  hardware_original_steps=completed["single_stepped_original_instructions"]+
                      stopped["single_stepped_original_instructions"],
                  backend=completed["oracle_backend"], live_callback_checks=1,
                  external_flush_dependencies_entered=0, existing_flush_body_executed=True)
    return requests, corpus+[expected], report


def original_cold_prefix(label, folder):
    path, pin, delta, *_ = PROFILES[label]
    assert sha(path) == pin
    code = _Code(Xbe(path), ".text")
    entry, target = 0x3334e7-delta, 0x32ed75-delta
    owner = _trace(code, entry, {entry, target}).code
    listing = "".join(f"{p:08x} {code.at(p).bytes.hex()} {code.at(p).mnemonic} {code.at(p).op_str}\n"
                      for p in sorted(owner))
    assert len(owner) == 4 and hashlib.sha256(listing.encode()).hexdigest() == COLD_PINS[label]
    selected = dict(address_map={}, entries={f"{entry:x}":entry},
                    instruction_map={f"{p:x}":p for p in owner})
    rows = []
    for seed in range(16):
        for stop in (entry, 0x3334e9-delta, target):
            row = request(PROFILES[label],len(rows),ENTRIES[0],1,4,2,seed,0)
            row.update(entry=entry, exit_entry=stop)
            rows.append(row)
    image = "1.5" if label == "tu15" else "1.1"
    observed = execute(dict(image=image,cases=rows),selected,folder/"prefixes")
    for case in observed["cases"]:
        if case["exit_entry"] != target:
            continue
        sp = case["exit"]["gp"][4]
        bank = next(bank for bank in case["final_banks"] if bank["address"]<=sp<bank["address"]+128)
        data = bytes.fromhex(bank["hex"])
        slot = sp-bank["address"]
        resume = int.from_bytes(data[slot:slot+4],"little")
        reason = int.from_bytes(data[slot+4:slot+8],"little")
        assert resume == 0x3334ee-delta and reason == 2
        case["fatal_frame"] = dict(target=target,resume=resume,reason=reason,stack_pointer=sp)
    requests = folder/"requests.json"
    requests.write_text(json.dumps(rows,separators=(",",":")))
    return requests, observed["cases"], dict(
        image_sha256=pin, entry=hex(entry), fatal_owner=hex(target), listing_sha256=COLD_PINS[label],
        authenticated_sites=4, fatal_boundary_frames=16, interrupted_prefixes=32,
        physical_instructions=observed["single_stepped_original_instructions"],
        original_instruction_patches=observed["original_instruction_patches"],
        fatal_owner_executed=False, return_after_fatal_owner_observed=False)


def original_bounded(label, folder):
    path, pin, delta, *_ = PROFILES[label]
    assert sha(path) == pin
    image = Xbe(path)
    code = _Code(image,".text")
    entry, parser = 0x32ba80-delta, 0x32d258-delta
    secondary = tuple(e-delta for e in ENTRIES)
    # The authenticated generated parser preserves its complete original
    # instruction-start map, including the special eight-way state jump.
    lowered = body(PROVIDER.read_text(),"32d258",complete_cfg=True)
    assert digest(lowered)==PARSER_SOURCE_PIN
    parser_sites = {int(p,16)-delta for p in re.findall(r"instruction\((0x[0-9a-f]+)u\)",lowered[0])}
    root_sites = set(_trace(code,entry,{entry,parser,*secondary}).code)
    _pins = []
    for sites,count,expected in zip((root_sites,parser_sites),(36,607),BOUNDED_PINS[label],strict=True):
        listing = "".join(f"{p:08x} {code.at(p).bytes.hex()} {code.at(p).mnemonic} {code.at(p).op_str}\n"
                          for p in sorted(sites))
        assert len(sites)==count and hashlib.sha256(listing.encode()).hexdigest()==expected
        _pins.append(expected)
    sites = root_sites | parser_sites
    for child, count in zip(secondary,COUNTS,strict=True):
        reached = _trace(code,child,{entry,parser,*secondary}).code
        assert len(reached)==count
        sites.update(reached)
    selected = dict(address_map={},entries={f"{entry:x}":entry},
                    instruction_map={f"{p:x}":p for p in sorted(sites)})
    table, locale, locale_table, methods = ((0x41bd58,0x469820,0x41bfd8,0x469bc0) if delta else
                                            (0x41f7c8,0x46e8e0,0x41fa48,0x46ec80))
    fmt, args = 0x61310000, 0x61310100
    data = ((table,89),(0x32d9bf-delta,32),(locale,4),(locale_table,512))
    rows = []
    for name, fmt_bytes, arg, destination, capacities in (
        ("empty",b"",0,BUFFER,(0,1,7)),
        ("literal",b"Ab9",0,BUFFER,(0,1,2,3,4,9)),
        ("count",b"Ab9",0,0,(0,1,3,9)),
        ("percent",b"!%%?",0,BUFFER,(3,4,5,9)),
        ("right-span",b"%5s",INPUT,BUFFER,(1,4,5,6,7)),
        ("left-span",b"%-5s",INPUT,BUFFER,(1,4,5,6,7)),
        ("alternate-float-cold",b"%f",0,BUFFER,(1,9)),
    ):
        for capacity in capacities:
            index = len(rows)
            row = request(PROFILES[label],index,ENTRIES[0],1,4,2,0,0)
            sp = row["entry_abi"]["gp"][4]
            random_stack = random.Random(0x32ba80+index).randbytes(768)
            banks = [bank for bank in row["initial_banks"] if bank["address"] != sp-128]
            banks.extend(dict(address=p,hex=image.read(p,n).hex()) for p,n in data)
            banks.extend((
                dict(address=sp-768,hex=(random_stack + word(RETURN) + word(destination) +
                     word(capacity) + word(fmt) + word(args) + bytes(16)).hex()),
                dict(address=fmt,hex=(fmt_bytes+b"\0").hex()),
                dict(address=args,hex=(word(arg)+word(0)).hex()),
            ))
            next(bank for bank in banks if bank["address"]==INPUT)["hex"]=b"ab\0".hex()
            row.update(entry=entry,initial_banks=banks,name=f"{name}-{capacity}")
            if name=="alternate-float-cold":
                banks.append(dict(address=methods,hex=image.read(methods,24).hex()))
                row["exit_entry"]=0x32d68d-delta
            rows.append(row)
    image_name = "1.5" if label=="tu15" else "1.1"
    complete = execute(dict(image=image_name,cases=rows),selected,folder/"returns")
    prefixes = {}
    for case in complete["cases"]:
        for pc in case["instructions"]:
            if pc in root_sites and pc not in prefixes:
                prefixes[pc] = dict(rows[case["id"]],exit_entry=pc,id=len(rows)+len(prefixes))
    assert set(prefixes)==root_sites
    interrupted = execute(dict(image=image_name,cases=list(prefixes.values())),selected,folder/"prefixes")
    cases = complete["cases"]+interrupted["cases"]
    requests = folder/"requests.json"
    requests.write_text(json.dumps(rows+list(prefixes.values()),separators=(",",":")))
    return requests,cases,dict(
        image_sha256=pin,entry=hex(entry),parser=hex(parser),wrapper_sites=len(root_sites),
        wrapper_listing_sha256=_pins[0],parser_listing_sha256=_pins[1],
        genuine_normal_returns=sum(case["exit_entry"]==RETURN for case in complete["cases"]),
        cold_float_dispatch_boundaries=sum(case["exit_entry"]==0x32d68d-delta for case in complete["cases"]),
        interrupted_wrapper_prefixes=len(prefixes), scope="Native wrapper, flush and emitters through existing parser. "
            "Float cases stop before the cold method call.",
        original_instruction_count=complete["single_stepped_original_instructions"]+
            interrupted["single_stepped_original_instructions"], original_instruction_patches=[])


def compare(binary, label, request_path, expected):
    output = subprocess.check_output([str(binary),label,str(request_path)],timeout=120)
    for original_case, pair in zip(expected,json.loads(output),strict=True):
        if pair[0] != pair[1]:
            raise ValueError(f"Raw and literal differ in {label} case {original_case['id']}")
        if pair[0]["fatal_frame"] != original_case.get("fatal_frame"):
            raise ValueError(f"{label} case {original_case['id']} fatal frame differs")
        for key in ("gp","eflags","mxcsr","x87_control_word","x87_status","x87_values","xmm"):
            if pair[0][key] != original_case["exit"][key]:
                raise ValueError(f"{label} case {original_case['id']} stop {original_case['exit_entry']:x} {key} "
                                 f"{pair[0][key]} != {original_case['exit'][key]}")
        for key in ("instructions","writes","final_banks"):
            if pair[0][key] != original_case[key]:
                differing = next((n for n,(a,b) in enumerate(zip(pair[0][key],original_case[key])) if a != b), -1)
                raise ValueError(f"{label} case {original_case['id']} {key} differs at {differing}")
    return dict(comparisons=2*len(expected), stream_sha256=hashlib.sha256(output).hexdigest())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report", type=Path, required=True)
    parser.add_argument("--compiler", action="append")
    parser.add_argument("--sanitizers", action="store_true")
    parser.add_argument("--native-flush", action="store_true")
    parser.add_argument("--cold-fatal", action="store_true")
    parser.add_argument("--bounded", action="store_true")
    args = parser.parse_args()
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    files = (HEADER, FATAL_HEADER, BOUNDED_HEADER, DRIVER, PROVIDER, Path(__file__))
    if args.native_flush:
        files += (FLUSH_HEADER,)
    inputs = {str(file.relative_to(ROOT)):sha(file) for file in files}
    report = dict(passed=False, owned_scratch=str(scratch), retained_large_artifacts=[],
                  inputs=inputs, existing_flush_body_sha256=FLUSH_SOURCE_PIN, results=[],
                  native_flush=args.native_flush, cold_fatal=args.cold_fatal, bounded=args.bounded)
    try:
        if not args.native_flush:
            extract_flush(scratch)
        if args.bounded:
            extract_bounded_parser(scratch)
        with ThreadPoolExecutor(max_workers=2) as pool:
            authority = original_bounded if args.bounded else original_cold_prefix if args.cold_fatal else original
            tasks = {label:pool.submit(authority,label,scratch/label) for label in PROFILES}
            corpus = {label:task.result() for label,task in tasks.items()}
        report["original"] = {label:value[2] for label,value in corpus.items()}
        for compiler in args.compiler or ["g++","clang++"]:
            binary = scratch / ("formatter-" + Path(compiler).name)
            command = [compiler,"-std=c++20","-O2","-fno-fast-math","-ffp-contract=off","-frounding-math",
                       *(f"-I{p}" for p in (*[ROOT/n for n in ("src","include","tests")],scratch)),
                       str(DRIVER),"-o",str(binary)]
            if args.sanitizers:
                command[1:1] = ["-fsanitize=address,undefined","-fno-omit-frame-pointer"]
            if args.native_flush:
                command[1:1] = ["-DHALO2_TEST_NATIVE_FORMATTER_FLUSH"]
            if args.bounded:
                command[1:1] = ["-DHALO2_TEST_BOUNDED_FORMATTER"]
            compiled = subprocess.run(command,text=True,capture_output=True,timeout=180)
            if compiled.returncode:
                raise ValueError(compiled.stderr[-8000:])
            report["results"].append(dict(compiler=compiler,command=command,profiles={
                label:compare(binary,label,*value[:2]) for label,value in corpus.items()}))
        assert inputs == {file:sha(ROOT/file) for file in inputs}
        report["passed"] = True
    except Exception as error:
        report["error"] = str(error)
        raise
    finally:
        args.report.parent.mkdir(parents=True,exist_ok=True)
        args.report.write_text(json.dumps(report,indent=2,sort_keys=True)+"\n")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
