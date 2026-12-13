#!/usr/bin/env python3
"""Compare original CRT read routines at a declared kernel/file service boundary."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import random
import subprocess

from oracle_smg_firing_1_1 import PIN, ROOT, Xbe, _Code, _trace
from research_mp_sandbox_update_functions import NEW_DEFAULT, NEW_PIN
from unicorn import UC_ARCH_X86, UC_HOOK_CODE, UC_HOOK_MEM_WRITE, UC_MODE_32, Uc
from unicorn import x86_const as x86


RETURN = 0x63000000
STACK = 0x61200800
BUFFER = 0x61201000
RECORDS = 0x61202000
OUTPUT = 0x61203000
OVERLAPPED = OUTPUT + 32
ERRNO = OUTPUT + 80
DOSERRNO = OUTPUT + 84
GP = tuple(getattr(x86, "UC_X86_REG_" + register)
           for register in ("EAX", "ECX", "EDX", "EBX", "ESP", "EBP", "ESI", "EDI"))

PROFILES = {
    "tu15": (NEW_DEFAULT, NEW_PIN, 0, 0, 0x573740, 0x41b6ac,
             "cfeae89efc2b7f2fb3d200f09fc19f83d9e24391f9a7e7738ba775399a8fa2aa",
             "9758389851b0fb3e0ba698d6fdec3526666e5d8a7fe65a37947e962086890d46"),
    "mappack11": (ROOT/"assets/multiplayer-map-pack/demos/update/Updates/default.xbe.03", PIN,
                 0x3ab0, 0x3b70, 0x56b820, 0x417c0c,
                 "ddb7873654959ce138d339909a4f71a369e530815d38a164bc8a4c4b67b23c13",
                 "b919da21afda28f9293f77658d694673e5f458dd9cf9480ad46f2f105a85f3f9"),
}
HEADER = ROOT/"src/physics/runtime/native_tu15_crt_descriptor_read.hpp"
DRIVER = ROOT/"tests/native_crt_descriptor_read_tests.cpp"


def word(value, size=4):
    return (value % (1 << (8*size))).to_bytes(size, "little")


def service(target, eax, ret_words, writes=()):
    return dict(target=target, eax=eax, ret_words=ret_words, writes=list(writes))


def matrix(profile):
    _, _, xapi, crt, table, read_cell, *_ = profile
    rows = []

    def start(name, descriptor, stack_arguments):
        rng = random.Random(0x33160c + len(rows))
        gp = [rng.getrandbits(32) for _ in GP]
        gp[4] = STACK
        banks = {STACK-512: bytearray(rng.randbytes(576)), BUFFER: bytearray(rng.randbytes(256)),
                 RECORDS: bytearray(128), OUTPUT: bytearray(rng.randbytes(128)),
                 table: bytearray(word(RECORDS)+word(RECORDS)),
                 read_cell-4: bytearray(word(0x800000e9)+word(0x800000db))}
        stack = banks[STACK-512]
        for index,value in enumerate((RETURN, *stack_arguments)):
            at = 512+index*4
            stack[at:at+4] = word(value)
        banks[OUTPUT][40:44] = word(0xdead0001)
        banks[OUTPUT][44:48] = word(0)
        banks[OUTPUT][48:52] = word(4)
        row = dict(name=name, descriptor=descriptor, gp=gp,
                   flags=0x202|(rng.getrandbits(12)&0xcd5), services=[], stop=0)
        return row, banks

    def save(row, banks):
        row["banks"] = [dict(address=address, bytes=list(data)) for address,data in sorted(banks.items())]
        rows.append(row)

    def kernel_read(iosb, buffer, data, status=0, final_status=None):
        writes = [(buffer+offset, 1, byte) for offset,byte in enumerate(data)]
        if final_status is not None or status != 0x103:
            writes += [(iosb, 4, final_status if final_status is not None else status), (iosb+4, 4, len(data))]
        return service(0x800000db,status,8,writes)

    for overlap in (False, True):
        for status in (0, 1, 0x103, 0xc0000011, 0xc0000022, 0x80000005):
            for no_count in ((False,True) if overlap else (False,)):
                row,banks = start(f"xapi-{overlap}-{status:x}-{no_count}",False,
                                  (17,BUFFER,8,0 if no_count else OUTPUT,OVERLAPPED if overlap else 0))
                iosb=OVERLAPPED if overlap else STACK-12
                row["services"].append(kernel_read(iosb,BUFFER,b"abc" if status in (0,1,0x80000005) else b"",status,
                                                     0 if status==0x103 and not overlap else None))
                if not overlap and status==0x103:
                    row["services"].append(service(0x800000e9,0,3))
                needs_status = overlap and status not in (0,1) or not overlap and status in (0xc0000022,0x80000005)
                if needs_status:
                    row["services"].append(service(0x2dbc84-xapi,0x11223344,1))
                save(row,banks)
    row,banks=start("xapi-pending-wait-failed",False,(17,BUFFER,8,OUTPUT,0))
    row["services"]=[kernel_read(STACK-12,BUFFER,b"",0x103),
                     service(0x800000e9,0xc0000022,3),service(0x2dbc84-xapi,0x11223344,1)]
    save(row,banks)
    row, banks = start("xapi-live-output-pointer", False, (17, BUFFER, 8, OUTPUT, 0))
    row.update(feedback_pc=0x2dc143-xapi, feedback_edi=OUTPUT+4)
    row["services"] = [kernel_read(STACK-12, BUFFER, b"abc")]
    save(row, banks)

    routes = (
        ("zero",0,0,0xa,b"",None,0),
        ("already-eof",0x82,8,0xa,b"",None,0),
        ("binary",0x01,8,0xa,b"abcdef",None,0),
        ("line-start",0x81,8,0xa,b"\na\r\nb",None,0),
        ("text-eof",0x81,8,0xa,b"a\x1ab",None,0),
        ("device-eof",0xc1,8,0xa,b"a\x1ab",None,0),
        ("interior-cr",0x81,8,0xa,b"a\rb",None,0),
        ("lf-at-end",0x81,1,0xa,b"\r",b"\n",0),
        ("put-back-lf",0x81,2,0xa,b"a\r",b"\n",0),
        ("put-back-other",0x81,2,0xa,b"a\r",b"b",0),
        ("pipe-cr-lf",0xc1,1,0xa,b"\r",b"\n",0),
        ("pipe-cr-store",0x89,2,0xa,b"a\r",b"b",0),
        ("pipe-cached",0x89,5,0x78,b"def",None,0),
        ("no-trailing-byte",0x81,1,0xa,b"\r",b"",0xc0000011),
        ("trailing-denied",0x81,1,0xa,b"\r",b"",0xc0000022),
    )
    for index,(name,mode,size,saved,data,peek,peek_status) in enumerate(routes):
        descriptor=index&1
        row,banks=start(name,True,(descriptor,BUFFER,size))
        record=banks[RECORDS]
        offset=descriptor*40
        record[offset:offset+6]=word(17)+bytes((mode,saved))
        if size and not mode&2:
            destination=BUFFER+(bool(mode&0x48) and saved!=0xa)
            row["services"].append(kernel_read(STACK-16-4-12-8-24, destination, data))
            if peek is not None:
                row["services"].append(kernel_read(STACK-16-4-12-8-24, STACK-5, peek, peek_status))
                if peek_status==0xc0000022:
                    row["services"] += [service(0x2dbc84-xapi,0x11223344,1),service(0x2dbc2e-xapi,5,0)]
                if name.startswith("put-back"):
                    row["services"].append(service(0x33188e-crt,14,0))
        save(row,banks)
    for status,error in ((0xc0000022,5),(0xc000014b,0x6d),(0xc0000008,6)):
        row,banks=start(f"descriptor-error-{error}",True,(0,BUFFER,8))
        banks[RECORDS][:6]=word(17)+bytes((0x81,0xa))
        row["services"]=[kernel_read(STACK-64, BUFFER, b"",status),
                         service(0x2dbc84-xapi,0x11223344,1),service(0x2dbc2e-xapi,error,0)]
        if error==5:
            row["services"] += [service(0x32f1e5-crt,ERRNO,0),service(0x32f1ee-crt,DOSERRNO,0)]
        elif error!=0x6d:
            row["services"].append(service(0x32f1f7-crt,ERRNO,0,[(ERRNO,4,9),(DOSERRNO,4,error)]))
        save(row,banks)
    return rows


def reference(profile):
    path, pin, xapi, crt, _, _, xapi_pin, crt_pin = profile
    if hashlib.sha256(path.read_bytes()).hexdigest() != pin:
        raise ValueError("Wrong original CRT image")
    image = Xbe(path)
    code = _Code(image,".text")
    entries = (0x2dc131-xapi, 0x33160c-crt)
    sites = {}
    for entry,count,listing_pin in zip(entries,(100,167),(xapi_pin,crt_pin),strict=True):
        body = _trace(code,entry,{entry})
        listing = "".join(f"{pc:x} {code.at(pc).bytes.hex()} {code.at(pc).mnemonic} {code.at(pc).op_str}\n"
                          for pc in sorted(body.code))
        if len(body.code)!=count or hashlib.sha256(listing.encode()).hexdigest()!=listing_pin:
            raise ValueError("Complete original CRT read body changed")
        sites.update({pc:code.at(pc) for pc in body.code})
    rows=matrix(profile)
    vm=Uc(UC_ARCH_X86,UC_MODE_32)
    vm.mem_map(0x10000,0x7f0000)
    for section in image.sections:
        vm.mem_write(section.va,image.section_bytes(section))
    for begin,size in ((STACK&~4095,0x4000),(RETURN,4096),(0x80000000,4096)):
        vm.mem_map(begin,size)
    vm.mem_write(0x800000db,b"\x90");vm.mem_write(0x800000e9,b"\x90")
    covered=set()

    def execute(row):
        instructions,writes,calls=[],[],[]
        for bank in row["banks"]:
            vm.mem_write(bank["address"],bytes(bank["bytes"]))
        for register,value in zip(GP,row["gp"],strict=True):
            vm.reg_write(register,value)
        vm.reg_write(x86.UC_X86_REG_EFLAGS,row["flags"])
        index=0

        def on_code(cpu,pc,size,_):
            nonlocal index
            if pc==row["stop"]:
                cpu.emu_stop()
                return
            if pc in sites:
                if cpu.mem_read(pc,size)!=sites[pc].bytes:
                    raise ValueError("Reference code differs from the original image")
                instructions.append(pc)
                if pc == row.get("feedback_pc"):
                    cpu.reg_write(GP[7], row["feedback_edi"])
                return
            reply=row["services"][index]
            if pc!=reply["target"]:
                raise ValueError(f"{row['name']} unexpectedly reached service {pc:x}")
            index+=1
            gp=[cpu.reg_read(reg) for reg in GP]
            eflags=cpu.reg_read(x86.UC_X86_REG_EFLAGS)
            calls.append([instructions[-1],pc,gp,eflags])
            for address,width,value in reply["writes"]:
                cpu.mem_write(address,word(value,width))
            resume=int.from_bytes(cpu.mem_read(gp[4],4),"little")
            cpu.reg_write(GP[0],reply["eax"])
            cpu.reg_write(GP[4],gp[4]+4*(reply["ret_words"]+1))
            cpu.reg_write(x86.UC_X86_REG_EIP,resume)

        def on_write(cpu,_access,address,size,value,_):
            writes.append([cpu.reg_read(x86.UC_X86_REG_EIP),address,
                           cpu.mem_read(address,size).hex(),word(value,size).hex()])

        hooks=(vm.hook_add(UC_HOOK_CODE,on_code),vm.hook_add(UC_HOOK_MEM_WRITE,on_write))
        try:
            vm.emu_start(entries[int(row["descriptor"])],RETURN,count=10000)
        finally:
            for hook in hooks:vm.hook_del(hook)
        if vm.reg_read(x86.UC_X86_REG_EIP)!=(row["stop"] or RETURN):
            raise ValueError("Original CRT did not reach the declared exit: "+row["name"])
        if not row["stop"] and index!=len(row["services"]):
            raise ValueError(f"Unused service in {row['name']}: {index}/{len(row['services'])}")
        covered.update(instructions)
        return dict(gp=[vm.reg_read(reg) for reg in GP],flags=vm.reg_read(x86.UC_X86_REG_EFLAGS),
                    instructions=instructions,stores=writes,calls=calls,
                    banks=[vm.mem_read(bank["address"],len(bank["bytes"])).hex() for bank in row["banks"]])

    expected=[execute(row) for row in rows]
    prefixes={}
    for row,case in zip(rows,expected,strict=True):
        for pc in case["instructions"]:
            prefixes.setdefault(pc,dict(row,stop=pc))
    rows+=list(prefixes.values())
    expected += [execute(row) for row in prefixes.values()]
    return rows,expected,dict(returns=len(rows)-len(prefixes),prefixes=len(prefixes),
        covered_sites=len(covered),uncovered_sites=[hex(pc) for pc in sorted(sites.keys()-covered)],
        original_image_sha256=pin,listing_sha256=[xapi_pin,crt_pin])


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report",type=Path,required=True)
    parser.add_argument("--compiler",action="append")
    parser.add_argument("--sanitizers",action="store_true")
    args=parser.parse_args()
    scratch=Path(os.environ["HALO2_TEST_SCRATCH"]).resolve(strict=True)
    report=dict(passed=False,owned_scratch=str(scratch),retained_large_artifacts=[],
                authority="Unchanged original i386 routine bytes under Unicorn with declared service replies",
                source_sha256={str(path.relative_to(ROOT)): hashlib.sha256(path.read_bytes()).hexdigest()
                               for path in (HEADER, DRIVER, Path(__file__).resolve())},
                profiles={},compilers=[])
    try:
        inputs={label:reference(profile) for label,profile in PROFILES.items()}
        for label,(rows,_,data) in inputs.items():
            (scratch/(label+".json")).write_text(json.dumps(rows,separators=(",",":")))
            report["profiles"][label]=data
        for compiler in args.compiler or ("g++","clang++"):
            binary=scratch/Path(compiler).name
            command=[compiler,"-std=c++20","-O2","-fno-fast-math","-ffp-contract=off",
                     *("-I"+str(ROOT/part) for part in ("include","src","tests")),str(DRIVER),"-o",str(binary)]
            if args.sanitizers:
                command[1:1]=["-fsanitize=address,undefined","-fno-omit-frame-pointer"]
            subprocess.run(command,check=True,timeout=180)
            run=dict(compiler=compiler,command=command,comparisons={})
            for label,(rows,expected,_) in inputs.items():
                output=subprocess.check_output([binary,label,scratch/(label+".json")],timeout=120)
                for row,original,variants in zip(rows,expected,json.loads(output),strict=True):
                    for variant,actual in enumerate(variants):
                        if actual!=original:
                            key=next(key for key in original if actual[key]!=original[key])
                            raise ValueError(f"{label} {row['name']} stop {row['stop']:x} variant {variant} "
                                             f"{key}: {str(actual[key])[:900]} != {str(original[key])[:900]}")
                run["comparisons"][label]=2*len(rows)
            report["compilers"].append(run)
        report["passed"]=True
    except Exception as error:
        report["error"]=str(error)
        raise
    finally:
        args.report.parent.mkdir(parents=True,exist_ok=True)
        args.report.write_text(json.dumps(report,indent=2,sort_keys=True)+"\n")
    return 0


if __name__=="__main__":
    raise SystemExit(main())
