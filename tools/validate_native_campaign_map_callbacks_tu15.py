#!/usr/bin/env python3
"""Run later 13A7E0 callbacks at their original table positions on x86."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess

import validate_native_campaign_flock_object_delete_tu15 as flock
from original_audio_cpu import OriginalAudioCpu

ROOT = flock.ROOT
COORDINATOR = 'src/campaign/native_campaign_map_retirement_tu15.hpp'
CALLBACKS = 'src/campaign/native_campaign_map_callbacks_tu15.hpp'
TABLE, LAST = 0x44aedc, 0x44b848
ENTRY, CALL, RESUME = 0x13a7e0, 0x13a7f8, 0x13a7fa
GAME_CELL, GAME = 0x4f3218, flock.BASE+0x2000
TAGS, ROWS = flock.BASE+0x6100, flock.BASE+0x6200
LINKS, POSITIONS = 0x4c2ac0, (0x10, 0x38, 0x60, 0x88, 0xff0)
OWNERS = (0x17e730, 0x157fc0, 0x2b580, 0x226a0, 0x1f4790, 0x10fb60, 0x14e130, 0x21c130)
FLAGS = 0xcd5


def declarations(table, seed, stack=flock.STACK):
    banks = {
        flock.BASE: bytearray(0x8000), TABLE: bytearray(len(table)), LINKS: bytearray(0x1020),
        0x4f5508: bytearray([0x95 + seed])*(0x143*4), 0x4f9c6c: bytes([seed & 1]),
    }
    if stack != flock.STACK:
        banks[stack-0x1000] = bytearray(0x1004)

    def put(address, value, width=4):
        raw = value.to_bytes(width, 'little')
        for at, bank in banks.items():
            if at <= address and address+width <= at+len(bank):
                bank[address-at:address-at+width] = raw
                return
        banks[address] = bytearray(raw)

    for offset in range(0, len(table), 0x24):
        owner = struct.unpack_from('<I', table, offset)[0]
        if owner in OWNERS:
            put(TABLE+offset, owner)
    put(stack, flock.STOP)
    put(GAME_CELL, GAME)
    put(GAME+1, 0x63, 1)
    put(GAME+0x1120, 0x81, 1)
    for index, (cell, extent) in enumerate(((0x4f7210, 0x29), (0x4f7214, 0x29), (0x4f5504, 0),
                                          (0x52be6c, 0x20), (0x51daf4, 0x300), (0x4f54f4, 0x29),
                                          (0x4f54f0, 0), (0x5020a4, 0), (0x515f14, 0x29))):
        address = flock.BASE+0x3500+index*0x400
        put(cell, address if cell != 0x515f14 or seed else 0)
        put(address+extent, 0 if cell == 0x515f14 and seed == 1 else 0x79+seed, 1)
        if cell == 0x4f54f0:
            for offset in range(0, 0x2c, 4):
                put(address+offset, 0x84970000+seed*0x100+offset)
        if cell == 0x5020a4:
            for offset in range(0, 0x38, 4):
                put(address+offset, 0x93580000+seed*0x100+offset)
    put(0x56aff8, 0x51473300+seed)
    put(0x4922a0, 0x11423300+seed)
    put(0x55c404, TAGS)
    put(TAGS+0x44, ROWS)
    put(LINKS, int(seed >= 2), 1)
    for offset in range(0x10, 0x1010, 8):
        put(LINKS+offset, flock.NONE)
    for index, at in enumerate(POSITIONS, 1):
        put(ROWS+index*0x38, 0x512e, 2)
        put(ROWS+index*0x38+0x34, (at-0x10)//8)
        if seed >= 2 and (seed == 3 or index in (2, 4)):
            put(LINKS+at, 0x512e0000|index)
    return {at: bytes(bank) for at, bank in banks.items()}


def capture(cpu, image, code, table, seed):
    banks = declarations(table, seed)
    for address, raw in banks.items():
        cpu.write(address, raw)
    gp = [0x93482123+seed*0x100+index*0x123 if index != 4 else flock.STACK for index in range(8)]
    cpu.prepare(ENTRY, flock.STACK, dict(zip(flock.REGS, gp, strict=True)))
    cpu.trace(6, cpu.debug_offset+7*8, 0)
    regs = cpu.registers()
    stores, frames = [], []
    count = 0
    child = None

    def frame():
        return dict(gp=[getattr(regs, name) & flock.NONE for name in flock.REGS], flags=regs.eflags & FLAGS)

    def current():
        return {at: cpu.read(at, len(value)) for at, value in banks.items()}

    def bank_pairs(before):
        after = current()
        return [[at, old.hex(), after[at].hex()] for at, old in before.items()]

    entry = frame()
    while regs.rip != flock.STOP:
        pc = regs.rip
        instruction = code.at(pc)
        assert cpu.read(pc, instruction.size) == image.read(pc, instruction.size)
        count += 1
        assert count < 15000, hex(pc)
        if pc == 0x157fcd:
            addresses = [(regs.rdi, 4)] if regs.rcx else []
        else:
            addresses = [(regs.rsp-4, 4)] if instruction.mnemonic in ('call','push') else []
            for operand in instruction.operands:
                if operand.type != 3 or not operand.access & 2:
                    continue
                mem = operand.mem
                reg = lambda r: getattr(regs, flock.REGISTERS[instruction.reg_name(r)]) if r else 0
                addresses.append(((reg(mem.base)+reg(mem.index)*mem.scale+mem.disp) & flock.NONE, operand.size))
        before = [(at, width, cpu.read(at, width)) for at, width in addresses]
        cpu.trace(9)
        regs = cpu.wait_stop()
        stores.extend([pc, at, old.hex(), cpu.read(at, width).hex()] for at, width, old in before)
        if pc == CALL:
            assert regs.rip in OWNERS
            child, child_banks, start = dict(frame(), name=f'{seed}:{regs.rip:x}', owner=regs.rip), current(), len(stores)
        if regs.rip == RESUME and child is not None:
            child.update(stores=stores[start:], banks=bank_pairs(child_banks), output=frame())
            frames.append(child)
            child = None
    assert tuple(row['owner'] for row in frames) == OWNERS
    assert sum(store[0] == 0x157fcd for store in stores) == 0x143
    assert sum(store[0] in (0x1f2d5, 0x1f301, 0x1f328, 0x1f353) for store in stores) == (0, 0, 2, 5)[seed]
    return dict(entry, name=f'map:{seed}', stores=stores, banks=bank_pairs(banks), output=frame(),
                frames=frames, original_instructions=count)


PROBE = flock.PROBE[:flock.PROBE.index('struct Declined')].replace(
    '#include "campaign/native_campaign_flock_retirement_tu15.hpp"',
    '#include "candidate_map.hpp"') + r'''
template<class Callback> unsigned verify(const Json &row,Callback callback) {
    const auto name=row.at("name").get<std::string>();
    const auto check=[&](bool ok,const std::string &why){if(!ok)throw std::runtime_error(name+": "+why);};
    Memory memory;
    for(const auto &bank:row.at("banks"))memory.banks.emplace(bank[0].get<std::uint32_t>(),bytes(bank[1]));
    const auto &expected=row.at("stores");
    unsigned next=0;
    const SourcePhysicsContactRecordObserver observer=[&](const auto &store) {
        check(next<expected.size(),"unexpected store "+std::to_string(store.instruction));
        const auto &want=expected[next++];
        check(store.instruction==want[0] && store.address==want[1] && store.before==bytes(want[2]) &&
            store.written==bytes(want[3]),"store "+std::to_string(next)+" at "+std::to_string(store.instruction)+" expected "+want.dump());
    };
    const SourcePhysicsContactRuntimeServices services{};
    physics_world_runtime_detail::WorldState state(memory,observer,services,SourcePhysicsContactImage::TitleUpdate15);
    SourcePhysicsContactRuntimeAbi abi{};
    abi.gp=row.at("gp");abi.eflags=row.at("flags");
    abi.floating_point=SourcePhysicsFactoryFloatingPoint{0x27f,0x1f80};
    state.load(abi);
    callback(state);
    const auto actual=state.save();
    check(next==expected.size(),"missing stores");
    const auto &output=row.at("output");
    check(Json(actual.gp)==output.at("gp"),"registers "+Json(actual.gp).dump()+" expected "+output.at("gp").dump());
    check((actual.eflags&0xcd5u)==output.at("flags"),"flags "+std::to_string(actual.eflags&0xcd5u));
    check(actual.xmm==abi.xmm && actual.floating_point->mxcsr==0x1f80 &&
        actual.floating_point->x87_control_word==0x27f && actual.x87_status==0,"FP state");
    for(const auto &bank:row.at("banks"))check(memory.banks.at(bank[0])==bytes(bank[2]),"bank bytes");
    return next;
}

int main(int argc,char **argv) {
    if(argc!=2)return 2;
    std::ifstream file(argv[1]);const auto cases=Json::parse(file);
    unsigned maps=0,callbacks=0,writes=0;
    for(const auto &row:cases) {
        writes+=verify(row,[](auto &state) {
            native_campaign_map_retirement_tu15::retire_map(state,[](auto &,std::uint32_t owner,std::uint32_t site) {
                throw std::runtime_error("unexpected fallback "+std::to_string(owner)+" at "+std::to_string(site));
            });
        });
        ++maps;
        for(const auto &child:row.at("frames")) {
            verify(child,[&](auto &state) {
                if(!native_campaign_map_retirement_tu15::MapCallbacks(state).retire(child.at("owner")))
                    throw std::runtime_error("callback declined");
            });
            ++callbacks;
        }
    }
    std::cout<<maps<<" coordinator returns, "<<callbacks<<" complete callback frames, "<<writes<<" ordered stores\n";
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    image = flock.Xbe(flock.NEW_DEFAULT)
    assert hashlib.sha256(image.data).hexdigest() == flock.NEW_PIN
    table = image.read(TABLE, LAST-TABLE+4)
    with OriginalAudioCpu(image, scratch/'original.elf', 0x27f, 0x1f80) as cpu:
        code = flock._Code(image, '.text')
        rows = [capture(cpu, image, code, table, seed) for seed in range(4)]
    fixture = scratch/'cases.json'
    fixture.write_text(json.dumps(rows, separators=(',', ':')))
    source = scratch/'compare.cpp'
    source.write_text(PROBE)
    units = (flock.DELETION, 'src/physics/native_tu15_object_detachment.cpp',
             'src/campaign/scripting/native_campaign_script_builtins_tu15.cpp',
             'src/campaign/scripting/native_campaign_script_presentation_tu15.cpp')
    names = (CALLBACKS, COORDINATOR, *units, str(Path(__file__).resolve().relative_to(ROOT)))
    pins = {name: hashlib.sha256((ROOT/name).read_bytes()).hexdigest() for name in names}
    coordinator = (ROOT/COORDINATOR).read_text()
    old = 'else if(!retire_leaf(s,owner))'
    updated = 'else if(!MapCallbacks(s).retire(owner) && !retire_leaf(s,owner))'
    assert coordinator.count(old) + coordinator.count(updated) == 1
    (scratch/'candidate_map.hpp').write_text('#include "campaign/native_campaign_map_callbacks_tu15.hpp"\n'+coordinator.replace(old, updated))
    compilers = {}
    for compiler in ('g++','clang++'):
        output = scratch/compiler
        subprocess.run([compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                        '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-Iinclude', '-Isrc',
                        str(source), *units, '-o', str(output)], check=True, cwd=ROOT)
        compilers[compiler] = subprocess.check_output([output, fixture], text=True).strip()
        print(compilers[compiler], flush=True)
    assert all(hashlib.sha256((ROOT/name).read_bytes()).hexdigest() == pin for name,pin in pins.items())
    report = dict(passed=True, original_sha256=flock.NEW_PIN, original_instructions_patched=False,
                  original_table_sha256=hashlib.sha256(table).hexdigest(), callbacks=[hex(owner) for owner in OWNERS],
                  complete_returns=len(rows), complete_callback_frames=sum(len(row['frames']) for row in rows),
                  ordered_stores=sum(len(row['stores']) for row in rows), compilers=compilers,
                  live_coordinator_binding=updated in coordinator, source_sha256=pins,
                  owned_scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2)+'\n')


if __name__ == '__main__':
    main()
