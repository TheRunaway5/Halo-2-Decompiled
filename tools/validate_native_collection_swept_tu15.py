#!/usr/bin/env python3
"""Check swept points and full 2E5DB0 support against original Xbox TU1.5."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import random
import struct
import subprocess

from validate_native_collection_math_tu15 import ROOT, PIN, SOURCES, fingerprints, physical_original, sha

FIXTURE = r"""
#include "physics/runtime/native_tu15_collection_simplex.hpp"
#include "physics/runtime/native_tu15_raw_x87_scope.hpp"
#include <iostream>

using namespace halo2;
namespace swept = native_collection_simplex;
using Word = std::uint32_t;
int main() try {
    constexpr Word shape=0x61000000, ids=shape+0x200, output=shape+0x300;
    constexpr Word stack=0x600fe000, base=stack+0x800;
    std::array<std::byte,4096> signs, mask, constants, data;
    std::array<std::byte,43> dispatch;
    auto read = [](auto &value) {
        std::cin.read(reinterpret_cast<char *>(&value),sizeof(value));
        if (!std::cin) throw std::logic_error("incomplete swept fixture");
    };
    auto emit = [](auto value) {
        std::cout.write(reinterpret_cast<const char *>(&value),sizeof(value));
    };
    read(signs); read(mask); read(constants); read(dispatch);
    while (std::cin.peek() != EOF) {
        Word count,cw,sw,mx;
        read(count); read(cw); read(sw); read(mx); read(data);
        SourceRuntimeMemory bank;
        using Access = SourceRuntimeMemory::Access;
        bank.mount(shape,data,Access::ReadWrite,"shape data");
        bank.mount(0x41d000,signs,Access::ReadOnly,"box signs");
        bank.mount(0x461000,mask,Access::ReadOnly,"box mask");
        bank.mount(0x46a000,constants,Access::ReadOnly,"comparison threshold");
        bank.mount(0x307988,dispatch,Access::ReadOnly,"lane dispatch");
        std::array<std::byte,4096> stack_data{};
        bank.mount(stack,stack_data,Access::ReadWrite,"arguments");
        const SourcePhysicsContactRecordObserver observer;
        SourcePhysicsWorldRuntimeServices services;
        physics_world_runtime_detail::WorldState state(bank,observer,services,SourcePhysicsContactImage::TitleUpdate15);
        physics_step_detail::FpScope environment({std::uint16_t(cw),mx});
        SourcePhysicsWorldRuntimeAbi abi{};
        abi.x87_status=sw;
        if (!count) {
            read(abi.gp); read(abi.xmm);
            abi.eflags=0x202;
        }
        state.load(abi);
        const swept::Inputs input{bank,bank.view(stack,4096)};
        SourceRuntimeWriteSerial serial(bank,SourceRuntimeWriteSerial::Visibility::CallBoundary);
        if (count) {
            swept::SweptFeatures features;
            if (!features.prepare(input,shape,input.view(ids,8),count)) throw std::logic_error("shape refused");
            const std::array range{SourceRuntimeNativeWriteRange{output,count*16}};
            SourceRuntimeNativeWriteWindow window(bank,range,serial);
            if (!window) throw std::logic_error("window refused");
            native_raw_x87_detail::Scope fp{state};
            features.publish({window},output,count);
        } else {
            native_frame_swept_support::Shape support;
            if (!support.prepare(input,shape,false)) throw std::logic_error("support refused");
            const auto axis = swept::geometry::lanes(swept::load<swept::Vector>(input.view(ids,16)));
            const std::array range{SourceRuntimeNativeWriteRange{base-80,80},
                                   SourceRuntimeNativeWriteRange{output,16}};
            SourceRuntimeNativeWriteWindow window(bank,range,serial);
            if (!window) throw std::logic_error("support window refused");
            native_raw_x87_detail::Scope fp{state};
            swept::Output out{window};
            out.words(base-32,abi.gp[7],abi.gp[6],abi.gp[3],shape,abi.gp[5],0x63000000u,ids,output);
            const auto result=support.support(state,out,{base,ids,output,axis},abi.gp[2]);
            state.gp[0]=result.value;
            state.gp[1]=base-20;
            state.gp[2]=result.extra;
            state.gp[4]=base;
            state.flags.logic((result.value>>8)&0x41u,1);
        }
        std::uint16_t final_control;
        asm volatile("fnstcw %0" : "=m"(final_control));
        emit(Word(final_control)); emit(Word(state.fp.word())); emit(Word(_mm_getcsr()));
        // The reference starts with the return PC and arguments in place.
        emit(Word(serial.load() - (count ? 0 : 3)));
        bank.read(shape,data);
        emit(data);
        if (!count) {
            const auto result=state.save();
            emit(result.gp); emit(result.eflags); emit(result.xmm);
            bank.read(stack,stack_data);
            emit(stack_data);
        }
    }
} catch(const std::exception &e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
"""

SHAPE, STACK, SIGNS = 0x61000000, 0x600FE000, 0x41D000
CHILDREN = (0x3079C0, 0x3070F0, 0x3067D0)
SUPPORT = (0x3077F0, 0x2E7D90, 0x306790)
SPECIAL = (0,1,0x80000000,0x80000001,0x3F800000,0x007FFFFF,0x00800000,
           0x7F800000,0xFF800000,0x7F800123,0xFFC05678,0x7F7FFFFF)
REGIONS = ((STACK,4096),(SHAPE,4096),(SIGNS,4096),(0x461000,4096),(0x46A000,4096))


def samples(image):
    # Use the original signed box corner constants. Child dispatch still
    # executes the genuine virtual method selected by the test's vtable.
    constants = [(at,image.read(at,size)) for at,size in REGIONS[2:]]
    rows = []
    payload = bytearray(b"".join(data for _,data in constants) + image.read(0x307988,43))
    for i in range(432+16):
        rng = random.Random(i)
        features = i < 216
        method = (CHILDREN if features else SUPPORT)[i % 3]
        if i >= 432:
            method = 0x3077F0
        count = 1 + i // 3 % 3 if features else 0
        fp = [0x37F | (i % 4 << 10), 0x4300 | (i & 63), 0x1F80 | (i // 4 % 4 << 13) | (0x8040 if i & 16 else 0)]
        data = bytearray(rng.randbytes(4096))
        if i % 2:
            for at in range(0,0x210,4):
                struct.pack_into('<I',data,at,rng.choice(SPECIAL))
        for at, value in ((0,SHAPE+0x400),(0x30,SHAPE+0x40),(0x40,SHAPE+0x80),
                          (0x70,SHAPE+0x100),(0x74,1+i//3%4),(0x430,0x2E5DB0),
                          (0xB4 if features else 0xB0,method)):
            struct.pack_into('<I',data,at,value)
        for n in range(count):
            index = rng.randrange(16) if method == 0x3079C0 else rng.randrange(2)*16 if method == 0x3070F0 else rng.randrange(8)
            struct.pack_into('<H',data,0x200+2*n,index)
        if i >= 432:
            # The first group establishes zero as the best dot product.
            # All 16 improvement masks, including tied lanes, must then
            # select exactly the vertex returned by the original code.
            mask = i - 432
            struct.pack_into('<I',data,0x74,2)
            struct.pack_into('<4f',data,0x10,float(mask%2),0,0,0)
            struct.pack_into('<4f',data,0x200,1,0,0,0)
            data[0x100:0x160] = bytes(96)
            struct.pack_into('<4f',data,0x130,*(1 if mask & (1 << lane) else -1 for lane in range(4)))
        gp = [rng.getrandbits(32) for _ in range(8)]
        gp[1], gp[4] = SHAPE, STACK + (0x800 if features else 0x800-12)
        xmm = [[rng.getrandbits(32) for _ in range(4)] for _ in range(8)]
        rows.append(dict(id=i, name=f"{method:x}-{count}-{i}", entry=0x2E5E20 if features else 0x2E5DB0,
                         max_steps=1000, gp=gp, xmm=xmm, eflags=0x202, before_fp=fp, live_x87=[],
                         matrix=SHAPE+0x200, source=count if features else SHAPE+0x300,
                         stack_arguments=[SHAPE+0x300] if features else [],
                         banks=[dict(address=at,before=block.hex()) for at,block in
                                ((STACK,bytes(4096)),(SHAPE,data),*constants)]))
        payload += struct.pack('<4I',count,*fp) + data
        if not features:
            payload += struct.pack('<40I',*gp,*sum(xmm,[]))
    return rows, payload


def validate(args, scratch, report):
    from research_mp_sandbox_update_functions import Xbe
    if sha(args.xbe) != PIN:
        raise ValueError("Unexpected TU1.5 image")
    report["source_sha256"] = fingerprints(FIXTURE, __file__)
    image = Xbe(args.xbe)
    rows, payload = samples(image)
    fixture = scratch / "swept.cpp"
    fixture.write_text(FIXTURE)
    binary = scratch / "swept"
    command = [args.compiler, "-O2", "-std=c++20", "-fno-fast-math", "-frounding-math", "-ffp-contract=off",
               "-ffunction-sections", "-fdata-sections", "-Wl,--gc-sections", "-pthread", "-Wno-ignored-attributes",
               "-Isrc", "-Iinclude", *SOURCES, str(fixture), "-o", str(binary)]
    if args.sanitizers:
        command[1:1]=["-fsanitize=address,undefined","-fno-sanitize-recover=all","-fno-omit-frame-pointer"]
    report.update(command=command,xbe_sha256=PIN,fixture_sha256=hashlib.sha256(payload).hexdigest())
    result = subprocess.run(command,cwd=ROOT,capture_output=True,text=True,timeout=240)
    if result.returncode:
        raise RuntimeError(result.stderr[-3000:])
    run = subprocess.run([binary],input=payload,capture_output=True,timeout=30)
    if run.returncode:
        raise RuntimeError(run.stderr.decode()[-3000:])
    observed, proof = physical_original(image,rows,scratch,entries=(0x2E5E20,*CHILDREN,0x2E5DB0,*SUPPORT),
                                        regions=REGIONS)
    report.update(original=proof)
    counts={f'{child:x}':dict(cases=0,stores=0) for child in (*CHILDREN,*SUPPORT)}
    start=0
    masks=set()
    for row,source in zip(rows,observed['cases'],strict=True):
        name = row['name']
        if not source['completed'] or source['id']!=row['id'] or not source['live_x87_unchanged']:
            raise ValueError(f"Missing original return in {name}")
        *fp, stores = struct.unpack_from('<4I',run.stdout,start)
        data = run.stdout[start+16:start+4112].hex()
        start+=4112
        expected = next(bank['after'] for bank in source['banks'] if bank['address']==SHAPE)
        # 30E930 consumes these data stores and FP effects. The retained
        # handoff owns the wrapper's private return and transient registers.
        if row['entry']==0x2E5E20:
            writes = sum(1 for w in source['writes'] if SHAPE<=w['address']<SHAPE+4096)
        else:
            writes = sum(2 if len(w['written'])==32 else 1 for w in source['writes'])
            regs=struct.unpack_from('<41I',run.stdout,start)
            start+=164
            for key,actual in (('gp',list(regs[:8])),('eflags',regs[8]),
                               ('xmm',[list(regs[n:n+4]) for n in range(9,41,4)])):
                wanted=source['boundary_'+key]
                if actual!=wanted:
                    raise ValueError(f"{name}: {key}={actual} expected {wanted}")
            if row['id']>=432:
                selected=sum((word >> 31) << lane for lane,word in enumerate(source['boundary_xmm'][5]))
                if selected!=row['id']-432:
                    raise ValueError(f"{name}: original selected mask {selected}")
                masks.add(selected)
            stack=next(bank['after'] for bank in source['banks'] if bank['address']==STACK)
            active=run.stdout[start:start+4096]
            start+=4096
            if active.hex()!=stack:
                offset=next(i for i,(a,b) in enumerate(zip(active,bytes.fromhex(stack))) if a!=b)
                raise ValueError(f"{name}: stack mismatch at {STACK+offset:x}")
        if data != expected or fp != source['after_fp'] or stores != writes:
            raise ValueError(f"{name}: data_equal={data==expected}, fp={fp} expected {source['after_fp']}, stores={stores} expected {writes}")
        group = counts[name.split('-')[0]]
        group['cases']+=1
        group['stores']+=stores
    if start!=len(run.stdout):
        raise ValueError("Wrong fixture output length")
    if fingerprints(FIXTURE, __file__) != report["source_sha256"]:
        raise ValueError("Swept shape source changed during validation")
    if len(masks)!=16 or any(group["cases"] != (88 if child=="3077f0" else 72) for child,group in counts.items()):
        raise ValueError("Missing swept child cases")
    report.update(counts=counts, masks=sorted(masks), passed=True)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xbe',type=Path,required=True)
    parser.add_argument('--report',type=Path,required=True)
    parser.add_argument('--compiler',default='c++')
    parser.add_argument('--sanitizers',action='store_true')
    args=parser.parse_args()
    if not os.environ.get('HALO2_TEST_SCRATCH'):
        parser.error("Use tools/run_test.py")
    scratch=Path(os.environ['HALO2_TEST_SCRATCH'])
    report=dict(passed=False,scratch_owner=str(scratch),retained_large_artifacts=[])
    try:
        validate(args,scratch,report)
    except Exception as exc:
        report['error']=str(exc)
    args.report.parent.mkdir(parents=True,exist_ok=True)
    args.report.write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:v for k,v in report.items() if k in ('passed','error','counts')}))
    return 0 if report['passed'] else 1


if __name__ == "__main__":
    raise SystemExit(main())
