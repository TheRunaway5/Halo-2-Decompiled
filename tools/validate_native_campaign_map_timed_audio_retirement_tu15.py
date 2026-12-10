#!/usr/bin/env python3
"""Compare populated timed audio retirement using the original live clock input."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess

import validate_native_campaign_map_active_audio_retirement_tu15 as active
import validate_native_campaign_map_retirement_tu15 as retirement

callbacks, pools = active.callbacks, active.pools
flock, ROOT = active.flock, active.ROOT
NATIVE = 'src/campaign/native_campaign_map_timed_audio_retirement_tu15.hpp'
CLOCK_SITE = 0x33b595
FADE_CONSTANTS = (0x46a990, 0x46a0c8)
CLOCKS = ((0, 0), (1000, 1300, 1301), (1000, 1100, 1110, 1250, 1260, 1300, 1301),
          (0x80000000, 0x80000002, 0x80000003), (1000,))


def declarations(image, banks, seed):
    banks = active.declarations(image, banks, 2 if seed == 4 else seed, busy_clock=True, occupied_sources=True)
    if seed in (2, 3):
        rows = bytearray(banks[active.LIVE_ROWS])
        for index in ((1, 33, 65) if seed == 2 else (2, 15, 65)):
            rows[index*0xbc+4] &= ~0x80
        banks[active.LIVE_ROWS] = bytes(rows)
    banks.update((address, image.read(address, 4)) for address in FADE_CONSTANTS)
    return banks


def capture(cpu, image, decode, table, vtables, one, seed):
    raw, gp = retirement.inputs(table, vtables, one, 'original-audio-inactive-source', seed % 4)
    banks = declarations(image, raw, seed)
    for address, data in banks.items():
        if address in FADE_CONSTANTS:
            assert cpu.read(address, len(data)) == data
        else:
            cpu.write(address, data)
    cpu.prepare(0x13a7e0, retirement.STACK, gp)
    cpu.trace(6, cpu.debug_offset+7*8, 0)
    regs = cpu.registers()
    writes, sites, samples = [], [], []

    def frame():
        state = retirement.fp_packet(cpu)
        fp_status = struct.unpack_from('<H', state, 2)[0]
        fp_mxcsr = struct.unpack_from('<I', state, 24)[0]
        return dict(gp=[getattr(regs, name)&flock.NONE for name in flock.REGS],
                    flags=regs.eflags&callbacks.FLAGS, xmm=retirement.xmm(state), status=fp_status, mxcsr=fp_mxcsr)

    def current():
        return {address: cpu.read(address,len(data)) for address,data in banks.items()}

    target = 0x12db00 if seed == 4 else pools.DSP_ENTRY
    while regs.rip != target:
        pc = regs.rip
        instruction = decode.at(pc)
        assert cpu.read(pc, instruction.size) == image.read(pc, instruction.size)
        sites.append(pc)
        assert len(sites) < 20000
        if pc == pools.SOURCE_ENTRY:
            initial, before_banks, start = frame(), current(), len(writes)
        if pc == CLOCK_SITE:
            value = CLOCKS[seed][len(samples)]
            cpu.write(retirement.CLOCK_CELL, struct.pack('<I', value)); samples.append(value)
        if instruction.mnemonic.startswith(('rep stos', 'rep movs')):
            width = 1 if instruction.mnemonic[-1]=='b' else 4
            addresses = [(regs.rdi, width)] if regs.rcx else []
        else:
            addresses = [(regs.rsp-4, 4)] if instruction.mnemonic in ('call', 'push') else []
            for operand in instruction.operands:
                if operand.type != 3 or not operand.access&2:
                    continue
                field = operand.mem
                reg = lambda index: getattr(regs, flock.REGISTERS[instruction.reg_name(index)]) if index else 0
                addresses.append(((reg(field.base)+reg(field.index)*field.scale+field.disp)&flock.NONE, operand.size))
        before = [(address, width, cpu.read(address, width)) for address,width in addresses]
        cpu.trace(9); regs = cpu.wait_stop()
        writes.extend([pc, address, old.hex(), cpu.read(address, width).hex()] for address,width,old in before)
    assert tuple(samples) == CLOCKS[seed]
    assert sites.count(0x12834a) == (0, 1, 3, 3, 1)[seed]
    assert sites.count(0x1283d1) == sites.count(0x1288fd) == (0, 0, 2, 0, 0)[seed]
    assert sites.count(0x1290a9) == (0, 1, 3, 3, 0)[seed]
    decline = seed == 4
    assert sites[-1] == (0x12d3d8 if decline else pools.DSP_CALL)
    after = before_banks if decline else current()
    return dict(initial, name=f'timed-audio:{seed}', stores=[] if decline else writes[start:],
                banks=[[at, old.hex(), after[at].hex()] for at,old in before_banks.items()],
                output=initial if decline else frame(), clocks=[] if decline else samples, frames=[],
                dsp_stack='' if decline else cpu.read(regs.rsp,28).hex(), declined=decline,
                original_boundary=dict(site=sites[-1], owner=target) if decline else None)


PROBE = pools.PROBE.replace('    const SourcePhysicsContactRuntimeServices services{};', r'''
    const auto clock_values=row.at("clocks").get<std::vector<std::uint32_t>>();
    unsigned clock_index=0;
    SourcePhysicsContactRuntimeServices services;
    services.instruction=[&](auto site) {
        if(site!=0x33b595u)return;
        check(clock_index<clock_values.size(),"unexpected clock read");
        physics_step_detail::w(memory,{},site,0x8000009cu,4,clock_values[clock_index++]);
    };
''').replace('    state.load(abi);', r'''
    abi.xmm=row.at("xmm");abi.x87_status=row.at("status");
    abi.floating_point->mxcsr=row.at("mxcsr");
    physics_step_detail::FpScope environment(*abi.floating_point);
    state.load(abi);
''').replace('    check(actual.xmm==abi.xmm && actual.floating_point->mxcsr==0x1f80 &&\n'
             '        actual.floating_point->x87_control_word==0x27f && actual.x87_status==0,"FP state");', r'''
    check(Json(actual.xmm)==output.at("xmm") && actual.floating_point->mxcsr==output.at("mxcsr") &&
        actual.floating_point->x87_control_word==0x27f && actual.x87_status==output.at("status"),"FP state");
    check(clock_index==clock_values.size(),"missing clock read");
''').replace('                if(!completed)throw',
             '                if(!completed && row.at("declined").get<bool>())return;\n                if(!completed)throw'
).replace('        ++audio;', '        audio+=!row.at("declined").get<bool>();')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    image = flock.Xbe(flock.NEW_DEFAULT)
    assert hashlib.sha256(image.data).hexdigest() == flock.NEW_PIN
    table = image.read(retirement.TABLE, retirement.TABLE_BYTES)
    vtables = image.read(retirement.PRESENTATION_VTABLES, retirement.PRESENTATION_VTABLE_BYTES)
    one = image.read(0x46a0d0, 4)
    paths = (NATIVE, pools.AUDIO, pools.AUDIO_RESET, active.NATIVE, active.SOURCE_NATIVE, active.CLOCK_NATIVE,
             'src/physics/runtime/physics_world_runtime_internal.hpp',
             'src/physics/runtime/physics_contact_runtime_internal.hpp',
             str(Path(active.__file__).relative_to(ROOT)), str(Path(retirement.__file__).relative_to(ROOT)),
             str(Path(__file__).resolve().relative_to(ROOT)))

    def pins():
        return {path: hashlib.sha256((ROOT/path).read_bytes()).hexdigest() for path in paths}

    source = pins()
    with retirement.OriginalAudioCpu(image, scratch/'original.elf', 0x27f, 0x1f80,
                 read_only_declared_regions=((retirement.CLOCK_CELL&~0xfff,0x1000),),source_bank_bytes=0x40000) as cpu:
        decode = flock._Code(image, '.text')
        rows = [capture(cpu,image,decode,table,vtables,one,seed) for seed in range(len(CLOCKS))]
    fixture = scratch/'fixtures.json'
    fixture.write_text(json.dumps(rows,separators=(',',':')))
    probe = scratch/'compare.cpp'
    probe.write_text(PROBE)
    audio = (ROOT/pools.AUDIO).read_text()
    assert 'MapTimedSoundClock(s).run();' in audio
    (scratch/'candidate_audio.hpp').write_text(audio)
    results = {}
    for compiler in ('g++','clang++'):
        output = scratch/compiler
        subprocess.run([compiler,'-std=c++20','-O2','-fno-fast-math','-ffp-contract=off','-frounding-math',
                        '-ffunction-sections','-fdata-sections','-Wl,--gc-sections','-Iinclude','-Isrc',
                        str(probe),'-o',str(output)],check=True,cwd=ROOT)
        results[compiler] = subprocess.check_output([output,fixture],text=True).strip()
        print(compiler, results[compiler], flush=True)
    assert pins() == source
    result = dict(passed=True, original_instructions_patched=False, original_sha256=flock.NEW_PIN,
                  source_sha256=source, compilers=results, production_binding=True,
                  clock_reads=[row['clocks'] for row in rows if not row['declined']],
                  timed_polls=sum(pc==0x1283d1 for row in rows for pc,*_ in row['stores']),
                  native_fade_samples=sum(pc==0x12834a for row in rows for pc,*_ in row['stores']),
                  native_source_releases=sum(pc==0x1290a9 for row in rows for pc,*_ in row['stores']),
                  original_declines=[row['original_boundary'] for row in rows if row['declined']],
                  ordered_stores=sum(len(row['stores']) for row in rows), owned_scratch=str(scratch),
                  retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True,exist_ok=True)
    args.report.write_text(json.dumps(result,indent=2)+'\n')


if __name__ == '__main__':
    main()
