#!/usr/bin/env python3
"""Compare the accepted save stamp with the whole physical campaign request controller."""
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
from validate_native_campaign_ai_save_actor_tu15 import CLOCK, OBJECT_POOL, PLAYER_BODY
from validate_native_campaign_ai_save_timer_tu15 import (
    ROOT, Xbe, _Code, NEW_DEFAULT, NEW_PIN, STOP, INPUTS, OBSERVER, TIMER_BINDING,
    digest, physical, run,
)
from validate_native_campaign_save_biped_motion_tu15 import (
    GAME, SESSION, cases as motion_cases, reference as motion_reference,
)

CONTROLLER, JOIN, PENDING = 0x22CA50, 0x22CB42, 0x556E00
CINEMATIC, HUD, SOUND = 0x51DF50, 0x50EECC, 0x51DF94
MEDIA = INPUTS + 0x10000
GAME_OPTIONS, LOCALS, CINEMATIC_STATE, SOUND_STATE, HUD_STATE, TIMESTAMP = (
    MEDIA + offset for offset in (0, 0x1800, 0x2000, 0x3000, 0x4000, 0x6000))
OWNER_PINS = {
    CONTROLLER: 'ed183570f8e6c20819302bd7568f22a76cf86a871fb1e4811209da17b1a82ad0',
    0x22CCD0: 'c36dd47cae8dd73eb238561bde654cc6e6d4a6a002286dc1282589cbf478333f',
    0x12E2A0: 'b38490be0f633d2e4b3236a2503f5671741fc52cf23f423bb34fe369d0d2ee9a',
    0x25ACB2: 'bb876bf67865ae6685edaae74dc2e02fde82482468a11f8ccb7e54e9cf6b649f',
    0x25AAF1: '1c9bcbc5b83ea18918a40c14a9e7736e56a091d74404df9315d36bb02ace8140',
}


def reference(image, scratch):
    motion_reference(image, scratch)
    metadata = scratch / 'metadata.json'
    layout = json.loads(metadata.read_text())
    layout['required_owners'] = {}
    code = _Code(image, '.text')
    registers = {name: index for index, name in enumerate(('eax', 'ecx', 'edx', 'ebx', 'esp', 'ebp', 'esi', 'edi'))}
    for entry, expected in OWNER_PINS.items():
        sites = sorted(complete_body(code, entry).code)
        assert hashlib.sha256(b''.join(bytes(code.at(pc).bytes) for pc in sites)).hexdigest() == expected
        for pc in sites:
            ins = code.at(pc)
            accesses = []
            for operand in ins.operands:
                if operand.type != X86_OP_MEM or ins.mnemonic == 'lea':
                    continue
                compare = ins.mnemonic in ('cmp', 'test', 'comiss')
                reads = bool(operand.access & CS_AC_READ) or compare
                writes = bool(operand.access & CS_AC_WRITE) and not compare
                if ins.mnemonic == 'fistp':
                    reads, writes = False, True
                accesses.append(dict(base=registers.get(ins.reg_name(operand.mem.base), -1),
                    index=registers.get(ins.reg_name(operand.mem.index), -1), scale=operand.mem.scale,
                    displacement=operand.mem.disp & 0xffffffff, bytes=operand.size, read=reads, write=writes))
            if ins.mnemonic in ('push', 'call', 'pop', 'ret', 'leave'):
                pushes = ins.mnemonic in ('push', 'call')
                base = 5 if ins.mnemonic == 'leave' else 4
                accesses.append(dict(base=base, index=-1, scale=1, displacement=0xfffffffc if pushes else 0,
                    bytes=4, read=not pushes, write=pushes))
            layout['sites'].append(dict(instruction=pc, bytes=ins.bytes.hex(), operands=accesses))
    metadata.write_text(json.dumps(layout))
    linker, assembly = scratch / 'link.ld', scratch / 'original.s'
    for section, address, size in (('.save_pending', PENDING & ~4095, 4096),
        ('.save_media', MEDIA, 0x8000)):
        source = linker.read_text()
        assert f'0x{address:x}:' not in source
        linker.write_text(source.rstrip()[:-1] + f' {section} 0x{address:x}:{{*({section})}} }}\n')
        with assembly.open('a') as output:
            output.write(f'.section {section},"aw"\n.space {size}\n')
    run(['as', '--32', assembly, '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', linker, scratch / 'original.o', '-o', scratch / 'reference'])


def cases():
    seed = next(row for row in motion_cases() if row['name'] == 'parent_ordered_near_speed_limit')
    profiles = (
        ('accepted_unsafe_request', 3, 0, 0, 815, 0, True, True),
        ('accepted_immediate_request', 4, 0, 0, 917, 0, True, True),
        ('retained_pending_saves_receive_new_stamp', 3, 0, 0, 0x10203040, 1, True, True),
        ('high_unsigned_clock', 4, 0, 0, 0x80000000, 0, True, True),
        ('cinematic_immediate_has_pending_only', 4, 1, 0, 1290, 0, True, False),
        ('cinematic_mode_three_waits', 3, 1, 0, 1330, 0, False, False),
        ('game_flag_cancels_cinematic_immediate', 4, 1, 1, 1510, 0, False, False),
        ('game_flag_cancels_ordinary_immediate', 4, 0, 1, 1640, 0, False, False),
    )
    result = []
    for number, (label, mode, cinematic, flag, tick, initial_pending, publish, stamp) in enumerate(profiles):
        row = copy.deepcopy(seed)
        blobs = {bank['address']: bytearray.fromhex(bank['before']) for bank in row['banks']}
        top = row['gp'][4]
        old_stack = blobs.pop(top - 448)
        stack = bytearray((n * 17 + 3) & 255 for n in range(784))
        stack[-len(old_stack):] = old_stack
        blobs[top - 768] = stack
        blobs.update({GAME: bytearray(4), SESSION: bytearray(4), CINEMATIC: bytearray(4),
            HUD: bytearray(4), SOUND: bytearray(4), TIMER_BINDING: bytearray(4),
            PENDING: bytearray((initial_pending,)), GAME_OPTIONS: bytearray(0x1124),
            LOCALS: bytearray(0x24), CINEMATIC_STATE: bytearray(0x20), SOUND_STATE: bytearray(0x400),
            HUD_STATE: bytearray([0x91] * 0x1388), TIMESTAMP: bytearray(4)})

        def word(base, at, value):
            struct.pack_into('<I', blobs[base], at, value)

        for slot, owner in ((GAME, GAME_OPTIONS), (SESSION, LOCALS), (CINEMATIC, CINEMATIC_STATE),
                (HUD, HUD_STATE), (SOUND, SOUND_STATE), (TIMER_BINDING, TIMESTAMP)):
            word(slot, 0, owner)
        blobs.update({0x47c904: bytearray(struct.pack('<4I', mode, 0, 0, 0))})
        word(GAME_OPTIONS, 8, 1)
        blobs[GAME_OPTIONS][0x1121] = flag
        blobs[CINEMATIC_STATE][5] = cinematic
        for seat in range(4):
            word(LOCALS, 0xc + seat * 4, 0x85320000 if seat == 0 else 0xffffffff)
        word(SOUND_STATE, 0x394, 0xffffffff)
        word(SOUND_STATE, 0x3fc, 0xffffffff)
        word(CLOCK, 8, tick)
        word(TIMESTAMP, 0, 0x61234500 + number)
        word(OBJECT_POOL, 0x24, 12)
        struct.pack_into('<f', blobs[PLAYER_BODY], 0xec, 0.375)
        row.update(id=number, name=label, entry=CONTROLLER, gameplay_entry=JOIN, return_pc=STOP,
            publish=publish, stamp=stamp, tick=tick,
            banks=[dict(address=address, before=data.hex()) for address, data in sorted(blobs.items())])
        result.append(row)
    return result


CPP = r'''
#include "halo2/native_campaign_save_timestamp_tu15.hpp"
#include <algorithm>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <nlohmann/json.hpp>

using namespace halo2;
using Json = nlohmann::json;

void check(bool value, const std::string &message) {
    if (!value)
        throw std::runtime_error(message);
}

std::vector<std::byte> bytes(const std::string &hex) {
    std::vector<std::byte> result;
    for (std::size_t p = 0; p < hex.size(); p += 2)
        result.emplace_back(std::byte(std::stoul(hex.substr(p, 2), nullptr, 16)));
    return result;
}

class Memory final : public SourcePhysicsContactMemory {
    using Word = std::uint32_t;
    auto owner(Word address, std::size_t size) const {
        auto row = banks.upper_bound(address);
        check(row != banks.begin(), "Missing save stamp memory");
        --row;
        check(std::uint64_t(address - row->first) + size <= row->second.size(), "Save stamp overran memory bank");
        return row->first;
    }

public:
    std::map<Word, std::vector<std::byte>> banks;
    mutable std::vector<Word> reads;

    void read(Word address, std::span<std::byte> value) const override {
        const auto start = owner(address, value.size());
        std::copy_n(banks.at(start).begin() + address - start, value.size(), value.begin());
        reads.push_back(address);
    }

    void write(Word address, std::span<const std::byte> value) override {
        const auto start = owner(address, value.size());
        std::ranges::copy(value, banks.at(start).begin() + address - start);
    }
};

int main(int argc, char **argv) try {
    if (argc != 2)
        return 2;
    std::ifstream input(argv[1]);
    const auto rows = Json::parse(input);
    for (const auto &row : rows) {
        const auto check_row = [&](bool ok, std::string_view field) {
            check(ok, row.at("name").get<std::string>() + " mismatch in " + std::string(field));
        };
        Memory before;
        for (const auto &bank : row.at("banks"))
            before.banks.emplace(bank.at("address"), bytes(bank.at("before")));
        for (bool raw : {false, true}) {
            auto memory = before;
            std::vector<SourcePhysicsContactRecordStore> stores;
            const auto observe = [&](const auto &event) { stores.push_back(event); };
            if (raw) {
                const auto &first = row.at("first");
                SourcePhysicsWorldRuntimeAbi abi{};
                abi.gp = first.at("gp");
                abi.xmm = first.at("xmm");
                abi.eflags = first.at("eflags");
                const auto &fp = first.at("fp");
                const SourcePhysicsFactoryFloatingPoint control{fp[0], fp[2]};
                abi.floating_point = control;
                abi.x87_status = fp[1];
                for (const auto &value : row.at("live_x87")) {
                    const auto bits = bytes(value);
                    std::memcpy(&abi.x87.at(abi.x87_depth++), bits.data(), bits.size());
                }
                native_campaign_save_timestamp_tail_tu15(memory, abi, control, {}, observe);
                check_row(abi.gp == row.at("gp").get<decltype(abi.gp)>() &&
                    abi.xmm == row.at("xmm").get<decltype(abi.xmm)>() && abi.eflags == row.at("eflags"),
                    "complete return ABI");
                const auto &last_fp = row.at("fp");
                check_row(abi.floating_point->x87_control_word == last_fp[0] && abi.x87_status == last_fp[1] &&
                    abi.floating_point->mxcsr == last_fp[2], "floating point return");
            } else {
                native_campaign_publish_accepted_save_timestamp_tu15(memory, observe);
                check_row(memory.reads == row.at("typed_reads").get<decltype(memory.reads)>(), "ordered typed reads");
            }
            const auto &event = row.at("write");
            check_row(stores.size() == 1 && stores[0].instruction == event.at("instruction") &&
                stores[0].address == event.at("address") && stores[0].before == bytes(event.at("before")) &&
                stores[0].written == bytes(event.at("written")), "timestamp store");
            for (const auto &bank : row.at("banks"))
                check_row(memory.banks.at(bank.at("address")) == bytes(bank.at("after")), "retained bank");
        }
    }
    std::cout << rows.size() << " actual accepted saves match raw and typed timestamp returns.\n";
    return 0;
} catch(const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    source = ROOT / 'src/campaign/ai/native_campaign_save_timestamp_tu15.cpp'
    proof = [source, OBSERVER, Path(__file__).resolve(), ROOT / 'include/halo2/native_campaign_save_timestamp_tu15.hpp',
        ROOT / 'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
        ROOT / 'tools/validate_native_campaign_save_biped_motion_tu15.py',
        ROOT / 'tools/validate_native_campaign_save_player_unit_tu15.py',
        ROOT / 'tools/validate_native_campaign_save_projectile_tu15.py',
        ROOT / 'tools/validate_native_campaign_ai_save_actor_tu15.py']
    pins = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    assert digest(NEW_DEFAULT) == NEW_PIN
    reference(Xbe(NEW_DEFAULT), scratch)
    inputs = cases()
    complete = physical(scratch, inputs, 'whole-save-request')
    prefixes = [copy.deepcopy(row) for row in inputs if row['stamp']]
    for row in prefixes:
        row['return_pc'] = JOIN
    joins = {row['id']: row for row in physical(scratch, prefixes, 'after-actual-pending-publication')}
    comparisons = []
    for row in complete:
        assert row['completed']
        pending = [event for event in row['writes'] if event['address'] == PENDING]
        stamps = [event for event in row['writes'] if event['address'] == TIMESTAMP]
        assert [event['instruction'] for event in pending] == ([0x12E2AB] if row['publish'] else [])
        assert [event['instruction'] for event in stamps] == ([0x22CB52] if row['stamp'] else [])
        if row['publish']:
            assert pending[0]['written'] == '01'
            assert {0x12E2A0, 0x12E354, 0x25ACB2, 0x25AAF1}.issubset(row['executed_sites'])
        if not row['stamp']:
            continue
        assert row['writes'].index(pending[0]) < row['writes'].index(stamps[0])
        assert stamps[0]['written'] == struct.pack('<I', row['tick']).hex()
        assert {0x22CCD0, 0x22CDA2, 0x22CB38, 0x22CB3D}.issubset(row['executed_sites'])
        prefix = joins[row['id']]
        assert prefix['completed'] and prefix['callee_entry'] is None
        assert row['writes'][len(prefix['writes']):] == stamps
        # Original physically executed these three reads before the restore
        # pops and diagnostic stamp. The observer's typed preimage adds one.
        ordered = [event for event in row['reads'] if event['instruction'] in (JOIN, 0x22CB48, 0x22CB4B)]
        assert [(event['instruction'], event['address']) for event in ordered] == [
            (JOIN, 0x51DF54), (0x22CB48, CLOCK + 8), (0x22CB4B, TIMER_BINDING)]
        pre = {bank['address']: bank['after'] for bank in prefix['banks']}
        comparisons.append(dict(name=row['name'], first=dict(gp=prefix['boundary_gp'], xmm=prefix['returned_xmm'],
            eflags=prefix['returned_eflags'], fp=prefix['after_fp']), live_x87=row['live_x87'],
            gp=row['boundary_gp'], xmm=row['returned_xmm'], eflags=row['returned_eflags'], fp=row['after_fp'],
            typed_reads=[event['address'] for event in ordered] + [TIMESTAMP], write=stamps[0],
            banks=[dict(address=bank['address'], before=pre[bank['address']], after=bank['after']) for bank in row['banks']]))
    data, driver = scratch / 'timestamp.json', scratch / 'timestamp.cpp'
    data.write_text(json.dumps(comparisons))
    driver.write_text(CPP)
    results = {}
    for compiler in ('g++', 'clang++'):
        executable = scratch / f'timestamp-{compiler}'
        run([compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, source, '-o', executable])
        results[compiler] = run([executable, data])
        print(results[compiler], flush=True)
    assert pins == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    receipt = dict(passed=True, original_image_sha256=NEW_PIN, original_owner_pins=OWNER_PINS,
        reference='offline physical unchanged i386', campaign_full_controller_profiles=len(complete),
        original_pending_publications=sum(row['publish'] for row in complete),
        native_raw_and_typed_stamp_profiles=len(comparisons),
        original_cinematic_pending_without_stamp=sum(row['publish'] and not row['stamp'] for row in complete),
        native_results=results, source_hashes=pins, owned_scratch=str(scratch), retained_large_artifacts=[],
        production_binding=False, whole_native_controller_claim=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(receipt, indent=2) + '\n')


if __name__ == '__main__':
    main()
