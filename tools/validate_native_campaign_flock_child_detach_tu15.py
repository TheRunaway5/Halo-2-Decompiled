#!/usr/bin/env python3
"""Compare recursive C0F60 frames from the original campaign flock caller."""

import argparse
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess

import validate_native_campaign_flock_light_spatial_tu15 as light
from original_audio_cpu import OriginalAudioCpu

detach, flock = light.detach, light.flock
ROOT = flock.ROOT
PLACEMENTS = ('placement_empty', 'placement_mixed', 'placement_occupied')
PLACEMENT_REFUSALS = ('placement', 'placement_bad_stride', 'placement_no_partition')
SHAPES = ('single', 'siblings', 'nested', 'pending', 'skip', 'child_lights', 'root_partition',
          *PLACEMENTS, *PLACEMENT_REFUSALS)
CHILD, SIBLING, GRANDCHILD, COUSIN = (0x53200000 | i for i in range(3, 7))
VISITED = {'single': (CHILD,), 'siblings': (CHILD, SIBLING),
          'nested': (CHILD, GRANDCHILD, COUSIN, SIBLING), 'pending': (CHILD,), 'skip': (CHILD,),
          'child_lights': (CHILD,), 'root_partition': (CHILD, GRANDCHILD, COUSIN, SIBLING),
          **dict.fromkeys((*PLACEMENTS, *PLACEMENT_REFUSALS), (CHILD,))}
FLAGS = 0x8d5


def probe(composed):
    source = detach.composed_probe() if composed else detach.PROBE
    setup = r'''
        unsigned nested_calls=0,nested_returns=0,objects=0,owned_sites=0,owned_calls=0,owned_returns=0;
        unsigned partition_calls=0,partition_returns=0;
        decltype(physics_world_runtime_detail::WorldState::gp) *gp=nullptr;
        const auto read=[&](std::uint32_t address) {return physics_step_detail::r(memory,address,4);};
        const auto compare_nested=[&](const auto &state,std::uint32_t pc) {
            const auto stack=(*gp)[4];
            if((pc==0x1d30f0u && read(stack)==0xc37ffu) || pc==0xc37ffu) {
                const auto &frames=row.at(pc==0x1d30f0u?"partition_frames":"partition_returns");
                auto &next=pc==0x1d30f0u?partition_calls:partition_returns;
                check(next<frames.size(),"extra owned-light partition frame");
                const auto actual=state.save();
                const auto &expected=frames[next++];
                check(Json(actual.gp)==expected[0] && (actual.eflags&0x8d5u)==expected[1],
                      "owned-light partition registers "+Json(actual.gp).dump());
            }
            if(pc>=0xc3750u && pc<0xc381bu) {
                const auto &steps=row.at("owned_sites");
                check(owned_sites<steps.size() && pc==steps[owned_sites],
                    "owned-light instruction "+std::to_string(pc)+" expected "+
                    (owned_sites<steps.size()?steps[owned_sites].dump():"end"));
                ++owned_sites;
                if(pc==0xc3750u || pc==0xc37a5u) {
                    const auto &frames=row.at(pc==0xc3750u?"owned_frames":"owned_returns");
                    auto &next=pc==0xc3750u?owned_calls:owned_returns;
                    check(next<frames.size(),"extra owned-light frame");
                    const auto actual=state.save();
                    const auto &expected=frames[next++];
                    check(Json(actual.gp)==expected.at("gp") && (actual.eflags&0x8d5u)==expected.at("flags"),
                        "owned-light registers "+Json(actual.gp).dump());
                    for(unsigned i=0;i<4;++i)check(read(stack+i*4u)==expected.at("args")[i],"owned-light argument");
                }
            }
            if(pc==0xc0f70u) {
                check(objects<row.at("visited").size(),"extra object in ready walk");
                check(read(stack+0x14u)==row.at("visited")[objects++],"ready object order");
            }
            if((pc==0xc0f60u || pc==0xc1076u) && read(stack)==0xc1059u) {
                const auto actual=state.save();
                if(pc==0xc0f60u) {
                    check(nested_calls<row.at("nested_frames").size(),"extra recursive entry");
                    const auto &expected=row.at("nested_frames")[nested_calls++];
                    check(Json(actual.gp)==expected.at("gp") && (actual.eflags&0x8d5u)==expected.at("flags"),
                        "recursive entry registers "+Json(actual.gp).dump());
                    for(unsigned i=0;i<6;++i)check(read(stack+i*4u)==expected.at("args")[i],"recursive argument");
                } else {
                    check(nested_returns<row.at("nested_returns").size(),"extra recursive return");
                    const auto &expected=row.at("nested_returns")[nested_returns++];
                    check(Json(actual.gp)==expected[0] && (actual.eflags&0x8d5u)==expected[1],
                        "recursive return registers "+Json(actual.gp).dump());
                }
            }
        };
'''
    if composed:
        source = source.replace('        physics_world_runtime_detail::WorldState *observed=nullptr;',
                                setup+'        physics_world_runtime_detail::WorldState *observed=nullptr;')
        source = source.replace('if(pc==0xba570u)entry(observed->save());',
                                'if(pc==0xba570u)entry(observed->save());compare_nested(*observed,pc);')
        source = source.replace('        observed=&state;', '        observed=&state;gp=&state.gp;')
    else:
        source = source.replace('        const SourcePhysicsContactRuntimeServices services{};', setup+r'''
        physics_world_runtime_detail::WorldState *observed=nullptr;
        SourcePhysicsContactRuntimeServices services{};
        services.instruction=[&](std::uint32_t pc) {compare_nested(*observed,pc);};
''')
        source = source.replace('        abi.gp=row.at("gp");', '        observed=&state;gp=&state.gp;\n        abi.gp=row.at("gp");')
    source = source.replace('        const auto actual=state.save();\n        check(', r'''
        check(nested_calls==row.at("nested_frames").size() && nested_returns==row.at("nested_returns").size() &&
            objects==row.at("visited").size(),"missing object frame");
        check(owned_sites==row.at("owned_sites").size() && owned_calls==row.at("owned_frames").size() &&
            owned_returns==row.at("owned_returns").size(),"missing owned-light frame");
        check(partition_calls==row.at("partition_frames").size() && partition_returns==row.at("partition_returns").size(),
            "missing owned-light partition frame");
        const auto actual=state.save();
        check(''')
    return source


def declarations(shape, seed):
    if shape in ('child_lights', 'root_partition', 'placement_occupied'):
        banks = light.declarations('head_match' if shape == 'child_lights' else 'multiple_references', seed)
    else:
        banks = detach.declarations('no_children', seed)
    supported_layout = shape in (*PLACEMENTS, 'placement_bad_stride', 'placement_no_partition')
    raw = bytearray(banks[flock.BASE]).ljust(0xd000 if supported_layout else 0x8000, b'\0')

    def put(address, value, width=4):
        start = address - flock.BASE
        raw[start:start + width] = value.to_bytes(width, 'little')

    def object_datum(handle, parent, following=flock.NONE, first=flock.NONE, flags=0, header_flags=0):
        index = handle & 0xffff
        header = flock.OBJECT_ROWS + index * 12
        body = flock.BASE + 0x6000 + (index - 3) * 0x500
        put(header, handle >> 16, 2)
        put(header + 2, header_flags, 1)
        put(header + 3, 7, 1)
        put(header + 8, body)
        put(body, 0xab020002)
        put(body + 4, flags)
        put(body + 0x0c, following)
        put(body + 0x10, first)
        put(body + 0x14, parent)
        return body

    many = shape in ('nested', 'root_partition')
    width = shape in ('siblings', 'pending', 'skip') or many
    first_flags = {'skip': 1, 'child_lights': 0x10, 'placement': 0x40}.get(shape, 0)
    if shape in PLACEMENTS or shape in PLACEMENT_REFUSALS:
        first_flags |= 0x40
    if many and seed & 1:
        first_flags |= 0x08000000
    put(flock.OBJECTS + 0x38, 7)
    put(flock.MEMBER + 0x10, CHILD)
    put(flock.MEMBER + 0x0c, flock.NONE)
    first = object_datum(CHILD, flock.DATUM, SIBLING if width else flock.NONE,
                         GRANDCHILD if many or shape == 'skip' else flock.NONE,
                         first_flags, 0x10 if shape == 'pending' else 0)
    if width:
        object_datum(SIBLING, flock.DATUM, flags=0x40 if shape in ('pending', 'skip') else 0)
    if many or shape == 'skip':
        object_datum(GRANDCHILD, CHILD, COUSIN if many else flock.NONE, flags=0x40 if shape == 'skip' else 0)
    if many:
        object_datum(COUSIN, CHILD)
    if shape == 'child_lights':
        put(flock.MEMBER + 4, 0)
        put(first + 0x11c, 24, 2)
        put(first + 0x11e, 0x200, 2)
        for slot, attached, handle in ((0, 2, light.LIGHT_KEY), (1, 0, flock.NONE), (2, 0, light.LIGHT_KEY)):
            node = first + 0x200 + slot * 8
            put(node, attached, 1)
            put(node + 4, handle)
        put(detach.LIGHT_POOL + 0x44, detach.LIGHT_ROWS)
        lamp = detach.LIGHT_ROWS + 0x110
        put(lamp, light.LIGHT_KEY >> 16, 2)
        put(lamp + 2, 0x0a, 1)
        banks[0x4ecbdc] = struct.pack('<I', detach.LIGHT_POOL)
    if shape == 'placement':
        banks[0x4ecbdc] = bytes(4)
    if supported_layout:
        put(flock.MEMBER + 4, 0)
        rows, bits = flock.BASE + 0x9000, flock.BASE + 0x8100
        for offset, value in ((0x20, 36), (0x24, 0x110), (0x38, 35), (0x44, rows), (0x48, bits)):
            put(detach.LIGHT_POOL + offset, value)
        banks[0x4ecbdc] = struct.pack('<I', detach.LIGHT_POOL)
        if shape == 'placement_bad_stride':
            put(detach.LIGHT_POOL + 0x24, 0x10f)
        if shape == 'placement_no_partition':
            banks[0x4ecbe0] = bytes(12)
        put(bits, 0 if shape == 'placement_empty' else (1 << 1) | (1 << 3))
        put(bits+4, 0 if shape == 'placement_empty' else 1 << (33 - 32))
        for index, owner, flags, head in (
            (1, CHILD if shape in ('placement_occupied', 'placement_no_partition') else CHILD ^ 0x10000,
             0x0a, 0x62840002),
            (3, CHILD, 0x08, 0x62840002),
            (4, CHILD, 0x0a, 0x62840002),
            (33, CHILD, 0x0a if shape == 'placement_occupied' else 0x08, flock.NONE),
        ):
            row = rows + index * 0x110
            put(row, light.LIGHT_KEY >> 16, 2)
            put(row+2, flags, 1)
            put(row+0x10, head)
            put(row+0x58, owner)
    banks[flock.BASE] = bytes(raw)
    return banks


def capture(cpu, image, code, shape, seed, composed):
    banks = declarations(shape, seed)
    for at, raw in banks.items():
        cpu.write(at, raw)
    gp = [0x82234110 + seed*0x100 + r*0x2745 if r != 4 else flock.STACK for r in range(8)]
    cpu.prepare(flock.ENTRY, flock.STACK, dict(zip(flock.REGS, gp, strict=True)))
    cpu.trace(6, cpu.debug_offset + 7*8, 0)
    regs = cpu.registers()
    stores, sites, calls, frames, returns, visited, owned_frames, owned_returns = [], [], [], [], [], [], [], []
    partition_frames, partition_returns = [], []

    def snapshot():
        return [getattr(regs, r) & flock.NONE for r in flock.REGS], regs.eflags & FLAGS

    def bank_state():
        return {at: cpu.read(at, len(raw)) for at, raw in banks.items()}

    def step():
        nonlocal regs
        pc = regs.rip
        instruction = code.at(pc)
        assert cpu.read(pc, instruction.size) == image.read(pc, instruction.size)
        sites.append(pc)
        assert len(sites) < 4000, (shape, hex(pc))
        if pc == 0xc0f70:
            visited.append(struct.unpack('<I', cpu.read(regs.rsp+0x14, 4))[0])
        if pc == 0xc1076 and cpu.read(regs.rsp, 4) == struct.pack('<I', 0xc1059):
            returns.append(snapshot())
        if pc in (0xc3750, 0xc37a5):
            args = struct.unpack('<4I', cpu.read(regs.rsp, 16))
            assert args == (0xc1039, CHILD, 1, 0), args
            frame, flags = snapshot()
            (owned_frames if pc == 0xc3750 else owned_returns).append(dict(gp=frame, flags=flags, args=args))
        if pc == 0x1d30f0 and cpu.read(regs.rsp, 4) == struct.pack('<I', 0xc37ff):
            partition_frames.append(snapshot())
        if pc == 0xc37ff:
            partition_returns.append(snapshot())
        addresses = [(regs.rsp - 4, 4)] if instruction.mnemonic in ('call', 'push') else []
        for operand in instruction.operands:
            if operand.type != 3 or not operand.access & 2:
                continue
            if instruction.mnemonic.startswith('rep stos') and not regs.rcx:
                continue
            field = operand.mem
            reg = lambda r: getattr(regs, flock.REGISTERS[instruction.reg_name(r)]) if r else 0
            addresses.append(((reg(field.base) + reg(field.index)*field.scale + field.disp) & flock.NONE, operand.size))
        old = [(at, size, cpu.read(at, size)) for at, size in addresses]
        cpu.trace(9)
        regs = cpu.wait_stop()
        stores.extend([pc, at, before.hex(), cpu.read(at, size).hex()] for at, size, before in old)
        if pc == 0x29cc04:
            frame, flags = snapshot()
            calls.append(dict(gp=frame, flags=flags))
        if pc == 0xba62a:
            frame, flags = snapshot()
            calls[-1].update(after_gp=frame, after_flags=flags)
        if pc == 0xc1054:
            frame, flags = snapshot()
            args = struct.unpack('<6I', cpu.read(regs.rsp, 24))
            assert args[0] == 0xc1059 and args[2:5] == (1, 0, 1) and args[5] & 0xff == 1, args
            frames.append(dict(gp=frame, flags=flags, args=args))

    while regs.rip != flock.DELETE:
        step()
    ba_gp, ba_flags = snapshot()
    ba_stores, ba_banks = stores.copy(), bank_state()
    while regs.rip != detach.ENTRY:
        step()
    assert sites[-1] == 0xba5b0
    entry_gp, entry_flags = snapshot()
    direct_stores, direct_banks = len(stores), bank_state()
    complete = shape not in PLACEMENT_REFUSALS
    stop = detach.RETURN if complete else 0xc3750
    while regs.rip != stop:
        step()
    nested = shape in ('nested', 'root_partition')
    assert tuple(visited) == (flock.DATUM, *VISITED[shape]), (shape, visited)
    assert tuple(frame['args'][1] for frame in frames) == ((CHILD, GRANDCHILD) if nested else (CHILD,))
    expected_frees = {'root_partition': 6, 'child_lights': 2, 'placement_occupied': 6}.get(shape, 0)
    assert sum(store[0] == 0x16e8f8 for store in stores) == expected_frees
    assert sites.count(0xc0fb0) == 1
    assert sites.count(0xc0fff) == (shape in ('child_lights', 'root_partition'))
    assert sites.count(0xc1069) == len(VISITED[shape]) - (2 if nested else 1)
    assert (0xc0fea in sites and 0xc0ffd in sites) == (shape in ('child_lights', 'root_partition'))
    assert sites.count(0xc37fa) == (2 if shape == 'placement_occupied' else 0)
    assert sites.count(0xc37ff) == (2 if shape == 'placement_occupied' else 0)
    assert len(owned_frames) == len(owned_returns) == (shape in PLACEMENTS)
    if owned_returns:
        assert owned_returns[0]['gp'][0] == {'placement_empty': 0, 'placement_mixed': 2, 'placement_occupied': 3}[shape]
    if not complete:
        assert sites[-1] == 0xc1034
        after_gp, flags = (ba_gp, ba_flags) if composed else (entry_gp, entry_flags)
        before, after = (banks, ba_banks) if composed else (direct_banks, direct_banks)
        writes = ba_stores if composed else []
    else:
        assert sites.count(0xc1076) == 1 + len(frames)
        if composed:
            while regs.rip != flock.STOP:
                step()
        after_gp, flags = snapshot()
        before, after = (banks if composed else direct_banks), bank_state()
        writes = stores if composed else stores[direct_stores:]
    case = dict(name=f'{shape}_{seed}', shape=shape, complete=complete, stores=writes,
                after_gp=after_gp, nested_frames=frames if complete else [], original_nested_frames=frames,
                nested_returns=returns if complete else [], visited=visited if complete else [],
                owned_sites=[pc for pc in sites if 0xc3750 <= pc < 0xc381b],
                owned_frames=owned_frames, owned_returns=owned_returns,
                partition_frames=partition_frames, partition_returns=partition_returns,
                banks=[(at, raw.hex(), after[at].hex()) for at, raw in before.items()])
    if composed:
        return dict(case, gp=gp, flags=flags, calls=calls, target=flock.STOP if complete else flock.DELETE)
    return dict(case, gp=entry_gp, flags=entry_flags, after_flags=flags)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--composed', action='store_true')
    parser.add_argument('--reference-only', action='store_true')
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    image = flock.Xbe(flock.NEW_DEFAULT)
    assert hashlib.sha256(image.data).hexdigest() == flock.NEW_PIN
    with OriginalAudioCpu(image, scratch/'original.elf', 0x27f, 0x1f80) as cpu:
        code = flock._Code(image, '.text')
        rows = [capture(cpu, image, code, shape, seed, args.composed) for shape in SHAPES for seed in range(4)]
    report = dict(passed=True, original_sha256=flock.NEW_PIN, original_instructions_patched=False,
                  composed=args.composed, reference_only=args.reference_only,
                  shapes=Counter(row['shape'] for row in rows), complete_returns=sum(row['complete'] for row in rows),
                  retained_placement_boundary=[0xc1034, 0xc3750],
                  native_declines=sum(not row['complete'] for row in rows),
                  completed_ba570_calls=sum(sum('after_gp' in call for call in row.get('calls', [])) for row in rows),
                  nested_entries=sum(len(row['original_nested_frames']) for row in rows),
                  owned_light_returns=sum(len(row['owned_returns']) for row in rows),
                  owned_light_instruction_observations=sum(len(row['owned_sites']) for row in rows),
                  owned_light_partition_calls=sum(len(row['partition_frames']) for row in rows),
                  sibling_advances=sum(sum(store[0] == 0xc1069 for store in row['stores']) for row in rows),
                  datum_frees=sum(sum(store[0] == 0x16e8f8 for store in row['stores']) for row in rows),
                  ordered_stores=sum(len(row['stores']) for row in rows), owned_scratch=str(scratch), retained_large_artifacts=[])
    if not args.reference_only:
        fixture = scratch/'fixtures.json'
        fixture.write_text(json.dumps(rows, separators=(',', ':')))
        source = scratch/'compare.cpp'
        source.write_text(probe(args.composed))
        units = (detach.DETACHMENT, flock.DELETION) if args.composed else (detach.DETACHMENT,)
        names = ('src/campaign/native_campaign_flock_owned_lights_tu15.hpp',
                 light.NATIVE, detach.HEADER, flock.NATIVE, flock.FLOCK_CALLER, *units,
                 'src/physics/runtime/native_tu15_partition_removal.hpp',
                 'src/physics/runtime/native_tu15_partition_removal_systems.hpp',
                 'src/physics/runtime/native_tu15_datum_delete_abi.hpp',
                 'include/halo2/native_tu15_datum_delete_kernel.hpp',
                 *(str(Path(module.__file__).resolve().relative_to(ROOT)) for module in (light, detach, flock)),
                 str(Path(__file__).resolve().relative_to(ROOT)))
        pins = {name: hashlib.sha256((ROOT/name).read_bytes()).hexdigest() for name in names}
        compilers = {}
        for compiler in ('g++', 'clang++'):
            output = scratch/compiler
            subprocess.run([compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                            '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-Iinclude', '-Isrc',
                            str(source), *units, '-o', str(output)], check=True, cwd=ROOT)
            compilers[compiler] = subprocess.check_output([output, fixture], text=True).strip()
            print(compilers[compiler], flush=True)
        assert all(hashlib.sha256((ROOT/name).read_bytes()).hexdigest() == pin for name, pin in pins.items())
        report.update(compilers=compilers, source_sha256=pins)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2)+'\n')


if __name__ == '__main__':
    main()
