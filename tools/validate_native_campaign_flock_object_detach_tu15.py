#!/usr/bin/env python3
"""Compare the C0F60 child entered from the unchanged flock BA570 caller."""

import argparse
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess

from original_audio_cpu import OriginalAudioCpu
import validate_native_campaign_flock_object_delete_tu15 as flock

ENTRY, RETURN = 0xc0f60, 0xba5b5
HEADER = 'src/campaign/native_campaign_flock_object_detach_tu15.hpp'
DETACHMENT = 'src/physics/native_tu15_object_detachment.cpp'
LIGHT_POOL, LIGHT_ROWS = flock.BASE+0x3b00, flock.BASE+0x3c00
UNOWNED = {'object_child':(0xc1054,0xc0f60), 'nonempty_light':(0xc527e,0x1d3100)}

# Reuse the predecessor comparison's native memory and byte decoder.
PROBE = flock.PROBE[:flock.PROBE.index('struct Declined')].replace(
    '#include "campaign/native_campaign_flock_retirement_tu15.hpp"',
    '#include "campaign/native_campaign_flock_object_detach_tu15.hpp"') + r'''
int main(int argc,char**argv) {
    if(argc!=2)return 2;
    std::ifstream file(argv[1]);const auto cases=Json::parse(file);
    unsigned writes=0,returns=0,declined=0;
    for(const auto &row:cases) {
        const auto name=row.at("name").get<std::string>();
        const auto check=[&](bool ok,const std::string &why){if(!ok)throw std::runtime_error(name+": "+why);};
        Memory memory;
        for(const auto &bank:row.at("banks"))memory.banks.emplace(bank[0].get<std::uint32_t>(),bytes(bank[1]));
        const auto &expected=row.at("stores");unsigned next=0;
        const SourcePhysicsContactRecordObserver observer=[&](const auto&event) {
            check(next<expected.size(),"extra store");
            const auto &want=expected[next];
            check(event.instruction==want[0] && event.address==want[1] &&
                event.before==bytes(want[2]) && event.written==bytes(want[3]),
                "store "+std::to_string(next)+" at "+std::to_string(event.instruction)+" expected "+want.dump());
            ++next;
        };
        const SourcePhysicsContactRuntimeServices services{};
        physics_world_runtime_detail::WorldState state(memory,observer,services,SourcePhysicsContactImage::TitleUpdate15);
        SourcePhysicsContactRuntimeAbi abi{};
        abi.gp=row.at("gp");abi.eflags=row.at("flags");
        abi.floating_point=SourcePhysicsFactoryFloatingPoint{0x27f,0x1f80};
        state.load(abi);
        const auto handled=native_campaign_flock_object_detach_tu15::detach_flock_object(state);
        check(handled==row.at("complete"),"child admission");
        if(handled)++returns;else ++declined;
        const auto actual=state.save();
        check(next==expected.size(),"missing stores");writes+=next;
        check(Json(actual.gp)==row.at("after_gp"),"exit registers "+Json(actual.gp).dump());
        check((actual.eflags&0x8d5u)==row.at("after_flags"),"exit flags");
        check(actual.xmm==abi.xmm && actual.floating_point->mxcsr==0x1f80 &&
            actual.floating_point->x87_control_word==0x27f && actual.x87_status==0,"FP state");
        for(const auto &bank:row.at("banks"))check(memory.banks.at(bank[0])==bytes(bank[2]),"retained bank bytes");
    }
    std::cout<<returns<<" exact C0F60 returns, "<<declined<<" untouched declines, "<<writes<<" ordered stores\n";
}
'''


def composed_probe():
    # The linked flock caller now invokes BA570 directly and only sends its
    # unsupported input to the fallback callback. Observe both entry frames.
    start=flock.PROBE.index('        const SourcePhysicsContactRuntimeServices services{};')
    end=flock.PROBE.index('        auto target=0x3000000u;',start)
    body=r'''        const auto entry=[&](const auto &frame) {
            check(callee<row.at("calls").size(),"extra BA570 call");
            const auto &original=row.at("calls")[callee++];
            check(Json(frame.gp)==original.at("gp") && (frame.eflags&0x8d5u)==original.at("flags"),"BA570 input frame");
        };
        physics_world_runtime_detail::WorldState *observed=nullptr;
        SourcePhysicsContactRuntimeServices services{};
        services.instruction=[&](std::uint32_t pc){if(pc==0xba570u)entry(observed->save());};
        physics_world_runtime_detail::WorldState state(memory,observer,services,SourcePhysicsContactImage::TitleUpdate15);
        observed=&state;
        SourcePhysicsContactRuntimeAbi abi{};
        abi.gp=row.at("gp");abi.eflags=0x202;
        abi.floating_point=SourcePhysicsFactoryFloatingPoint{0x27f,0x1f80};
        state.load(abi);
        const auto route=[&](auto &child,std::uint32_t target,std::uint32_t site) {
            check(target==0xba570u && site==0x29cc04u,"unexpected flock child");
            entry(child.save());
            throw Declined{};
        };
'''
    return flock.PROBE[:start]+body+flock.PROBE[end:]


def declarations(shape, seed):
    banks=flock.declarations('live_attached',seed)
    raw=bytearray(banks[flock.BASE])

    def put(address,value,width=4):
        raw[address-flock.BASE:address-flock.BASE+width]=value.to_bytes(width,'little')

    put(flock.MEMBER+0x10,flock.NEXT_DATUM if shape=='object_child' else flock.NONE)
    if shape in ('inactive_light','empty_active_light','nonempty_light'):
        put(flock.MEMBER+4,0x10)
        put(flock.MEMBER+0x11c,8,2)
        put(flock.MEMBER+0x11e,0x200,2)
        put(flock.MEMBER+0x200,0)
        put(flock.MEMBER+0x204,0x515b0001)
        light=LIGHT_ROWS+0x110
        put(LIGHT_POOL+0x44,LIGHT_ROWS)
        put(light+2,0x08 if shape=='inactive_light' else 0x0a,1)
        put(light+0x10,0x548a0001 if shape=='nonempty_light' else flock.NONE)
        banks[0x4ecbdc]=struct.pack('<I',LIGHT_POOL)
        if shape=='nonempty_light':banks[0x4ecbe0]=bytes(12)
    banks[flock.BASE]=bytes(raw)
    return banks


def capture(cpu,image,code,shape,seed):
    banks=declarations(shape,seed)
    for address,raw in banks.items():cpu.write(address,raw)
    gp=[0x82234110+seed*0x100+r*0x2745 if r!=4 else flock.STACK for r in range(8)]
    cpu.prepare(flock.ENTRY,flock.STACK,dict(zip(flock.REGS,gp,strict=True)))
    cpu.trace(6,cpu.debug_offset+7*8,0)
    regs=cpu.registers()
    sites, stores = [], []

    def step():
        nonlocal regs
        pc=regs.rip
        instruction=code.at(pc)
        assert cpu.read(pc,instruction.size)==image.read(pc,instruction.size)
        sites.append(pc)
        assert len(sites)<4000
        addresses=[(regs.rsp-4,4)] if instruction.mnemonic in ('call','push') else []
        for operand in instruction.operands:
            if operand.type!=3 or not operand.access&2:continue
            if instruction.mnemonic.startswith('rep stos') and not regs.rcx:continue
            field=operand.mem
            reg=lambda r:getattr(regs,flock.REGISTERS[instruction.reg_name(r)]) if r else 0
            addresses.append(((reg(field.base)+reg(field.index)*field.scale+field.disp)&flock.NONE,operand.size))
        old=[(at,size,cpu.read(at,size)) for at,size in addresses]
        cpu.trace(9);regs=cpu.wait_stop()
        stores.extend([pc,at,before.hex(),cpu.read(at,size).hex()] for at,size,before in old)

    while regs.rip!=ENTRY:step()
    assert 0x29cc04 in sites and sites[-1]==0xba5b0
    assert struct.unpack('<6I',cpu.read(regs.rsp,24))==(RETURN,flock.DATUM,1,0,0,0)
    before={at:cpu.read(at,len(raw)) for at,raw in banks.items()}
    entry_gp=[getattr(regs,r)&flock.NONE for r in flock.REGS]
    entry_flags=regs.eflags
    first_store=len(stores)
    complete=shape not in UNOWNED
    if complete:
        while regs.rip!=RETURN:step()
        output_gp=[getattr(regs,r)&flock.NONE for r in flock.REGS]
        output_flags=regs.eflags
        after={at:cpu.read(at,len(raw)) for at,raw in banks.items()}
        exact_writes=stores[first_store:]
        assert sites[-1]==0xc1076 and 0xc0fb0 in sites
        assert (0xc0fff in sites)==(shape!='no_children')
        assert ({0xc527e,0x1d3176,0xc5283}<=set(sites))==(shape=='empty_active_light')
        while regs.rip!=flock.STOP:step()
        boundary=None
    else:
        call,target=UNOWNED[shape]
        if shape=='object_child':
            while not (sites[-1]==call and regs.rip==target):step()
        else:
            while regs.rip!=target:step()
            assert call in sites
        output_gp,output_flags=entry_gp,entry_flags
        after,exact_writes=before,[]
        boundary=dict(call=call,target=target)

    return dict(name=f'{shape}_{seed}',shape=shape,complete=complete,gp=entry_gp,flags=entry_flags,after_gp=output_gp,
                after_flags=output_flags&0x8d5,stores=exact_writes,outer_stores=len(stores),
                original_instructions=len(sites),boundary=boundary,
                banks=[(at,raw.hex(),after[at].hex())for at,raw in before.items()])


def capture_composed(cpu,image,code,shape,seed):
    if shape not in ('no_children','inactive_light','empty_active_light',*UNOWNED):
        return flock.capture(cpu,image,code,shape,seed)
    banks=declarations(shape,seed)
    original=flock.declarations
    try:
        flock.declarations=lambda _shape,_seed:banks
        row=flock.capture(cpu,image,code,'live_attached' if shape in UNOWNED else 'group',seed)
    finally:
        flock.declarations=original
    return dict(row,name=f'{shape}_{seed}',shape=shape)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report',type=Path,required=True)
    parser.add_argument('--composed',action='store_true',help='Run the production BA570 binding through the flock caller')
    args=parser.parse_args()
    scratch=Path(os.environ['HALO2_TEST_SCRATCH'])
    image=flock.Xbe(flock.NEW_DEFAULT)
    assert hashlib.sha256(image.data).hexdigest()==flock.NEW_PIN
    shapes=('no_children','inactive_light','empty_active_light',*UNOWNED)
    if args.composed:
        shapes+=('nongroup','group','tracking','reference','scheduled_reference','retiring_attached')
    receive=capture_composed if args.composed else capture
    with OriginalAudioCpu(image,scratch/'original.elf',0x27f,0x1f80) as cpu:
        code=flock._Code(image,'.text')
        rows=[receive(cpu,image,code,shape,seed) for shape in shapes for seed in range(4)]
    historical=json.loads((flock.ROOT/'build/test-results/native-campaign-flock-object-delete-20261126/detachment-original.json').read_bytes())
    for shape,initial in historical['cohorts'].items():
        same=[row for row in rows if row['shape']==shape]
        assert len(same)==initial['returns']
        assert sum(len(row['stores']) if args.composed else row['outer_stores'] for row in same)==initial['ordered_stores']
    fixture=scratch/'fixtures.json'
    fixture.write_text(json.dumps(rows,separators=(',',':')))
    source=scratch/'compare.cpp'
    source.write_text(composed_probe() if args.composed else PROBE)
    names=(HEADER,DETACHMENT,'include/halo2/native_tu15_object_detachment.hpp',flock.NATIVE,
           str(Path(flock.__file__).relative_to(flock.ROOT)),str(Path(__file__).resolve().relative_to(flock.ROOT)))
    if args.composed:
        names+=(flock.FLOCK_CALLER,flock.DELETION)
    pins={name:hashlib.sha256((flock.ROOT/name).read_bytes()).hexdigest() for name in names}
    compilers={}
    for compiler in ('g++','clang++'):
        output=scratch/compiler
        subprocess.run([compiler,'-std=c++20','-O2','-fno-fast-math','-ffp-contract=off','-frounding-math',
                        '-ffunction-sections','-fdata-sections','-Wl,--gc-sections','-Iinclude','-Isrc',
                        str(source),DETACHMENT,*([flock.DELETION] if args.composed else []),'-o',str(output)],
                       check=True,cwd=flock.ROOT)
        compilers[compiler]=subprocess.check_output([output,fixture],text=True).strip()
        print(compilers[compiler],flush=True)
    assert all(hashlib.sha256((flock.ROOT/name).read_bytes()).hexdigest()==pin for name,pin in pins.items())
    completed=sum(row['target']==flock.STOP if args.composed else row['complete'] for row in rows)
    report=dict(passed=True,original_sha256=flock.NEW_PIN,original_instructions_patched=False,
                composed=args.composed,shapes=Counter(row['shape'] for row in rows),complete_returns=completed,
                native_declines=len(rows)-completed,retained_original_boundaries=UNOWNED,
                ordered_stores=sum(len(row['stores']) for row in rows),
                compilers=compilers,source_sha256=pins,owned_scratch=str(scratch),retained_large_artifacts=[])
    if args.composed:
        report['completed_ba570_calls']=sum('after_gp' in call for row in rows for call in row['calls'])
    else:
        report['original_outer_stores']=sum(row['outer_stores'] for row in rows if row['complete'])
    args.report.parent.mkdir(parents=True,exist_ok=True)
    args.report.write_text(json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    main()
