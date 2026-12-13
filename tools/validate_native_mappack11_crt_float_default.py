#!/usr/bin/env python3
"""Compare the complete registered default float formatter with physical i386."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import random
import struct
import subprocess

from generate_crt_float_tu15 import ENTRIES
from oracle_sandbox_first_person_hardware_tu15 import execute
from oracle_smg_firing_1_1 import ROOT, Xbe, _Code, _trace
from validate_native_crt_descriptor_mode import PROFILES, fixture, sha
from validate_native_crt_parser_float import COPY_TABLES
from validate_native_mappack11_crt_float_methods import FLOAT_VALUES
from validate_native_mappack11_crt_float_registration import ABI, DRIVER, RETURN


ROOT_ENTRY, MOVE = 0x331E10, 0x32A990
ROOT_PINS = {
    "tu15": "bbd5cf121d4f218361fa5e57f47e5defbb60208218c2b3d94d37a024c3eb3256",
    "mappack11": "60180858cec60d4a28d12b2b629be000a78d71e45c89a05fe1fdde79c783f5c9",
}
INPUT, OUTPUT = 0x61400000, 0x61500040


def compare_profile(label, scratch, binary):
    profile = PROFILES[label]
    path, pin, delta, *_ = profile
    assert sha(path) == pin
    image = Xbe(path)
    code = _Code(image, ".text")
    entry, move = ROOT_ENTRY - delta, MOVE - delta
    known = {pc-delta for pc in ENTRIES} | {move}
    pending = [entry]
    closures = {}
    while pending:
        pc = pending.pop()
        if pc in closures or pc == move:
            continue
        traced = closures[pc] = _trace(code,pc,known)
        pending.extend(target for _,target,_ in traced.sites)
    assert len(closures) == 17 and sum(len(fn.code) for fn in closures.values()) == 1055
    routine_sites = {site for fn in closures.values() for site in fn.code}
    listing_pins = {}
    for address, body in sorted(closures.items()):
        listing = [[f"{pc:06x}", code.at(pc).bytes.hex(), code.at(pc).mnemonic, code.at(pc).op_str]
                   for pc in sorted(body.code)]
        listing_pins[f"{address:x}"] = hashlib.sha256(json.dumps(listing).encode()).hexdigest()
    assert listing_pins[f"{entry:x}"] == ROOT_PINS[label]

    moves = {move}
    globals_ = []
    for address,count in COPY_TABLES:
        actual = address-delta
        data = image.read(actual,count*4)
        moves.update(struct.unpack(f"<{count}I",data))
        globals_.append((actual,data))
    move_sites = {pc for address in moves for pc in _trace(code,address,moves).code}
    all_sites = routine_sites | move_sites
    assert not routine_sites & move_sites
    selector = dict(address_map={}, entries={f"{entry:x}":entry},
                    instruction_map={f"{pc:x}":pc for pc in all_sites})
    constants = ((0x41C83C,8),(0x41CC3C,32),(0x46982C,1),(0x469EA0,0x300)) if delta else (
                 (0x4202AC,8),(0x4206AC,32),(0x46E8EC,1),(0x46EF60,0x300))
    globals_.extend((address,image.read(address,size)) for address,size in constants)

    rows = []

    def make(fmt, digits, bits, letter=0, *, comma=False):
        n = len(rows)
        row = fixture(profile,n,0,0,True)
        row.update(entry=entry, tu15=not delta, format=fmt, precision=digits, argument=letter)
        abi = row["entry_abi"]
        abi["eflags"] &= ~0x400
        abi["gp"][4] += n & 3
        abi["x87_status"] |= (0x0535,0x4300,0x4709,0x0020)[n % 4]
        stack = abi["gp"][4]
        random_stack = random.Random(n).randbytes(0x300)
        random_output = random.Random(n ^ 0x337f).randbytes(0x300)
        arg_data = struct.pack("<6I", RETURN, INPUT, OUTPUT, fmt, digits&0xffffffff, letter)
        data = [(stack-0x300,random_stack+arg_data),(INPUT,struct.pack("<Q",bits)),(OUTPUT-16,random_output)]
        for address,value in globals_:
            if address in (0x46982C,0x46E8EC) and comma:
                value = b","
            data.append((address,value))
        row["initial_banks"] = [dict(address=address,hex=value.hex()) for address,value in data]
        rows.append(row)

    for fmt in b"efgEFG":
        for index, value in enumerate(FLOAT_VALUES):
            if value not in (0x7FEFFFFFFFFFFFFF,0xFFEFFFFFFFFFFFFF) or fmt != ord('f'):
                make(fmt, (0,1,2,5,17,25)[index % 6], value, int(fmt in b"EFG"))
    for fmt, digits, value, letter in (
        ('e',0,9.9999999999999,0),('f',2,9.9995,0),('g',2,99.9995,0),('G',2,1.234e-20,1),
        ('g',0,0.125,0),('f',-1,1.25,0),('e',-1,2.5,0),('f',32,1.123456789,0),
        ('g',17,1.0e-300,0),('f',2,0.000005,0),('g',2,0.000005,0),('f',3,-0.0,0),
        ('e',3,-625.5,0),('z',2,0.001125,1),('g',64,1.5,0),('E',0,1.2,1),
        ('g',10,0.9999999995,0),('g',10,9.999999995,0)):
        make(ord(fmt),digits,struct.unpack("<Q",struct.pack("<d",value))[0],letter,comma=True)

    def run(requests, name):
        return execute(dict(image="1.1" if delta else "1.5",cases=requests),selector,scratch/name)

    absolute = run(rows,"returns")
    observed = {pc for case in absolute["cases"] for pc in case["instructions"]}
    # Stop in the formatter itself or at the entry of each actual child branch.
    # The second profile normalizes the separate Process memmove cursor, so
    # its independent ownership is checked at actual complete call boundaries.
    prefixes = {}
    stops = set(closures) | set(_trace(code,entry,known).code)
    for case in absolute["cases"]:
        for pc in case["instructions"]:
            if pc in stops and pc not in prefixes:
                prefixes[pc] = dict(rows[case["id"]],id=len(rows)+len(prefixes),exit_entry=pc)
    assert stops <= prefixes.keys(), [hex(pc) for pc in sorted(stops-prefixes.keys())]
    interrupted = run(list(prefixes.values()),"prefixes")
    inputs = scratch/"native-inputs.json"
    inputs.write_text(json.dumps(rows+list(prefixes.values())))
    output = subprocess.run([str(binary),str(inputs)],check=True,capture_output=True,timeout=120)
    calls = {0x331B79-delta:0x331B7E-delta,0x3333BB-delta:0x3333C0-delta}
    for case,actual in zip(absolute["cases"]+interrupted["cases"],json.loads(output.stdout),strict=True):
        authored = case["instructions"]
        expected = {key:case["exit"][key] for key in ABI}
        stores = case["writes"]
        if not delta:
            # The actual fixed Process owner preserves the original legacy
            # observation namespace while reading selected TU1.5 jump tables.
            stores = [dict(store,instruction=store["instruction"]-0x3b70)
                      if store["instruction"] in move_sites else store for store in stores]
        expected.update(instructions=[pc-0x3b70 if not delta and pc in move_sites else pc for pc in authored],
                        writes=stores,final_banks=case["final_banks"],faulted=False,
                        children=[dict(site=pc,target=move,return_address=calls[pc]) for pc in authored if pc in calls])
        for key,value in expected.items():
            if actual[key] != value:
                if key in ("instructions","writes","final_banks"):
                    difference = next(((i,b,a) for i,(b,a) in enumerate(zip(actual[key],value)) if b!=a),None)
                    if difference:
                        value = (len(value),difference[0],str(difference[2])[:300])
                        actual[key] = (len(actual[key]),difference[0],str(difference[1])[:300])
                    else:
                        value, actual[key] = (len(value),value[-3:]), (len(actual[key]),actual[key][-3:])
                raise ValueError(f"{label} case {case['id']} stop {case['exit_entry']:x} {key}: "
                                 f"{actual[key]} != {value}")
    return dict(image_sha256=pin,original_instructions=1055,observed_float_instructions=len(observed & routine_sites),
                observed_memmove_instructions=len(observed & move_sites),engine_provider_count=len(closures),
                real_memmove_calls=sum(pc in calls for case in absolute["cases"] for pc in case["instructions"]),
                exact_direct_root_and_child_prefixes=len(prefixes),complete_calls=len(rows),
                original_steps=absolute["single_stepped_original_instructions"]+interrupted["single_stepped_original_instructions"],
                original_instruction_patches=absolute["original_instruction_patches"],listing_sha256=listing_pins,
                unvisited_addresses=[f"{pc:x}" for pc in sorted(routine_sites-observed)],
                native_output_sha256=hashlib.sha256(output.stdout).hexdigest())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report",type=Path,required=True)
    parser.add_argument("--compiler",default="g++")
    parser.add_argument("--sanitizers",action="store_true")
    args = parser.parse_args()
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    report = dict(passed=False,owned_scratch=str(scratch),retained_large_artifacts=[],profiles={})
    inputs = [DRIVER,Path(__file__),ROOT/"src/platform/native_mappack11_crt_float_format.hpp",
              ROOT/"include/halo2/detail/native_crt_memmove.hpp",
              *sorted((ROOT/"src/platform").glob("native_tu15_crt_float_*.hpp"))]
    report["inputs"] = {str(path.relative_to(ROOT)):sha(path) for path in inputs}
    try:
        binary = scratch/"native-default"
        command = [args.compiler,"-std=c++20","-fno-fast-math","-O2","-Isrc","-Iinclude","-Itests",
                   str(DRIVER),"-o",str(binary)]
        if args.sanitizers:
            command[1:1] = ["-fsanitize=address,undefined","-fno-sanitize-recover=all","-fno-omit-frame-pointer"]
        report["compile_command"] = command
        subprocess.run(command,check=True,capture_output=True,text=True,timeout=120)
        for label in ("mappack11","tu15"):
            folder = scratch/label
            folder.mkdir()
            report["profiles"][label] = compare_profile(label,folder,binary)
        assert report["inputs"] == {str(path.relative_to(ROOT)):sha(path) for path in inputs}
        report["passed"] = True
    except Exception as failure:
        report["error"] = str(failure)
        if getattr(failure,"stderr",None):
            error = failure.stderr if isinstance(failure.stderr,str) else failure.stderr.decode(errors="replace")
            report["stderr"] = error[-12000:]
        raise
    finally:
        args.report.parent.mkdir(parents=True,exist_ok=True)
        args.report.write_text(json.dumps(report,indent=2)+"\n")


if __name__ == "__main__":
    main()
