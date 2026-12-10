#!/usr/bin/env python3
"""Compare save arena startup and repeated new-map resets to physical TU1.5."""
import argparse
import copy
import hashlib
import json
import os
import struct
from pathlib import Path

from capstone import CS_AC_READ, CS_AC_WRITE
from capstone.x86_const import X86_OP_MEM

from generate_physics_live_support_tu15 import complete_body
from validate_native_campaign_ai_save_timer_tu15 import (
    ROOT, Xbe, _Code, NEW_DEFAULT, NEW_PIN, STOP, SP, INPUTS, OBSERVER, TIMER_BINDING,
    build_reference, digest, physical, run,
)

START, RESET = 0x22C980, 0x22C9C0
BASE, CRC_FLAG, CRC_TABLE, REQUEST = 0x4F2950, 0x56E225, 0x56E258, 0x47C904
OWNERS = {
    START: '37c11565688978b74e494464032537f90e31bdcbae961bdcfd81f330edf36940',
    RESET: '47da249cf9ebf551154cff106a91c3417fee148bff033d39d8a3f2b843cd3ed6',
    0x166A80: 'd159e39d43d638b2eb27b20c9d834e1f028d53c023fa62be2d40e9dea9028395',
}


def reference(image, scratch):
    assert struct.unpack('<4I', image.read(0x44B818, 16)) == (START, 0x31D400, RESET, 0x31D400)
    assert image.read(REQUEST, 4) == bytes(4)
    code = _Code(image, '.text')
    registers = {name: index for index, name in enumerate(('eax', 'ecx', 'edx', 'ebx', 'esp', 'ebp', 'esi', 'edi'))}
    layout = dict(sites=[], stop=STOP, required_owners={})
    groups = {}
    for entry in (*OWNERS, 0x166AE0):
        sites = groups[entry] = sorted(complete_body(code, entry).code)
        if entry in OWNERS:
            assert hashlib.sha256(b''.join(bytes(code.at(pc).bytes) for pc in sites)).hexdigest() == OWNERS[entry]
        for pc in sites:
            ins = code.at(pc)
            accesses = []
            for operand in ins.operands:
                if operand.type != X86_OP_MEM or ins.mnemonic == 'lea':
                    continue
                reads = bool(operand.access & CS_AC_READ) or ins.mnemonic in ('cmp', 'test')
                writes = bool(operand.access & CS_AC_WRITE) and ins.mnemonic not in ('cmp', 'test')
                accesses.append(dict(base=registers.get(ins.reg_name(operand.mem.base), -1),
                    index=registers.get(ins.reg_name(operand.mem.index), -1), scale=operand.mem.scale,
                    displacement=operand.mem.disp & 0xffffffff, bytes=operand.size, read=reads, write=writes))
            if ins.mnemonic in ('push', 'call', 'pop', 'ret'):
                pushes = ins.mnemonic in ('push', 'call')
                accesses.append(dict(base=4, index=-1, scale=1, displacement=0xfffffffc if pushes else 0,
                    bytes=4, read=not pushes, write=pushes))
            layout['sites'].append(dict(instruction=pc, bytes=ins.bytes.hex(), operands=accesses))
    build_reference(image, layout, scratch)
    linker, assembly = scratch / 'link.ld', scratch / 'original.s'
    for section, address in (('.arena', BASE & ~4095), ('.crc', CRC_FLAG & ~4095)):
        source = linker.read_text()
        assert f'0x{address:x}:' not in source
        linker.write_text(source.rstrip()[:-1] + f' {section} 0x{address:x}:{{*({section})}} }}\n')
        with assembly.open('a') as output:
            output.write(f'.section {section},"aw"\n.space 4096\n')
    run(['as', '--32', assembly, '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', linker, scratch / 'original.o', '-o', scratch / 'reference'])
    return groups


def start(number, label, offset, checksum, table=None):
    stack = bytearray((n * 13 + 47) & 255 for n in range(144))
    struct.pack_into('<I', stack, 128, STOP)
    blobs = {
        SP - 128: stack, BASE: struct.pack('<4I', INPUTS, offset, 0x81234567, checksum),
        INPUTS: bytes((n * 7 + number) & 255 for n in range(4096)),
        CRC_FLAG: bytes((int(table is not None),)), CRC_TABLE: bytes(1024) if table is None else bytes.fromhex(table),
        TIMER_BINDING: bytes(4), REQUEST: bytes(4),
    }
    return dict(id=number, name=label, entry=START, gameplay_entry=START, return_pc=STOP, offset=offset,
        gp=[0xaed65f43, 0xbea0eabd, 0xdec1a230, 0xbccce012, SP, 0x2359ecde, 0x3623cded, 0x456bcf22],
        eflags=0x202, before_fp=[0x027f, 0, 0x1f80], live_x87=[],
        banks=[dict(address=address, before=data.hex()) for address, data in sorted(blobs.items())])


def reset(number, prior, label, timestamp=None, request_bits=None):
    row = copy.deepcopy(prior)
    row.update(id=number, name=label, entry=RESET, gameplay_entry=RESET, return_pc=STOP)
    for bank in row['banks']:
        bank['before'] = bank['after']
        if bank['address'] == REQUEST and request_bits is not None:
            bank['before'] = struct.pack('<I', request_bits).hex()
        if bank['address'] == INPUTS and timestamp is not None:
            contents = bytearray.fromhex(bank['before'])
            struct.pack_into('<I', contents, row['offset'], timestamp)
            bank['before'] = contents.hex()
    return row


CPP = r'''
#include "halo2/native_campaign_save_timer_lifecycle_tu15.hpp"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

using namespace halo2;
using Json = nlohmann::json;

std::vector<std::byte> bytes(const std::string& hex) {
    std::vector<std::byte> result;
    for (std::size_t n = 0; n < hex.size(); n += 2)
        result.push_back(std::byte(std::stoul(hex.substr(n, 2), nullptr, 16)));
    return result;
}

int main(int argc, char **argv) try {
    if (argc != 2)
        return 2;
    std::ifstream input(argv[1]);
    const auto cases = Json::parse(input);
    std::size_t writes{};
    for (const auto& row : cases) {
        const auto require = [&](bool match, const std::string& scope) {
            if (!match)
                throw std::runtime_error(row.at("name").get<std::string>() + " mismatch: " + scope);
        };
        SourceRuntimeMemory memory;
        for (const auto& bank : row.at("banks"))
            memory.mount(bank.at("address"), bytes(bank.at("before")), SourceRuntimeMemory::Access::ReadWrite,
                "physically observed timer owner input");
        std::vector<SourcePhysicsContactRecordStore> stores;
        const auto observe = [&](const auto& event) { stores.push_back(event); };
        const bool startup = row.at("entry") == 0x22c980u;
        if (startup)
            native_campaign_save_timer_initialize_tu15(memory, observe);
        else
            native_campaign_save_timer_new_map_tu15(memory, observe);
        const auto& wanted = row.at("writes");
        require(stores.size() == wanted.size(), "ordered store count");
        for (std::size_t n = 0; n < stores.size(); ++n) {
            const auto& event = stores[n];
            require(event.instruction == wanted[n].at("instruction") && event.address == wanted[n].at("address") &&
                event.before == bytes(wanted[n].at("before")) && event.written == bytes(wanted[n].at("written")),
                "ordered store " + std::to_string(n));
        }
        for (const auto& bank : row.at("banks")) {
            const auto expected = bytes(bank.at("after"));
            const auto address = bank.at("address").get<std::uint32_t>();
            require(std::ranges::equal(memory.view(address, expected.size()), expected), "retained bytes");
        }
        writes += stores.size();
    }
    std::cout << cases.size() << " timer lifecycle matches with " << writes << " ordered retained stores.\n";
    return 0;
} catch(const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    sources = [ROOT / path for path in (
        'src/campaign/ai/native_campaign_save_timer_lifecycle_tu15.cpp', 'src/core/native_tu15_crc32.cpp',
        'src/runtime/source_runtime_memory.cpp', 'src/runtime/source_runtime_snapshot_bytes.cpp')]
    proof = [*sources, OBSERVER, Path(__file__).resolve(), ROOT / 'src/platform/native_tu15_world_memory.cpp',
        ROOT / 'include/halo2/native_campaign_save_timer_lifecycle_tu15.hpp',
        ROOT / 'include/halo2/native_tu15_crc32.hpp', ROOT / 'include/halo2/source_runtime_memory.hpp',
        ROOT / 'tools/validate_native_campaign_ai_save_timer_tu15.py']
    pins = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    assert digest(NEW_DEFAULT) == NEW_PIN
    owners = reference(Xbe(NEW_DEFAULT), scratch)
    cold = physical(scratch, [start(0, 'cold_crc', 0x2c8, 0x92bc6ae8),
        start(1, 'cold_crc_last_word', 0xffc, 0x18faf121)], 'actual-cold-start')
    table = next(bank['after'] for bank in cold[0]['banks'] if bank['address'] == CRC_TABLE)
    warm = physical(scratch, [start(2, 'ready_crc', 0x0, 0x0, table),
        start(3, 'ready_crc_existing_checksum', 0x14, 0x12345678, table)], 'actual-ready-start')
    started = cold + warm
    first = physical(scratch, [reset(4 + n, row, 'first_reset_' + row['name']) for n, row in enumerate(started)],
        'actual-first-map')
    later = physical(scratch, [reset(8 + n, row, 'later_reset_' + row['name'], 3600 + n * 103, n + 1)
        for n, row in enumerate(first)], 'actual-later-map')
    observed = started + first + later
    comparisons = []
    for row in observed:
        assert row['completed']
        bank = {region['address']: region for region in row['banks']}
        stores = [event for event in row['writes'] if event['address'] >= SP or event['address'] < SP - 128]
        if row['entry'] == START:
            assert bank[INPUTS]['before'] == bank[INPUTS]['after']
            assert struct.unpack_from('<I', bytes.fromhex(bank[BASE]['after']), 4)[0] == row['offset'] + 4
            assert bank[TIMER_BINDING]['after'] == struct.pack('<I', INPUTS + row['offset']).hex()
            assert [event['instruction'] for event in stores[-2:]] == [0x166ACD, 0x22C9B0]
            assert stores[0]['instruction'] == 0x22C998
        else:
            assert [event['instruction'] for event in stores] == [0x22C9C5, 0x22C9CB]
            assert stores[0]['address'] == INPUTS + row['offset'] and stores[0]['written'] == 'ffffffff'
            assert stores[1]['address'] == REQUEST and stores[1]['written'] == '00000000'
            assert bank[BASE]['before'] == bank[BASE]['after']
            assert bank[TIMER_BINDING]['before'] == bank[TIMER_BINDING]['after']
        comparisons.append(dict(name=row['name'], entry=row['entry'], writes=stores,
            banks=[region for region in row['banks'] if region['address'] != SP - 128]))
    visited = set().union(*(row['executed_sites'] for row in observed))
    assert set(owners[START]) <= visited and set(owners[RESET]) <= visited and set(owners[0x166AE0]) <= visited
    fixture = scratch / 'timer-lifecycle-comparison.json'
    fixture.write_text(json.dumps(comparisons))
    checker = scratch / 'timer-lifecycle.cpp'
    checker.write_text(CPP)
    results = {}
    for name, compiler, options in (('gcc', 'g++', ['-O2']), ('clang', 'clang++', ['-O2']),
            ('sanitizers', 'g++', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer'])):
        program = scratch / f'timer-{name}'
        run([compiler, '-std=c++20', *options, '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections',
            '-I', ROOT / 'include', '-I', ROOT / 'src', checker, *sources, '-o', program])
        results[name] = run([program, fixture])
        print(results[name], flush=True)
    assert pins == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN, owner_pins=OWNERS,
        reference='offline physical unchanged i386', startup_returns=len(started), first_map_returns=len(first),
        subsequent_map_returns=len(later), ordered_stores=sum(len(row['writes']) for row in comparisons),
        original_sites={hex(entry): [len(set(sites) & visited), len(sites)] for entry, sites in owners.items()},
        native_results=results, source_hashes=pins, owned_scratch=str(scratch), retained_large_artifacts=[],
        world_startup_binding=False, live_save_tick_stamp=False, raw_stack_comparison=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
