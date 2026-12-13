#!/usr/bin/env python3
"""Compare whole narrow parsers using real registered methods and in-memory streams."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shlex
import struct
import subprocess

from generate_crt_float_tu15 import CHARACTER_ENTRIES, ENTRIES
from generate_physics_live_support_tu15 import Function, _descend, _merge_tables
from oracle_smg_firing_1_1 import ROOT, Xbe, _Code, _trace
from validate_native_crt_bounded_utf16 import hardware_with_input_controls
from validate_native_crt_descriptor_mode import PROFILES, buffer_fixture, fixture, sha
from validate_native_crt_parser_float import COPY_TABLES, child_instructions, heap_driver, report_original_boundary
from validate_native_mappack11_crt_float_registration import ABI, DRIVER, RETURN


ENTRY = 0x32D258
STREAM, OUTPUT, FORMAT, ARGS, TEXT, WIDE, COUNT = (0x61300000+n*0x200 for n in range(7))
LISTING = {
    "mappack11": "e7b8454e8c69ce194a0eecd3837bfbbadf1ed452068686ffd74c8a988698a5de",
    "tu15": "19eda73d9c3c063dff432e7021d30993ba687248b9d95f0a3c898e53f48206fd",
}
CALLERS = {
    0x11E0F0: ("death_startup_runtime_generated.cpp", "7c6207d2a7b8030b3dbd4c23eedc459095c481d2dc7f9164fe157072b69614e4"),
    0x1C7E90: ("death_world_scheduler_generated.cpp", "33420dd487285b79268da8eaa0f2a9b205c76d06c67c0bcc3cb7ef9a9fb9f49d"),
}


def emit_callers(scratch):
    bodies = []
    for entry,(name,pin) in CALLERS.items():
        source = (ROOT/"src/gameplay/units"/name).read_text()
        body, = re.findall(r"^\[\[gnu::noinline\]\] static void "
                           rf"run_{entry:x}\(State &s\) \{{.*?^\}}$",source,re.M|re.S)
        assert hashlib.sha256(body.encode()).hexdigest()==pin
        bodies.append(body)
    (scratch/"legacy_narrow_callers.inc").write_text("\n\n".join(bodies)+"\n")


def link_dependencies(build):
    build = build.resolve(strict=True)
    command = ["ninja","-C",str(build),"-t","commands"]
    for target in ("death_startup_native_tests","multiplayer_death_cycle_tests"):
        result = subprocess.run([*command,target],text=True,capture_output=True,timeout=30)
        if not result.returncode:
            commands = result.stdout.splitlines()
            break
    else:
        raise ValueError(f"No configured startup link found in {build}")
    result = []
    link = shlex.split(commands[-1])
    for token in link[link.index("-o")+2:]:
        if token in ("&&",":"):
            continue
        path = build/token
        result.append(str(path) if path.is_file() else token)
    assert any("libhalo2_systems" in token for token in result)
    return result


def physical_cases(label, scratch, binary, run_original, wrapper_mode, fixed_callers=False, linked_startup=False):
    profile = PROFILES[label]
    path, pin, delta, *_ = profile
    assert sha(path) == pin
    image = Xbe(path)
    code = _Code(image,".text")
    entry, end = ENTRY-delta, 0x32D9BF-delta
    parser = Function(entry,entry)
    _descend(code,entry,parser,parser.code,[entry],lambda pc:entry<=pc<end,
             lambda pc:not entry<=pc<end,set())
    _merge_tables(parser)
    original_sites = set(parser.code)
    listing = [[f"{pc:06x}",code.at(pc).bytes.hex(),code.at(pc).mnemonic,code.at(pc).op_str]
               for pc in sorted(original_sites)]
    assert len(original_sites)==607 and parser.tables==[(end,4,8)]
    assert hashlib.sha256(json.dumps(listing).encode()).hexdigest()==LISTING[label]
    wrapper, flush = 0x32BA80-delta, 0x32D0B1-delta
    allowed = {value-delta for value in ENTRIES + tuple(CHARACTER_ENTRIES) +
               (0x32D1CA,0x32D1FD,0x32D221,0x3305B9,0x3322A0,0x32ED91,0x32BA80,0x32D0B1)}
    heap_delta = 0x3ab0 if delta else 0
    allowed.update(value-heap_delta for value in (0x2DB402,0x2DEE89,0x2DD524,0x2DF06A))
    sites = original_sites | {pc for child in allowed for pc in _trace(code,child,allowed).code}
    move = 0x32A990-delta
    move_entries = {move}
    move_data = []
    for canonical, count in COPY_TABLES:
        address = canonical-delta
        data = image.read(address,4*count)
        move_entries.update(struct.unpack(f"<{count}I",data))
        move_data.append((address,data))
    move_sites = {pc for child in move_entries for pc in _trace(code,child,move_entries).code}
    sites |= move_sites
    heap_sites,_ = child_instructions(label,image,code,delta)
    sites |= heap_sites
    entries = dict.fromkeys((entry,wrapper))
    selector = dict(address_map={},entries={f"{site:x}":site for site in entries},instruction_map={f"{site:x}":site for site in sites})
    locale, classes, fallback, point, print_constants, powers = (
        (0x469820,0x41BD38,0x41BDB4,0x41C83C,0x41CC3C,0x469EA0) if delta else
        (0x46E8E0,0x41F7A8,0x41F824,0x4202AC,0x4206AC,0x46EF60))
    table = 0x469BC0 if delta else 0x46EC80
    original_locale = image.read(locale,16)
    classifier, = struct.unpack_from("<I",original_locale)
    assert image.read(table,24)==struct.pack("<6I",*([0x3334E7-delta]*6))
    registered = (0x331E10,0x331ABD,0x331B22,0x331A65,0x331B08,0x331E10)
    image_banks = [(locale,original_locale),(classifier-4,image.read(classifier-4,516)),
                   (classes,image.read(classes,121)),(fallback,image.read(fallback,22)),
                   (end,image.read(end,32)),(point,image.read(point,8)),(print_constants,image.read(print_constants,32)),
                   (powers,image.read(powers,0x300)),(table,struct.pack("<6I",*(pc-delta for pc in registered))),*move_data]
    def word(*values):
        return struct.pack(f"<{len(values)}I",*(value&0xffffffff for value in values))

    records = word(0,0,3,TEXT,6,WIDE,4,0)
    examples = [(b"",()),(b"plain",()),(b"left %-6s right",(TEXT,)),(b"%6s",(TEXT,)),(b"%4S",(WIDE,)),
        (b"%s / %S",(0,0)),(b"%05d",(17,)),(b"%#08x",(42,)),(b"abc%n then %hn",(COUNT,COUNT+4)),
        (b"%c%% %C",(ord('a'),ord('b'))),(b"%.*s|%*s",(2,TEXT,-7,TEXT)),
        (b"%Z and %s",(COUNT+8,TEXT)),(b"%I64d / %I32u",(0xffffffff,0xffffffff,123)),
        (b"%I! %ld %hu",(123,31)),(b"%#o / %#.3o",(5,7)),(b"%Z / %wZ / %c / %C",(COUNT+8,COUNT+16,ord('y'),ord('z'))),
        (b"%u / %#X / %p",(31,0x6b,0x12345)),(b"[%.*s][%.*S][%.0s]",(2,TEXT,2,WIDE,0))]
    for expression,value in ((b"%f",1.5),(b"%.2E",-1.5),(b"%.4g",1.25),(b"%#.0f",3.0),(b"%#g",1.0),(b"%+.17G",-1.2e15)):
        examples.append((expression,struct.unpack("<2I",struct.pack("<d",value))))
    examples.append((b"%d/%s/%#.4g%n",(123,TEXT,*struct.unpack("<2I",struct.pack("<d",1.25)),COUNT)))

    rows = []
    base_cases = [(expression,arguments,256,OUTPUT) for expression,arguments in examples]
    if wrapper_mode:
        base_cases.extend((expression,arguments,capacity,destination)
            for expression,arguments in ((b"",()),(b"Ab9",()),(b"%5s",(TEXT,)),(b"%-5s",(TEXT,)),
                (b"%#.0f",struct.unpack("<2I",struct.pack("<d",3.0))))
            for capacity,destination in ((0,OUTPUT),(1,OUTPUT),(2,OUTPUT),(3,OUTPUT),(4,OUTPUT),(7,OUTPUT),(0,0),(3,0)))
    if fixed_callers:
        allowed.update(CALLERS)
        for caller in CALLERS:
            reaching = _trace(code,caller,allowed)
            assert len(reaching.sites)==1 and reaching.sites[0][1]==wrapper
            sites.update(reaching.code)
        selector["entries"].update({f"{site:x}":site for site in CALLERS})
        selector["instruction_map"].update({f"{site:x}":site for site in sites})
        base_cases = []
    for index,(expression,arguments,capacity,destination) in enumerate(base_cases):
        row = fixture(profile,index,0,0,True)
        row.update(entry=wrapper if wrapper_mode else entry,tu15=not delta,format=expression.decode(),
                   capacity=capacity,native_release=wrapper_mode)
        abi = row["entry_abi"]
        abi["eflags"] &= ~0x400
        stack = abi["gp"][4]
        args = word(RETURN,destination,capacity,FORMAT,ARGS) if wrapper_mode else word(RETURN,STREAM,FORMAT,ARGS)
        banks = [(stack-0x600,bytes(0x600)+args+bytes(16)),
                 (STREAM,word(OUTPUT,capacity,OUTPUT,0x42,7,0,0,0)),(OUTPUT,bytes(256)),(FORMAT,expression+b"\0"),
                 (ARGS,word(*arguments)+bytes(12)),(TEXT,b"abcd\0"),(WIDE,"xyz\0".encode("utf-16-le")),(COUNT,records),
                 *image_banks]
        row["initial_banks"] = [dict(address=address,hex=raw.hex()) for address,raw in banks]
        rows.append(row)
    def add_heap(precision, success, stop):
        index = len(rows)
        row = fixture(profile,index,0,0,True)
        expression = f"%.{precision}e"
        row.update(entry=wrapper if wrapper_mode else entry,tu15=not delta,format=expression,exit_entry=stop,
                   native_release=wrapper_mode)
        abi = row["entry_abi"]
        abi["eflags"] &= ~0x400
        stack = abi["gp"][4]
        heap, free, stream, output = 0x61300000,0x61301000,0x61400000,0x61401000
        format_text, arguments = 0x61402000,0x61403000
        args = word(RETURN,output,1024,format_text,arguments) if wrapper_mode else word(RETURN,stream,format_text,arguments)
        initial = [(stack-0x600,bytes(0x600)+args+bytes(16)),
            (stream,word(output,1024,output,0x42,7,0,0,0)),(output,bytes(1024)),
            (format_text,expression.encode()+b"\0"),(arguments,struct.pack("<d",1.5)+bytes(12)),*image_banks]
        seed = buffer_fixture(profile,index,success)
        abi["fs_base"] = seed["entry_abi"]["fs_base"]
        cells = (min(precision,512)+0x15d+0x1f)>>4
        head = heap+0x180+cells*8
        for bank in seed["initial_banks"]:
            address = bank["address"]
            if address in (seed["entry_abi"]["gp"][4]-512,0x61304000):
                continue
            raw = bytearray.fromhex(bank["hex"])
            if address == heap:
                raw.extend(bytes(0x598-len(raw)))
                for slot in range(1,128):
                    offset = 0x180+slot*8
                    raw[offset:offset+8] = word(heap+offset,heap+offset)
                if success:
                    raw[0x30:0x34] = word(cells)
                    offset = head-heap
                    raw[offset:offset+8] = word(free+8,free+8)
            elif address == free and success:
                raw[:2] = struct.pack("<H",cells)
                raw[8:16] = word(head,head)
                raw.extend(bytes(1024-len(raw)))
                if wrapper_mode:
                    raw[5] = 0x10  # sole free block was the final block of its committed range
            initial.append((address,raw))
        row["initial_banks"] = [dict(address=address,hex=raw.hex()) for address,raw in initial]
        row.update(heap_case=True,allocation=free+16 if success else 0,precision=precision)
        rows.append(row)

    if fixed_callers:
        compatibility = ((b"n:\\savegame%d.bin",(0,)),(b"n:\\savegame%d.bin",(1,)),
            (b"cluster %s",(TEXT,)),(b"%s cluster",(TEXT,)),(b"%s reference",(TEXT,)))
        for caller in CALLERS:
            floating = ((b"%#.3g",struct.unpack("<2I",struct.pack("<d",1.5))),) if not linked_startup else ()
            for expression,arguments in (*compatibility,*floating):
                for cold in (False,) if expression == b"%#.3g" else (False,True):
                    row = fixture(profile,len(rows),0,0,True)
                    row["entry_abi"]["eflags"] &= ~0x400
                    abi = row["entry_abi"]
                    stack = abi["gp"][4]
                    if caller == 0x11E0F0:
                        abi["gp"][6:8] = [OUTPUT,256]
                    row.update(entry=caller,format=expression.decode(),cold_method_table=cold)
                    args = word(RETURN,FORMAT,*arguments)
                    banks = [(stack-0x800,bytes(0x800)+args+bytes(20)),(OUTPUT,bytes(256)),(FORMAT,expression+b"\0"),
                             (TEXT,b"abcd\0"),*image_banks]
                    row["initial_banks"] = [dict(address=address,hex=(image.read(address,len(raw)) if address==table and cold else raw).hex())
                                            for address,raw in banks]
                    rows.append(row)
            for length in (245,246,247,248):
                # "cluster " is eight bytes. Scheduler capacity is exactly
                # 0xFE; the other caller makes EDI-1 equal the same capacity.
                row = fixture(profile,len(rows),0,0,True)
                abi = row["entry_abi"]
                abi["eflags"] &= ~0x400
                stack = abi["gp"][4]
                if caller == 0x11E0F0:
                    abi["gp"][6:8] = [OUTPUT,255]
                row.update(entry=caller,format="cluster %s",cold_method_table=True,text_length=length,
                           exact_or_truncating=True)
                banks = [(stack-0x800,bytes(0x800)+word(RETURN,FORMAT,TEXT)+bytes(20)),(OUTPUT,bytes([0xCC])*256),
                         (FORMAT,b"cluster %s\0"),(TEXT,b"a"*length+b"\0"),*image_banks]
                row["initial_banks"] = [dict(address=address,hex=(image.read(address,len(raw)) if address==table else raw).hex())
                                        for address,raw in banks]
                rows.append(row)
    else:
        for precision in (164,513):
            add_heap(precision,False,RETURN)
            add_heap(precision,True,RETURN if wrapper_mode else 0x32ed91-delta)
            for success in (False,True):
                add_heap(precision,success,0x32d658-delta)
                add_heap(precision,success,0x32d68d-delta)
    reference = run_original(dict(image="1.1" if delta else "1.5",cases=rows),selector,scratch/"original")
    requests = scratch/"requests.json"
    literal = wrapper_mode and bool(delta) and not fixed_callers
    requests.write_text(json.dumps(rows + [dict(row,literal=True) for row in rows] if literal else rows))
    invocation = [str(binary),str(requests)]
    if linked_startup:
        invocation.append(str(scratch/"linked-output.json"))
    native = subprocess.run(invocation,check=True,capture_output=True,timeout=120)
    native_data = Path(invocation[-1]).read_bytes() if linked_startup else native.stdout
    try:
        native_rows = json.loads(native_data)
    except (json.JSONDecodeError,FileNotFoundError):
        raise ValueError(f"Missing linked comparison output. stdout={native.stdout[-300:]!r} stderr={native.stderr[-300:]!r}")
    if literal:
        assert native_rows[:len(rows)] == native_rows[len(rows):]
        native_rows = native_rows[:len(rows)]
    expected_calls = {0x32D68D-delta:(0x331E10-delta,6),0x32D6A8-delta:(0x331A65-delta,6),
                      0x32D6B9-delta:(0x331ABD-delta,6),0x32D653-delta:(0x32CF16-delta,5),
                      0x32D9A0-delta:(0x32ED91-delta,5)}
    observed = set()
    for case, actual in zip(reference["cases"],native_rows,strict=True):
        instructions = case["instructions"]
        observed.update(instructions)
        expected = {key:case["exit"][key] for key in ABI}
        expected.update({key:case[key] for key in ("writes","final_banks")})
        expected["instructions"] = [site-0x3b70 if not delta and site in move_sites else site for site in instructions]
        if not delta:
            expected["writes"] = [dict(store,instruction=store["instruction"]-0x3b70)
                if store["instruction"] in move_sites else store for store in case["writes"]]
        expected.update(faulted=False,children=[] if fixed_callers else [
            dict(site=site,target=expected_calls[site][0],return_address=site+expected_calls[site][1])
            for site in instructions if site in expected_calls])
        for key,value in expected.items():
            if actual[key] != value:
                if key in ("instructions","writes","final_banks"):
                    match = next(((i,b,a) for i,(b,a) in enumerate(zip(actual[key],value)) if b!=a),None)
                    if match:
                        value,actual[key]=(len(value),match[0],str(match[2])[:160]), (len(actual[key]),match[0],str(match[1])[:160])
                    else:
                        value,actual[key]=(len(value),value[-3:]),(len(actual[key]),actual[key][-3:])
                raise ValueError(f"{label} {case['format']} {key}: {actual[key]} != {value}")
        if case.get("heap_case"):
            stop = case["exit_entry"]
            assert 0x32CF16-delta in instructions
            if stop == 0x32D658-delta:
                assert case["exit"]["gp"][0] == case["allocation"]
            elif stop == 0x32D68D-delta:
                stack = bytes.fromhex(case["final_banks"][0]["hex"])
                start = case["final_banks"][0]["address"]
                frame = case["exit"]["gp"][5]
                precision, = struct.unpack_from("<I",stack,frame-8-start)
                assert precision == (min(case["precision"],512) if case["allocation"] else 163)
    if fixed_callers:
        assert {0x11e0ff,0x1c7ead,0x327f10,0x329541} <= observed
        if not linked_startup:
            assert 0x32e2a0 in observed
    else:
        assert set(expected_calls) <= observed
        assert {target for target,_ in expected_calls.values() if target != 0x32ED91-delta} <= observed
    return dict(image_sha256=pin,source_entry=f"{wrapper if wrapper_mode else entry:x}",listing_sha256=LISTING[label],
                complete_calls=sum(row["exit_entry"]==RETURN for row in rows),
                literal_callback_replicas=len(rows) if literal else 0,
                observed_parser_sites=len(observed&original_sites),original_parser_sites=len(original_sites),
                original_steps=reference["single_stepped_original_instructions"],
                genuine_registered_float_method_calls=sum(site in expected_calls and expected_calls[site][1]==6 for case in reference["cases"]
                                                         for site in case["instructions"]),
                genuine_heap_allocator_calls=sum(row.get("heap_case",False) for row in rows),
                heap_success_release_boundaries=sum(row["exit_entry"]==0x32ED91-delta for row in rows),
                heap_success_full_returns=sum(row.get("allocation",0)!=0 and row["exit_entry"]==RETURN for row in rows),
                heap_failure_full_returns=sum(row.get("heap_case",False) and not row["allocation"] and row["exit_entry"]==RETURN for row in rows),
                heap_exact_return_or_method_prefixes=sum(row["exit_entry"] in (0x32D658-delta,0x32D68D-delta) for row in rows),
                actual_flush_calls=sum(case["instructions"].count(flush) for case in reference["cases"]),
                actual_heap_release_calls=sum(case["instructions"].count(0x2DEE89-heap_delta) for case in reference["cases"]),
                fixed_caller_entries=[f"{caller:x}" for caller in CALLERS] if fixed_callers else [],
                fixed_cold_nonfloat_cases=sum(row.get("cold_method_table",False) for row in rows),
                fixed_exact_or_truncating_cases=sum(row.get("exact_or_truncating",False) for row in rows),
                retained_parser_sites=[f"{site:x}" for site in sorted(original_sites-observed)],
                native_output_sha256=hashlib.sha256(native_data).hexdigest())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report",type=Path,required=True)
    parser.add_argument("--compiler",default="g++")
    parser.add_argument("--sanitizers",action="store_true")
    parser.add_argument("--bounded-wrapper",action="store_true")
    parser.add_argument("--fixed-callers",action="store_true")
    parser.add_argument("--linked-startup",type=Path,help="Configured build with the full scoped DeathStartup owner")
    parser.add_argument("--linked-owner-source",type=Path,help="Explicit scratch copy of the startup owner for diagnosis")
    args = parser.parse_args()
    if args.linked_startup and not args.fixed_callers:
        parser.error("--linked-startup requires --fixed-callers")
    if args.linked_owner_source and not args.linked_startup:
        parser.error("--linked-owner-source requires --linked-startup")
    scratch = Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    report = dict(passed=False,owned_scratch=str(scratch),retained_large_artifacts=[],profiles={},
                  standalone_bounded_wrapper=args.bounded_wrapper, configured_startup_link=bool(args.linked_startup),
                  heap_allocator_exercised=not args.fixed_callers, heap_release_exercised=args.bounded_wrapper,
                  stream_flush_exercised=args.bounded_wrapper)
    paths = [DRIVER,Path(__file__),ROOT/"src/physics/runtime/native_tu15_crt_formatter_parser.hpp",
             ROOT/"src/platform/native_mappack11_crt_narrow.hpp",
             ROOT/"src/platform/native_mappack11_crt_startup_format.hpp",
             *sorted((ROOT/"src/physics/runtime").glob("native_tu15_crt_parser_*.hpp"))]
    if args.linked_startup:
        paths.extend(ROOT/path for path in ("src/gameplay/units/death_startup_native.cpp",
                                          "src/runtime/source_runtime_memory.cpp"))
    report["inputs"] = {str(path.relative_to(ROOT)):sha(path) for path in paths}
    try:
        binary = scratch/"parser"
        (scratch/"crt_parser_float_heap.inc").write_text(heap_driver())
        original, tracer_hash = hardware_with_input_controls(scratch,customize=report_original_boundary)
        report["tracer_sha256"] = tracer_hash
        command = [args.compiler,"-std=c++20","-fno-fast-math","-O2","-Isrc","-Iinclude","-Itests",f"-I{scratch}",
                   "-DHALO2_TEST_LEGACY_NARROW_HEAP",str(DRIVER),"-o",str(binary)]
        if args.fixed_callers:
            if args.linked_startup:
                command.insert(1,"-DHALO2_TEST_LEGACY_LINKED_STARTUP")
                command[-2:-2] = [str(args.linked_owner_source or "src/gameplay/units/death_startup_native.cpp"),
                                   "src/runtime/source_runtime_memory.cpp"]
                command.insert(1,"-fuse-ld=lld")
                command.extend(link_dependencies(args.linked_startup))
            else:
                emit_callers(scratch)
                command.insert(1,"-DHALO2_TEST_LEGACY_NARROW_CALLERS")
        if args.sanitizers:
            command[1:1] = ["-fsanitize=address,undefined","-fno-sanitize-recover=all","-fno-omit-frame-pointer"]
        report["compile_command"]=command
        subprocess.run(command,check=True,capture_output=True,text=True,timeout=120)
        for label in ("mappack11",) if args.fixed_callers else ("mappack11","tu15"):
            folder = scratch/label
            folder.mkdir()
            report["profiles"][label] = physical_cases(label,folder,binary,original,args.bounded_wrapper,args.fixed_callers,
                                                       linked_startup=bool(args.linked_startup))
        assert report["inputs"] == {str(path.relative_to(ROOT)):sha(path) for path in paths}
        report["passed"] = True
    except Exception as failure:
        report["error"] = str(failure)
        if getattr(failure,"stderr",None):
            stderr = failure.stderr if isinstance(failure.stderr,str) else failure.stderr.decode(errors="replace")
            report["stderr"] = stderr[-12000:]
        raise
    finally:
        args.report.parent.mkdir(parents=True,exist_ok=True)
        args.report.write_text(json.dumps(report,indent=2)+"\n")


if __name__ == "__main__":
    main()
