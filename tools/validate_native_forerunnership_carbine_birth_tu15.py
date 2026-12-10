#!/usr/bin/env python3
"""Compare native Forerunnership Carbine creation with physical original TU1.5."""

import argparse
import hashlib
import json
import os
import re
import struct
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import subprocess

from original_audio_cpu import OriginalAudioCpu
from validate_native_campaign_cache_header_validation_tu15 import step
from validate_native_campaign_menu_local_users_tu15 import REGS, REG_INDEX, destinations, frame
from validate_native_cinematic_clone_weapon_tu15 import (
    MccCache, NEW_DEFAULT, NEW_PIN, PREPARED, PREPARED_MAP_PIN, ROOT, Xbe, authored_map, digest, placement_constants, run,
)
from oracle_smg_firing_1_1 import _Code

SELECTED, FACTORY, NODE_REBUILD, FACTORY_RETURN = 0x13f020, 0xb9b70, 0xbf050, 0x13f03c
BASE, POOL, ROWS, BITMAP, HEAP_STATE, COUNTER, TIME, GAME, PARENT_BODY, HEAP = (
    0x1000000 + offset for offset in (0, 0x100, 0x200, 0x500, 0x600, 0x800, 0xa00, 0xb00, 0x1000, 0x3000))
TAGS, TAG_BYTES = 0x1100000, 0x1200000
STACK, PARENT = 0x200ef00, 0xa7310001
NONE, PARENT_MARKER = 0xffffffff, 0x0a0007ad


def support_sources():
    definition = ROOT / 'cmake/PhysicsLiveWorldTu15.cmake'
    declarations = definition.read_text()
    targets = ('array_storage', 'array_reserve', 'stack_arena', 'pair_consumer', 'shape_bounds',
        'object_velocity', 'main_heap', 'raw_allocator')
    sources = set()
    for target in targets:
        declaration, = re.findall(rf'add_library\(halo2_native_{target} STATIC\s+([^)]*)\)', declarations)
        sources.update(ROOT / path for path in re.findall(r'\b(src/[\w./-]+\.cpp)\b', declaration))
    return definition, sources


def loaded_carbine():
    row = authored_map(PREPARED, PREPARED_MAP_PIN)
    handle = int(row['first_starting_profile'][0]['definition'], 16)
    assert handle == 0xf7341501
    cache = MccCache(Path(row['path']))
    try:
        definition = cache.tags[handle]
        model = cache.tags[cache.u32(definition['offset'] + 0x38)]
        render = cache.tags[cache.u32(model['offset'] + 4)]
        collision = cache.tags[cache.u32(model['offset'] + 0xc)]
        tags = [definition, model, render, collision]
        assert [tag['group'] for tag in tags] == ['weap', 'hlmt', 'mode', 'coll']
        assert cache.u32(definition['offset'] + 0x50) == cache.u32(model['offset'] + 0x14) == NONE
        assert cache.u32(model['offset'] + 0x50) == 0
        projected = {tag['datum']: (tag['group'], cache.data[tag['offset']:tag['offset'] + tag['size']]) for tag in tags}
        return handle, projected, row
    finally:
        cache.close()


def inputs(image, definition, tags):
    scratch_bank = bytearray(0x9000)
    stack_bank = bytearray((index * 31 + 19) & 255 for index in range(0x1300))
    directory = bytearray((max(datum & 0xffff for datum in tags) + 1) * 16)
    banks = {BASE: scratch_bank, STACK - 0x1000: stack_bank, TAGS: directory}
    for ordinal, (datum, (group, data)) in enumerate(tags.items()):
        address = TAG_BYTES + ordinal * 0x40000
        banks[address] = data
        assert len(data) < 0x40000
        struct.pack_into('<4I', directory, (datum & 0xffff) * 16,
            int.from_bytes(group.encode(), 'big'), datum, address, len(data))
    for offset, value in ((0x20, 32), (0x24, 12), (0x34, 2), (0x38, 2), (0x3c, 1), (0x44, ROWS), (0x48, BITMAP)):
        struct.pack_into('<I', scratch_bank, POOL - BASE + offset, value)
    struct.pack_into('<H', scratch_bank, POOL - BASE + 0x40, 0x8123)
    struct.pack_into('<I', scratch_bank, BITMAP - BASE, 2)
    struct.pack_into('<HBBHHI', scratch_bank, ROWS - BASE + 12, PARENT >> 16, 0, 0, 0xffff, 0x464, PARENT_BODY)
    struct.pack_into('<5I', scratch_bank, HEAP_STATE - BASE + 0x28, HEAP, 0x6000, 0x6000, 0, 0)
    struct.pack_into('<I', scratch_bank, TIME - BASE + 8, 64)
    struct.pack_into('<I', scratch_bank, GAME - BASE + 8, 1)
    struct.pack_into('<hI', scratch_bank, PARENT_BODY - BASE + 0x138, 0, 0)
    struct.pack_into('<I', scratch_bank, PARENT_BODY - BASE + 0x13c, NONE)
    struct.pack_into('<4I', stack_bank, 0x10e8, 0x3000000, PARENT, PARENT_MARKER, 0)
    for address, pointer in ((0x4ecbd0, POOL), (0x4f0414, TAGS), (0x4eabbc, HEAP_STATE),
            (0x4eabc4, COUNTER), (0x51df54, TIME), (0x4f3218, GAME)):
        banks[address] = struct.pack('<I', pointer)
    for address, data in placement_constants(image).items():
        banks[address] = data
    for address, width in ((0x46a0cc, 4), (0x46a0e4, 4), (0x46a0e8, 4), (0x474c24, 2)):
        banks[address] = image.read(address, width)
    gp = dict(zip(REGS, (definition, 0x54180201, 0x74990020, 0x44128005, STACK, 0x2f328901, 0x87710007, 0x8128000a)))
    return banks, gp


def read_word(cpu, address):
    return int.from_bytes(cpu.read(address, 4), 'little')


def retained_destinations(operation, registers):
    if operation.mnemonic.startswith('rep ') and not registers.rcx:
        return []
    if operation.mnemonic in ('movhps', 'movlps', 'fst', 'fstp', 'fistp') and operation.operands[0].type == 3:
        operand = operation.operands[0]
        mem = operand.mem
        def gp(register):
            return getattr(registers, REG_INDEX[operation.reg_name(register)]) if register else 0
        return [((gp(mem.base) + gp(mem.index) * mem.scale + mem.disp) & 0xffffffff, operand.size)]
    return destinations(operation, registers)


def reference(image, code, scratch, banks, gp, item_scale, full, canonical):
    stores, sites, entries = [], set(), []
    retained = banks[BASE]
    stack_address = STACK - 0x1000
    slots = [(canonical['base'], (canonical['reservation_bytes'] + 4095) & ~4095)] if full else []
    with OriginalAudioCpu(image, scratch / 'original-forerunnership-carbine', 0x027f, 0x1f80,
        extra_declared_regions=slots, source_bank_bytes=0x1020000) as cpu:
        for address, data in banks.items():
            cpu.write(address, data)
        for region in canonical['regions']:
            data = Path(region['path']).read_bytes()
            assert len(data) == region['bytes']
            cpu.write(region['address'], data)
        cpu.prepare(SELECTED, STACK, gp)
        cpu.trace(6, cpu.debug_offset + 7 * 8, 0)
        registers = cpu.registers()
        before = frame(cpu, registers)
        count = 0
        stop = FACTORY_RETURN if full else NODE_REBUILD
        child = None
        while registers.rip != stop:
            pc = registers.rip
            if pc == FACTORY:
                factory_entry = frame(cpu, registers)
                factory_stack = cpu.read(stack_address, len(banks[stack_address]))
            if pc in (FACTORY, 0xfa820, 0xfd100, 0xb96b0, NODE_REBUILD, 0x102ad0, 0xbc5c0, 0xc0270, 0xc0910, 0xba8c0, 0xc06c0):
                entries.append((pc, read_word(cpu, registers.rsp)))
            if pc == NODE_REBUILD and child is None:
                child = read_word(cpu, registers.rsp + 4)
            count += 1
            assert count <= 8000, hex(pc)
            sites.add(pc)
            op = code.at(pc)
            writes = retained_destinations(op, registers)
            registers = step(cpu, registers, code)
            for address, width in writes:
                if stack_address <= address and address + width <= stack_address + len(banks[stack_address]):
                    continue
                assert any(base <= address and address + width <= base + len(region) for base, region in banks.items()), (hex(pc), hex(address))
                stores.append([pc, address, cpu.read(address, width).hex()])
        if full:
            assert registers.rax == child and registers.rsp == STACK
            assert any(site == 0x102ad0 for site, _ in entries)
        else:
            entries.append((NODE_REBUILD, read_word(cpu, registers.rsp)))
            child = read_word(cpu, registers.rsp + 4)
        assert entries[:5] == [(FACTORY, 0x13f03c), (0xfa820, 0x10db96), (0xfd100, 0xfa8aa),
            (0xb96b0, 0xfd189), (NODE_REBUILD, 0xb975c)], entries
        assert child == 0x81230002
        body = read_word(cpu, ROWS + (child & 0xffff) * 12 + 8)
        assert read_word(cpu, body) == gp['rax'] and read_word(cpu, body + 0x164) == 0
        assert read_word(cpu, body + 0xa0) == item_scale
        return dict(initial=before, factory_entry=factory_entry, factory_calls=entries, child=child, body=body,
            item_scale=item_scale, stores=stores, sites=sorted(sites), instructions=count,
            returned_gp=frame(cpu, registers)['gp'], retained=cpu.read(BASE, len(retained)).hex()), factory_stack


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    parser.add_argument('--full', action='store_true')
    parser.add_argument('--compiler', choices=('g++', 'clang++'), action='append')
    parser.add_argument('--canonical-exporter', type=Path)
    args = parser.parse_args()
    if args.full and not args.canonical_exporter:
        parser.error('--full requires the native canonical cache exporter built from tools/export_native_forerunnership_carbine_cache_tu15.cpp')
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    image = Xbe(NEW_DEFAULT)
    assert digest(NEW_DEFAULT) == NEW_PIN
    code = _Code(image, '.text')
    selected, tags, authored = loaded_carbine()
    banks, gp = inputs(image, selected, tags)
    canonical = {'regions': []}
    if args.full:
        exporter_hash = digest(args.canonical_exporter)
        canonical = json.loads(run([args.canonical_exporter, authored['path']]))
        assert [row['definition'] for row in canonical['ranges']] == list(tags)
        for region in canonical['regions']:
            path = (scratch / region['path']).resolve(strict=True)
            assert path.parent == scratch and path.stat().st_size == region['bytes']
            region['path'] = str(path)
            region['sha256'] = digest(path)
        del banks[TAGS]
        for ordinal in range(len(tags)):
            del banks[TAG_BYTES + ordinal * 0x40000]
        banks[0x4f0414] = struct.pack('<I', canonical['table'])
        for name in ('.rdata', '.data'):
            section = image.section(name)
            beginning = section.va
            end = beginning + section.vsize
            data = bytearray(image.section_bytes(section)).ljust(section.vsize, b'\0')
            for address, overlay in tuple(banks.items()):
                if beginning <= address and address + len(overlay) <= end:
                    offset = address - beginning
                    data[offset:offset + len(overlay)] = overlay
                    del banks[address]
            banks[beginning] = data
    names = ('tools/compare_native_forerunnership_carbine_birth_tu15.cpp',
             'src/gameplay/objects/native_object_factory_birth_tu15.cpp',
             'src/gameplay/objects/native_object_factory_core_tu15.cpp',
             'src/gameplay/objects/native_object_factory_tu15.cpp',
             'src/gameplay/objects/native_object_factory_weapon_tu15.cpp',
             'src/core/native_tu15_data_array_allocate.cpp', 'src/core/native_tu15_data_array_delete.cpp',
             'src/rendering/native_tu15_object_scale.cpp',
             'src/rendering/effects/native_tu15_lens_query_slots.cpp', 'src/physics/native_tu15_object_spatial_packet.cpp',
             'src/campaign/scripting/native_campaign_script_builtins_tu15.cpp')
    sources = [ROOT / path for path in names]
    build_manifest = []
    if args.full:
        sources = sorted(set(sources) | set((ROOT / 'src/gameplay/objects').glob('native_object_factory_*tu15.cpp')))
        sources.extend(ROOT / name for name in (
            'src/core/native_tu15_function_curves.cpp', 'src/core/native_tu15_function_evaluation_extended.cpp',
            'src/core/native_tu15_page_allocator.cpp', 'src/physics/native_tu15_array_growth.cpp',
            'src/physics/native_tu15_body_constraint_update.cpp', 'src/physics/native_tu15_body_references.cpp',
            'src/physics/native_tu15_object_motion.cpp', 'src/physics/native_tu15_object_detachment.cpp',
            'src/physics/native_tu15_object_deletion.cpp', 'src/campaign/ai/native_campaign_unit_action_support_tu15.cpp',
            'src/campaign/ai/native_campaign_object_world_point_tu15.cpp', 'src/core/native_tu15_function_control_point.cpp',
            'src/physics/native_tu15_world_deferred.cpp', 'src/physics/native_tu15_dirty_island_objects.cpp',
            'src/physics/native_tu15_component_state.cpp', 'src/physics/native_tu15_component_reset.cpp',
            'src/physics/native_tu15_component_body_motion_snapshot.cpp', 'src/physics/native_tu15_camera_basis.cpp',
            'src/rendering/world/native_tu15_camera_projection.cpp',
            'src/physics/native_tu15_pair_creation_queues.cpp', 'src/physics/native_tu15_body_properties.cpp',
            'src/physics/native_tu15_island_construction.cpp',
        ))
        definition, libraries = support_sources()
        build_manifest.append(definition)
        sources = sorted(set(sources) | libraries)
    proof = [*sources, *build_manifest, Path(__file__).resolve(), ROOT / 'include/halo2/native_object_factory_birth_tu15.hpp',
        ROOT / 'include/halo2/native_object_factory_weapon_tu15.hpp', ROOT / 'tools/original_audio_cpu.py',
        ROOT / 'tools/validate_native_cinematic_clone_weapon_tu15.py']
    if args.full:
        proof.extend((ROOT / 'tools/export_native_forerunnership_carbine_cache_tu15.cpp',
            ROOT / 'src/runtime/mcc_runtime_delivery.cpp', ROOT / 'include/halo2/mcc_runtime_delivery.hpp'))
    hashes = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    item_scale, = struct.unpack_from('<I', tags[selected][1], 0xc8)
    assert item_scale == 0x3fb33333
    gold, factory_stack = reference(image, code, scratch, banks, gp, item_scale, args.full, canonical)
    boundary = '13F03C' if args.full else 'BF050'
    print(f"Original allocated {gold['child']:08x}; retained {len(gold['stores'])} writes through {boundary}", flush=True)
    banks[STACK - 0x1000] = factory_stack
    compact = scratch / 'carbine-factory-comparison.json'
    compact.write_text(json.dumps(dict(banks=[[address, data.hex()] for address, data in banks.items()],
        canonical_regions=canonical['regions'], original=gold, stop=boundary)))
    verified = {}
    for compiler in args.compiler or ('g++', 'clang++'):
        binary = scratch / compiler
        define = ['-DHALO2_COMPARE_CARBINE_FULL'] if args.full else []
        flags = [compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-ffunction-sections', '-fdata-sections', '-I', ROOT / 'include', '-I', ROOT / 'src', *define]
        def compile_source(source):
            target = scratch / f'{compiler}-{source.stem}.o'
            run([*flags, '-c', source, '-o', target])
            return str(target)
        with ThreadPoolExecutor(max_workers=4) as jobs:
            objects = list(jobs.map(compile_source, sources))
        result = subprocess.run([compiler, '-Wl,--gc-sections', *objects, '-o', str(binary)],
            text=True, capture_output=True, timeout=180)
        if result.returncode:
            raise RuntimeError('\n'.join(sorted(set(line.split('undefined reference to ', 1)[1]
                for line in result.stderr.splitlines() if 'undefined reference to ' in line))) or result.stderr)
        verified[compiler] = run([binary, compact])
        print(verified[compiler], flush=True)
    assert hashes == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    if args.full:
        assert exporter_hash == digest(args.canonical_exporter)
        for region in canonical['regions']:
            assert region['sha256'] == digest(Path(region['path']))
            del region['path']
        canonical['exporter_sha256'] = exporter_hash
    report = dict(passed=True, original_xbe_sha256=NEW_PIN, authored=authored,
        presented_object_memory_locked=False,
        canonical_cache=canonical if args.full else None,
        tag_inputs=[dict(handle=hex(handle), group=group, bytes=len(data), sha256=hashlib.sha256(data).hexdigest())
                    for handle, (group, data) in tags.items()],
        original_entry=hex(SELECTED), original_call_frames=[[hex(site), hex(ret)] for site, ret in gold['factory_calls']],
        original_instructions=gold['instructions'], ordered_retained_stores=len(gold['stores']),
        confirmed_allocated_datum=hex(gold['child']), confirmed_definition=hex(selected), item_birth_scale=hex(item_scale),
        original_boundary=hex(FACTORY_RETURN if args.full else NODE_REBUILD), native_results=verified, source_hashes=hashes,
        original_instruction_patches=[], original_child_result_supplied=False, full_factory_returned=args.full,
        production_binding=False, owned_scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
