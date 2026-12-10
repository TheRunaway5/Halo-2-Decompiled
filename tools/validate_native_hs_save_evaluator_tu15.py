#!/usr/bin/env python3
"""Qualify the native save evaluator from the original HS dispatcher through RET12."""

import argparse
import copy
import hashlib
import json
import os
import re
import struct
from pathlib import Path

from capstone import CS_AC_READ, CS_AC_WRITE
from capstone.x86_const import X86_OP_MEM

from generate_physics_live_support_tu15 import complete_body
from validate_native_campaign_ai_save_actor_tu15 import NEW_DEFAULT, NEW_PIN, OBSERVER, ROOT, Xbe, _Code, digest, physical, run
from validate_native_campaign_save_safety_tu15 import cases as save_cases, reference as save_reference

DISPATCH, EVALUATOR, SINK = 0x211B10, 0x2B3910, 0x211DA0
PREDICATE, PREDICATE_RETURN, CONTINUATION = 0x22CB90, 0x2B391D, 0x211C1E
TYPE_BOOLEAN, OPCODE = 5, 585
DESCRIPTOR, TABLE = 0x459808, 0x480C00
THREAD_BINDING, CURRENT, ENABLED, SYNTAX_BINDING = 0x505E5C, 0x505E64, 0x505E60, 0x505E6C
BANK = 0x1400000
THREAD_POOL, SYNTAX_POOL, THREADS, SYNTAX, FRAME, PREVIOUS, OUTPUT = (
    BANK + offset for offset in (0, 0x100, 0x400, 0x3600, 0x3800, 0x3900, 0x3a00))
OWNER_PINS = {
    DISPATCH: '93048082cc92819c460143cfab39ac74b8f9423daaa7604ac6e7fbc1797147fe',
    EVALUATOR: 'b1c181e0f539b608e20f63e786dd4a35dafb7206b4c54a6149f9396db75b91d5',
    SINK: '677dd5b49cc70bf9eba9b0dad622ac020a519133d31d807e1a25ebb38cd08ecc',
}


def prepare(image, scratch):
    save_reference(image, scratch)
    metadata = scratch / 'metadata.json'
    layout = json.loads(metadata.read_text())
    code = _Code(image, '.text')
    registers = {name: index for index, name in enumerate(('eax', 'ecx', 'edx', 'ebx', 'esp', 'ebp', 'esi', 'edi'))}
    owners = {}
    for entry, pin in OWNER_PINS.items():
        sites = sorted(complete_body(code, entry).code)
        assert hashlib.sha256(b''.join(bytes(code.at(pc).bytes) for pc in sites)).hexdigest() == pin
        owners[entry] = sites
        for pc in sites:
            ins = code.at(pc)
            operands = []
            for operand in ins.operands:
                if operand.type != X86_OP_MEM or ins.mnemonic == 'lea':
                    continue
                read = bool(operand.access & CS_AC_READ) or ins.mnemonic in ('test', 'cmp')
                write = bool(operand.access & CS_AC_WRITE) and ins.mnemonic not in ('test', 'cmp')
                operands.append(dict(base=registers.get(ins.reg_name(operand.mem.base), -1),
                    index=registers.get(ins.reg_name(operand.mem.index), -1), scale=operand.mem.scale,
                    displacement=operand.mem.disp & 0xffffffff, bytes=operand.size, read=read, write=write))
            if ins.mnemonic in ('push', 'call', 'pop', 'ret'):
                pushes = ins.mnemonic in ('push', 'call')
                operands.append(dict(base=4, index=-1, scale=1, displacement=0xfffffffc if pushes else 0,
                    bytes=4, read=not pushes, write=pushes))
            layout['sites'].append(dict(instruction=pc, bytes=ins.bytes.hex(), operands=operands))
    metadata.write_text(json.dumps(layout))

    # Map only the missing script metadata and the declared script fixture bank.
    link, assembly = scratch / 'link.ld', scratch / 'original.s'
    link_source = link.read_text().rstrip()
    regions = {address & ~4095: 4096 for address in (0x4f3218, THREAD_BINDING, DESCRIPTOR, TABLE + OPCODE * 4)}
    regions[BANK] = 0x4000
    for number, (address, length) in enumerate(regions.items()):
        if f'0x{address:x}:' in link_source:
            continue
        name = f'.hs_wrap_{number}'
        link_source = link_source[:-1] + f' {name} 0x{address:x}:{{*({name})}} }}'
        with assembly.open('a') as output:
            output.write(f'.section {name},"aw"\n.space {length}\n')
    link.write_text(link_source + '\n')
    run(['as', '--32', assembly, '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', link, scratch / 'original.o', '-o', scratch / 'reference'])

    # The original sink starts with the candidate's real return-side SIMD
    # packet. The generic observer otherwise generates deterministic seed lanes.
    observer = scratch / 'save-evaluator-observer.cpp'
    code = OBSERVER.read_text()
    marker = 'request(PTRACE_SETFPREGS,child.pid,nullptr,&fp);'
    assert code.count(marker) == 1
    code = code.replace(marker, '''if(c.contains("initial_xmm")) {
        for(unsigned lane=0;lane<8;++lane)for(unsigned word=0;word<4;++word)
            fp.xmm_space[lane*4+word]=c.at("initial_xmm").at(lane).at(word);
    }''' + marker)
    fault = 'if(WSTOPSIG(status)==SIGSEGV){'
    assert code.count(fault) == 1
    observer.write_text(code.replace(fault, fault + '''
      std::cerr << c.value("name", std::string("sink")) << " fault at " << std::hex << pc << '\\n';
    '''))
    run(['c++', '-std=c++20', '-O2', observer, '-o', scratch / 'observer'])
    return owners


def cases(image):
    seeds = {row['name']: row for row in save_cases()}
    registered = image.read(TABLE + OPCODE * 4, 4)
    descriptor = image.read(DESCRIPTOR, 8)
    assert struct.unpack('<I', registered) == (DESCRIPTOR,)
    assert struct.unpack('<HHI', descriptor) == (TYPE_BOOLEAN, 0, EVALUATOR)
    profiles = (
        ('timer_22cb90_empty', False),
        ('actor_22cb90_scaled_attached_target_transform', False),
        ('actor_22cb90_late_tracking_via_all_children', False),
        ('projectile_caller_first_valid_salted_projectile', False),
        ('item_caller_positive_weapon', False),
        ('effect_parent_encoded_then_valid_world', False),
        ('ready_parent_ready_x87', False),
        ('flags_flags_00_01', False),
        ('records_parent_first_record', False),
        ('records_parent_no_players', True),
        ('records_parent_strict_distance_limit', True),
        ('records_parent_mode_bit_2_clear', True),
        ('records_parent_unordered_position', True),
        ('records_parent_last_of_sixteen_players', False),
    )
    rows = []
    for name, expected in profiles:
        seed = copy.deepcopy(seeds[name])
        number = len(rows)
        sp = seed['gp'][4]
        blobs = {bank['address']: bytearray.fromhex(bank['before']) for bank in seed['banks']}
        stack_base = max(address for address in blobs if address <= sp)
        stack = blobs.pop(stack_base)
        padding = bytes((23 + number * 19 + n * 47) & 255 for n in range(1024 - (sp - stack_base)))
        blobs[sp - 1024] = bytearray(padding + stack + bytes(range(32)))
        hs = bytearray((number * 23 + n * 13 + 1) & 255 for n in range(0x4000))
        blobs[BANK] = hs
        thread_index, syntax_index = number % 9, number % 5
        thread_datum = ((0xa128 + number) << 16) | thread_index
        syntax_datum = ((0xd330 + number) << 16) | syntax_index
        thread, node = THREADS + thread_index * 0x418, SYNTAX + syntax_index * 20
        output = {2: PREVIOUS + 8, 6: sp - 36, 11: sp - 36}.get(number, OUTPUT)
        for address, value in ((THREAD_POOL + 0x44, THREADS), (SYNTAX_POOL + 0x44, SYNTAX),
                (thread + 0x10, FRAME), (FRAME, PREVIOUS), (FRAME + 4, syntax_datum), (PREVIOUS + 8, output),
                (OUTPUT, 0x9b013113 + number)):
            struct.pack_into('<I', hs, address - BANK, value)
        struct.pack_into('<BB', hs, thread + 2 - BANK, 2, 0xe0 | (number % 2))
        struct.pack_into('<HHHH', hs, node - BANK, syntax_datum >> 16, OPCODE, TYPE_BOOLEAN, 8)
        for address, value in ((THREAD_BINDING, THREAD_POOL), (SYNTAX_BINDING, SYNTAX_POOL),
                (ENABLED, 1), (CURRENT, 0xa1470091)):
            blobs[address] = bytearray(struct.pack('<I', value))
        game = struct.unpack('<I', blobs.setdefault(0x4f3218, bytearray(4)))[0]
        if game:
            blobs.setdefault(game + 0x1120, bytearray(1))
        blobs[TABLE + OPCODE * 4] = bytearray(registered)
        blobs[DESCRIPTOR] = bytearray(descriptor)
        seed['gp'][7] = thread_datum
        seed.update(id=number, name=name, entry=DISPATCH, gameplay_entry=EVALUATOR, return_pc=CONTINUATION,
            expected=expected, thread=thread, thread_datum=thread_datum, output=output,
            banks=[dict(address=address, before=values.hex()) for address, values in sorted(blobs.items())])
        rows.append(seed)
    return rows


def capture(scratch, inputs, address, suffix):
    cases = copy.deepcopy(inputs)
    for row in cases:
        row['return_pc'] = address
    rows = physical(scratch, cases, suffix)
    assert all(row['completed'] and row['physical_verified'] for row in rows)
    return rows


def words(hex_bytes):
    return struct.unpack('<' + 'I' * (len(hex_bytes) // 8), bytes.fromhex(hex_bytes))


def packet(row):
    return dict(gp=row['boundary_gp'], eflags=row['returned_eflags'], fp=row['after_fp'],
        xmm=row['returned_xmm'], live_x87=row['live_x87'])


def comparisons(image, rows, starts, predicate_results, sink_entries):
    cases = []
    high_results = set()
    for full, start, result, sink in zip(rows, starts, predicate_results, sink_entries, strict=True):
        name, expected = full['name'], int(full['expected'])
        assert full['callee_entry']['instruction'] == EVALUATOR
        assert full['boundary_gp'][4] == start['boundary_gp'][4] + 16, name
        assert result['boundary_gp'][0] & 0xff == expected, name
        if result['boundary_gp'][0] >> 8:
            high_results.add(expected)
        assert sink['boundary_gp'][0] == expected and sink['boundary_gp'][1] == full['thread_datum'], name
        prefix = len(start['writes'])
        assert start['writes'] == full['writes'][:prefix], name
        complete_stores = full['writes'][prefix:]
        wrapper_stores = [store for store in complete_stores if EVALUATOR <= store['instruction'] <= EVALUATOR + 0x1d]
        assert [store['instruction'] for store in wrapper_stores] == [0x2b3910, 0x2b3911, 0x2b3918, 0x2b3921, 0x2b3927], name
        assert words(wrapper_stores[2]['written']) == (PREDICATE_RETURN,)
        assert wrapper_stores[3]['written'] == f'{expected:02x}'
        assert words(wrapper_stores[-1]['written']) == (0x2b392c,)
        publications = [(store['instruction'], store['address'], words(store['written'])[0])
            for store in complete_stores if store['instruction'] in (0x211e5e, 0x211e6c)]
        assert publications == [(0x211e5e, full['output'], expected), (0x211e6c, full['thread'] + 0x10, PREVIOUS)], name
        banks = [dict(address=bank['address'], before=initial['after'], after=bank['after'])
            for bank, initial in zip(full['banks'], start['banks'], strict=True)]
        for address in (0x450000, 0x46a000):
            contents = image.read(address, 4096).hex()
            banks.append(dict(address=address, before=contents, after=contents))
        cases.append(dict(id=full['id'], name=name, expected=expected, stores=complete_stores, banks=banks,
            before=packet(start), after=packet(full), sink=packet(sink)))
    assert high_results == {0}, high_results
    return cases


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    assert digest(NEW_DEFAULT) == NEW_PIN
    image = Xbe(NEW_DEFAULT)
    owners = prepare(image, scratch)
    inputs = cases(image)
    rows = capture(scratch, inputs, CONTINUATION, 'whole-evaluator')
    starts = capture(scratch, inputs, EVALUATOR, 'real-dispatch-call')
    predicate = capture(scratch, inputs, PREDICATE_RETURN, 'real-predicate-return')
    sink = capture(scratch, inputs, SINK, 'real-result-call')
    fixture = scratch / 'evaluator-comparisons.json'
    fixture.write_text(json.dumps(comparisons(image, rows, starts, predicate, sink)))

    cmake = ROOT / 'cmake/CampaignNativeAiSaveSafety.cmake'
    sources = [ROOT / path for path in re.findall(r'src/campaign/ai/\S+\.cpp', cmake.read_text())]
    sources += [ROOT / path for path in (
        'src/campaign/scripting/native_campaign_hs_save_evaluator_tu15.cpp',
        'src/core/native_tu15_data_array_iteration.cpp',
        'src/gameplay/weapons/native_weapon_effect_dispatch_tu15.cpp',
        'src/campaign/ai/native_campaign_object_world_point_tu15.cpp',
        'src/campaign/ai/native_campaign_ai_perception_policy_tu15.cpp',
        'src/campaign/ai/native_campaign_ai_perception_refs_tu15.cpp',
    )]
    checker = ROOT / 'tests/native_campaign_hs_save_evaluator_tu15_tests.cpp'
    proof = [*sources, cmake, checker, Path(__file__).resolve(), OBSERVER,
        ROOT / 'tools/validate_native_campaign_save_safety_tu15.py',
        ROOT / 'include/halo2/native_campaign_hs_save_evaluator_tu15.hpp']
    source_hashes = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    results = {}
    # The focused link supplies a fixture memory owner. Shared production
    # code's vptr instrumentation otherwise retains World memory RTTI here.
    for profile, options in (('optimized', ['-O2']),
            ('sanitizers', ['-O1', '-fsanitize=address,undefined', '-fno-sanitize=vptr', '-fno-omit-frame-pointer'])):
        executable = scratch / f'native-{profile}'
        run(['c++', '-std=c++20', *options, '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections',
            '-fno-fast-math', '-ffp-contract=off', '-frounding-math', '-I', ROOT / 'include', '-I', ROOT / 'src',
            checker, *sources, '-o', executable])
        results[profile] = run([executable, fixture, scratch])
        print(results[profile], flush=True)
    assert source_hashes == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    visited = set().union(*(set(row['executed_sites']) for row in rows))
    report = dict(passed=True, original_image_sha256=NEW_PIN, xbox_opcode=OPCODE, authored_result_type=TYPE_BOOLEAN,
        owner_sha256=OWNER_PINS, physical_complete_returns=len(rows), physical_dispatch_handoffs=len(starts),
        physical_predicate_returns=len(predicate), physical_sink_entries=len(sink),
        true_returns=sum(row['expected'] for row in rows), false_returns=sum(not row['expected'] for row in rows),
        original_sites={hex(entry): [len(visited.intersection(sites)), len(sites)] for entry, sites in owners.items()},
        result_packing='genuine MOV DWORD 0 then MOV byte AL, exact Boolean DWORD 0/1 through 211DA0',
        false_returns_with_nonzero_high_eax=sum(row['boundary_gp'][0] >> 8 != 0 for row in predicate if not row['expected']),
        native_predicate=True, original_sink_only_inside_offline_verifier=True,
        sanitizer_vptr_instrumented=False,
        generic_sink_converted=False, production_binding=False, instruction_patches=[],
        source_hashes=source_hashes, native_results=results, owned_scratch=str(scratch), retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
