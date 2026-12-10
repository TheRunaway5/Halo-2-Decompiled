#!/usr/bin/env python3
"""Compare native 12E2A0 and the exact ordinary and cinematic save frames."""
import argparse
import copy
import hashlib
import json
import os
import struct
from pathlib import Path

from capstone import CS_AC_READ, CS_AC_WRITE
from capstone.x86_const import X86_OP_MEM

from audit_rendering import Cache, file_sha
from generate_physics_live_support_tu15 import complete_body
from validate_native_campaign_ai_save_timer_tu15 import (
    ROOT, Xbe, _Code, NEW_DEFAULT, NEW_PIN, STOP, OBSERVER, digest, physical, run,
)
from validate_native_campaign_save_timestamp_tu15 import (
    CINEMATIC_STATE, CONTROLLER, GAME_OPTIONS, HUD_STATE, LOCALS, MEDIA, PENDING, SOUND_STATE,
    OWNER_PINS, cases as timestamp_cases, reference as timestamp_reference,
)

CHECK, RETURN, SOUND, LOCALE = 0x12E2A0, 0x22CB42, 0x18C4B0, 0x1A9D90
LOCALE_RETURN = 0x12E330
HUD_DATA = MEDIA + 0x10000
TAG_TABLE, STRING_DEF, LANGUAGE, REFERENCES, TEXT = (
    HUD_DATA + offset for offset in (0x10000, 0, 0x80, 0x1000, 0x5000))
KEY = 0x120006a0
ORIGINAL_MAP_PIN = '90453a9e631875d271c67b60f96bd02a96b5b0e80fa74f295fff35576ab7de8a'
MORE_OWNERS = {
    0x25ABDE: '89676664cf0739ec6ad5e6be5b8ac9ea1052f65069958e10bf21a79c42531c65',
    0x1425A0: 'c453e15e87d399adcf070627a4ab4812245b21ee3392708b9a018fb8efdd78ab',
    0x32A8ED: '35235fb5a6f350890633579106299eb2564e42c7f667b4a02839fbba3e31cb39',
    LOCALE: '7ac4b190a2939488c0e979cb0481ef6ceb274f416d002c472f6a416bcacee144',
    0x1A9F60: 'ed5d932b6ecb3b137e230925f68944efdc1aa329e17b83812ed04b65591b81b4',
    0x1A9EE0: '74eb2f698a8cc97075d068d3877be907eb1d22daed8f9abf00700bab25291593',
    0x142F40: '0c1ea23ab4399d53b8030b5799194c72c19c7977123d837861fd34e4da2acf80',
}


def authored_notice():
    path = ROOT / 'assets/disc/maps/07b_forerunnership.map'
    assert file_sha(path) == ORIGINAL_MAP_PIN
    cache = Cache(path)
    try:
        datum = 0xf74b1501
        tag, definition = cache.tag(datum, 'unic')
        assert tag['name'] == 'ui\\hud\\hud_messages'
        _, globals_offset = cache.tag(0xe1740000, 'matg')
        _, _, count, size, refs, text = struct.unpack_from('<6I', cache.data, globals_offset + 0x188)
        first, limit = struct.unpack_from('<HH', cache.data, definition + 0x10)
        rows = [(slot, offset) for slot in range(first, first + limit)
            for sid, offset in [struct.unpack_from('<II', cache.data, refs + slot * 8)] if sid == KEY]
        assert rows == [(235, 0x1d23)] and cache.string(text + rows[0][1], 16) == 'Checkpoint...'
        packed = bytearray(cache.data[globals_offset + 0x188:globals_offset + 0x1a4])
        struct.pack_into('<II', packed, 0, REFERENCES, TEXT)
        packed[0x18] = 1
        banks = {STRING_DEF: cache.data[definition:definition + 0x34],
            LANGUAGE: packed, REFERENCES: cache.data[refs:refs + count * 8], TEXT: cache.data[text:text + size],
            TAG_TABLE + (datum & 0xffff) * 16 + 8: struct.pack('<I', STRING_DEF),
            0x48c750: bytes(4)}
        return datum, banks, dict(map=str(path.relative_to(ROOT)), sha256=ORIGINAL_MAP_PIN,
            datum=hex(datum), row=235, string_id=hex(KEY), authored_utf8='Checkpoint...')
    finally:
        cache.close()


def reference(image, scratch):
    timestamp_reference(image, scratch)
    metadata = scratch / 'metadata.json'
    layout = json.loads(metadata.read_text())
    layout['required_owners'] = {str(SOUND): 'native weapon sound owner reached'}
    code = _Code(image, '.text')
    registers = {name: index for index, name in enumerate(('eax', 'ecx', 'edx', 'ebx', 'esp', 'ebp', 'esi', 'edi'))}
    for entry, pin in MORE_OWNERS.items():
        sites = sorted(complete_body(code, entry).code)
        assert hashlib.sha256(b''.join(bytes(code.at(pc).bytes) for pc in sites)).hexdigest() == pin
        for pc in sites:
            ins = code.at(pc)
            operands = []
            for op in ins.operands:
                if op.type != X86_OP_MEM or ins.mnemonic == 'lea':
                    continue
                comparison = ins.mnemonic in ('cmp', 'test')
                reads = bool(op.access & CS_AC_READ) or comparison
                writes = bool(op.access & CS_AC_WRITE) and not comparison
                operands.append(dict(base=registers.get(ins.reg_name(op.mem.base), -1),
                    index=registers.get(ins.reg_name(op.mem.index), -1), scale=op.mem.scale,
                    displacement=op.mem.disp & 0xffffffff, bytes=op.size, read=reads, write=writes))
            if ins.mnemonic in ('push', 'call', 'pop', 'ret', 'leave'):
                pushes = ins.mnemonic in ('push', 'call')
                operands.append(dict(base=5 if ins.mnemonic == 'leave' else 4, index=-1, scale=1,
                    displacement=0xfffffffc if pushes else 0, bytes=4, read=not pushes, write=pushes))
            layout['sites'].append(dict(instruction=pc, bytes=ins.bytes.hex(), operands=operands))
    metadata.write_text(json.dumps(layout))
    linker, assembly = scratch / 'link.ld', scratch / 'original.s'
    for name, address, size in (('.save_locale', HUD_DATA, 0x30000), ('.save_language_cache', 0x48c000, 4096)):
        source = linker.read_text()
        assert f'0x{address:x}:' not in source
        linker.write_text(source.rstrip()[:-1] + f' {name} 0x{address:x}:{{*({name})}} }}\n')
        with assembly.open('a') as output:
            output.write(f'.section {name},"aw"\n.space {size}\n')
    run(['as', '--32', assembly, '-o', scratch / 'original.o'])
    run(['ld', '-melf_i386', '-T', linker, scratch / 'original.o', '-o', scratch / 'reference'])
    # Single-step REP can report zero-count instructions. They perform no
    # write. Adjust only the disposable observer's memory-event collection.
    observer = OBSERVER.read_text()
    anchor = 'for(const auto&o:it->second.at("operands")){'
    assert observer.count(anchor) == 1
    patched = scratch / 'pending-observer.cpp'
    patched.write_text(observer.replace(anchor, anchor +
        'if((pc==0x32a91e||pc==0x32a922)&&!std::uint32_t(regs.rcx))continue;'))
    run(['c++', '-std=c++20', '-O2', patched, '-o', scratch / 'observer'])


def cases(profile):
    notice_datum, authored_banks, _ = profile
    seed = timestamp_cases()[0]
    cases = (
        ('ordinary_without_locals', 0, 1, (), False, False),
        ('ordinary_one_seat', 0, 1, (0,), False, False),
        ('ordinary_split_seats', 0, 1, (0, 1, 3), False, False),
        ('cinematic_late_seat', 1, 1, (3,), False, False),
        ('ordinary_non_campaign', 0, 2, (0,), False, False),
        ('cinematic_non_campaign', 1, 2, (), False, False),
        ('ordinary_authored_checkpoint_notice', 0, 1, (0,), True, False),
        ('cinematic_authored_checkpoint_notice', 1, 1, (3,), True, False),
        ('ordinary_sound_call', 0, 1, (0,), False, True),
        ('cinematic_sound_call', 1, 1, (0,), False, True),
    )
    result = []
    for number, (name, cinematic, kind, seats, locale, sound) in enumerate(cases):
        row = copy.deepcopy(seed)
        top = row['gp'][4]
        blobs = {bank['address']: bytearray.fromhex(bank['before']) for bank in row['banks']}
        old_stack = blobs.pop(top - 768)
        stack = bytearray((i * 17 + number * 3) & 255 for i in range(0x810))
        stack[-len(old_stack):] = old_stack
        blobs[top - 0x800] = stack
        struct.pack_into('<I', blobs[0x47c904], 0, 4 if cinematic else 3)
        struct.pack_into('<I', blobs[GAME_OPTIONS], 8, kind)
        blobs[CINEMATIC_STATE][5] = cinematic
        blobs[PENDING][0] = number & 1
        for slot in range(4):
            struct.pack_into('<I', blobs[LOCALS], 0xc + slot * 4, 0xe82c0000 | slot if slot in seats else 0xffffffff)
        if sound:
            struct.pack_into('<I', blobs[SOUND_STATE], 0x394, 0xe18b0042)
        if locale:
            blobs.update(authored_banks)
            struct.pack_into('<I', blobs[SOUND_STATE], 0x3fc, notice_datum)
            blobs[0x4f0414] = struct.pack('<I', TAG_TABLE)
            blobs[0x4ecc1c] = struct.pack('<I', LANGUAGE - 0x188)
            blobs[HUD_STATE][0x1385] = 0xff if cinematic else 0x43
        row.update(id=number, name=name, entry=CONTROLLER, gameplay_entry=CHECK,
            return_pc=STOP if cinematic else RETURN, kind=kind, seats=seats, locale=locale, sound=sound,
            banks=[dict(address=p, before=b.hex()) for p, b in sorted(blobs.items())])
        result.append(row)
    return result


def abi(row):
    return dict(gp=row['boundary_gp'], xmm=row['returned_xmm'], eflags=row['returned_eflags'], fp=row['after_fp'])


CPP = r'''
#include "halo2/native_campaign_save_pending_tu15.hpp"
#include <algorithm>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <nlohmann/json.hpp>

using namespace halo2;
using Json = nlohmann::json;

void check(bool okay, const std::string &field) {
    if (!okay)
        throw std::runtime_error(field);
}
std::vector<std::byte> bytes(const std::string &hex) {
    std::vector<std::byte> out;
    for (std::size_t i=0; i<hex.size(); i+=2)
        out.emplace_back(std::byte(std::stoul(hex.substr(i,2),nullptr,16)));
    return out;
}
class Memory final : public SourcePhysicsContactMemory {
    std::uint32_t owner(std::uint32_t at, std::size_t count) const {
        auto bank=banks.upper_bound(at);
        check(bank!=banks.begin(),"missing pending save bank");
        --bank;
        check(std::uint64_t(at-bank->first)+count<=bank->second.size(),"pending save extent");
        return bank->first;
    }
public:
    std::map<std::uint32_t,std::vector<std::byte>> banks;
    void read(std::uint32_t at,std::span<std::byte> out) const override {
        const auto base=owner(at,out.size());
        std::copy_n(banks.at(base).begin()+at-base,out.size(),out.begin());
    }
    void write(std::uint32_t at,std::span<const std::byte> in) override {
        const auto base=owner(at,in.size());
        std::ranges::copy(in,banks.at(base).begin()+at-base);
    }
};
struct SoundBoundary {};

void load(SourcePhysicsWorldRuntimeAbi &state,const Json &data) {
    state.gp=data.at("gp");
    state.xmm=data.at("xmm");
    state.eflags=data.at("eflags");
    const auto &fp=data.at("fp");
    state.floating_point=SourcePhysicsFactoryFloatingPoint{fp[0],fp[2]};
    state.x87_status=fp[1];
}
void compare(const SourcePhysicsWorldRuntimeAbi &state,const Json &data) {
    check(state.gp==data.at("gp").get<decltype(state.gp)>(),"GP boundary");
    check(state.xmm==data.at("xmm").get<decltype(state.xmm)>(),"SSE boundary");
    const auto expected=data.at("eflags").get<unsigned>();
    check((state.eflags&~0x10u)==(expected&~0x10u),"defined flags");
    const auto &fp=data.at("fp");
    check(state.floating_point->x87_control_word==fp[0] && state.x87_status==fp[1] &&
        state.floating_point->mxcsr==fp[2],"FP boundary");
}
SourcePhysicsContactRecordStore decode(const Json &entry) {
    return {entry.at("instruction"),entry.at("address"),bytes(entry.at("before")),bytes(entry.at("written"))};
}
bool equal(const SourcePhysicsContactRecordStore &a,const SourcePhysicsContactRecordStore &b) {
    return a.instruction==b.instruction && a.address==b.address && a.before==b.before && a.written==b.written;
}
int main(int argc,char **argv) try {
    if (argc!=2) return 2;
    std::ifstream input(argv[1]);
    const auto rows=Json::parse(input);
    std::string name;
    for (const auto &row:rows) try {
        name=row.at("name");
        Memory memory;
        for(const auto &bank:row.at("banks"))
            memory.banks.emplace(bank.at("address"),bytes(bank.at("before")));
        SourcePhysicsWorldRuntimeAbi state{};
        load(state,row.at("start"));
        std::vector<SourcePhysicsContactRecordStore> stores;
        const SourcePhysicsContactRecordObserver observe=[&](const auto &store){stores.push_back(store);};
        unsigned calls=0;
        SourcePhysicsWorldRuntimeServices services;
        services.required_owner=[&](auto &bank,auto call,auto &child,const auto &record){
            check(++calls==1,"unexpected repeated child");
            const auto &want=row.at("child");
            check(call.instruction==want.at("site") && call.target==want.at("owner") && !call.tail,"child ABI identity");
            compare(child,want.at("start"));
            if (call.target==0x18c4b0u)
                throw SoundBoundary{};
            // This fixture supplies the physically observed locale-child
            // transaction only. The native caller and HUD consume it live.
            for (const auto &event:want.at("writes")) {
                auto actual=decode(event);
                std::vector<std::byte> old(actual.before.size());
                bank.read(actual.address,old);
                check(old==actual.before,"locale transcript before");
                bank.write(actual.address,actual.written);
                record(actual);
            }
            load(child,want.at("end"));
        };
        bool stopped=false;
        try { native_campaign_save_pending_tu15(memory,state,*state.floating_point,services,observe); }
        catch(const SoundBoundary &) { stopped=true; }
        check(stopped==row.at("sound") && calls==unsigned(!row.at("child").is_null()),"child completion");
        compare(state,row.at("end"));
        const auto &written=row.at("writes");
        check(stores.size()==written.size(),"store count " + std::to_string(stores.size()) +
            " expected " + std::to_string(written.size()));
        for(std::size_t i=0;i<stores.size();++i)
            check(equal(stores[i],decode(written[i])),"ordered store " + std::to_string(i));
        for(const auto &bank:row.at("banks"))
            check(memory.banks.at(bank.at("address"))==bytes(bank.at("after")),"retained bank");
    } catch(const std::exception &error) {
        throw std::runtime_error(name+": "+error.what());
    }
    std::cout << rows.size() << " raw save-pending returns and exact child boundaries matched.\n";
    return 0;
} catch(const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH']).resolve()
    source = ROOT / 'src/campaign/ai/native_campaign_save_pending_tu15.cpp'
    proof = [source, OBSERVER, Path(__file__).resolve(), ROOT / 'include/halo2/native_campaign_save_pending_tu15.hpp',
        ROOT / 'src/campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp',
        ROOT / 'tools/validate_native_campaign_save_timestamp_tu15.py',
        ROOT / 'tools/validate_native_campaign_save_biped_motion_tu15.py',
        ROOT / 'tools/validate_native_campaign_save_player_unit_tu15.py',
        ROOT / 'tools/validate_native_campaign_ai_save_actor_tu15.py']
    pins = {str(path.relative_to(ROOT)): digest(path) for path in proof}
    assert digest(NEW_DEFAULT) == NEW_PIN
    image = Xbe(NEW_DEFAULT)
    reference(image, scratch)
    profile = authored_notice()
    inputs = cases(profile)
    observed = physical(scratch, inputs, 'whole-pending-owner')

    def capture(rows, pc, label):
        selected = copy.deepcopy(rows)
        for row in selected:
            row['return_pc'] = pc
        return {row['id']: row for row in physical(scratch, selected, label)}

    entries = capture(inputs, CHECK, 'actual-pending-entry')
    locale_inputs = [row for row in inputs if row['locale']]
    child_entry = capture(locale_inputs, LOCALE, 'actual-locale-call')
    child_return = capture(locale_inputs, LOCALE_RETURN, 'actual-locale-return')
    rows = []
    scalar = image.read(0x46a0d0, 4).hex()
    for row in observed:
        entry = entries[row['id']]
        scratch_start = next(bank['address'] for bank in row['banks'] if bank['address'] == row['gp'][4] - 0x800)
        assert entry['completed'] and row['callee_entry']['gp'] == entry['boundary_gp']
        wanted = STOP if row['return_pc'] == STOP else RETURN
        assert row['callee_entry']['stack_hex'][:8] == struct.pack('<I', wanted).hex()
        writes = row['writes'][len(entry['writes']):]
        assert writes[0]['instruction'] == 0x12e2ab and writes[0]['address'] == PENDING
        assert writes[0]['written'] == '01'
        hud_updates = [event for event in writes if event['instruction'] == 0x25acc5]
        assert len(hud_updates) == (16 if row['kind'] == 1 else 0)
        child = None
        if row['locale']:
            first, last = child_entry[row['id']], child_return[row['id']]
            assert first['completed'] and last['completed']
            assert first['boundary_gp'][0] == profile[0] and first['boundary_gp'][7] == KEY
            child = dict(site=0x12e32b, owner=LOCALE, start=abi(first), end=abi(last),
                writes=last['writes'][len(first['writes']):])
            view = HUD_STATE + row['seats'][0] * 0x4e0
            final_hud = bytes.fromhex(next(bank['after'] for bank in row['banks'] if bank['address'] == HUD_STATE))
            offset = view - HUD_STATE
            assert final_hud[offset+4:offset+32] == 'Checkpoint...\0'.encode('utf-16le')
            assert final_hud[offset+0x82] == 1 and 0x25AB3A in row['executed_sites']
        if row['sound']:
            assert not row['completed'] and row['boundary']['instruction'] == SOUND
            assert row['returned_xmm'][0] == [0x3f800000, 0, 0, 0] and row['boundary_gp'][0] == 0xe18b0042
            child = dict(site=0x12e2e0, owner=SOUND, start=abi(row))
        else:
            assert row['completed']
        initial = {bank['address']: bank['after'] for bank in entry['banks']}
        assert scratch_start in initial
        rows.append(dict(name=row['name'], start=abi(entry), end=abi(row), sound=row['sound'], child=child,
            writes=writes, banks=[dict(address=bank['address'], before=initial[bank['address']], after=bank['after'])
                for bank in row['banks']] + [dict(address=0x46a0d0, before=scalar, after=scalar)]))
    fixture, driver = scratch / 'pending.json', scratch / 'pending.cpp'
    fixture.write_text(json.dumps(rows))
    driver.write_text(CPP)
    results = {}
    for label, compiler, options in (('gcc', 'g++', ['-O2']), ('clang', 'clang++', ['-O2']),
            ('sanitizers', 'g++', ['-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer'])):
        executable = scratch / f'pending-{label}'
        run([compiler, '-std=c++20', *options, '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
            '-I', ROOT / 'include', '-I', ROOT / 'src', driver, source, '-o', executable])
        results[label] = run([executable, fixture])
        print(results[label], flush=True)
    assert pins == {str(path.relative_to(ROOT)): digest(path) for path in proof}
    report = dict(passed=True, original_image_sha256=NEW_PIN,
        source_owner_sha256={hex(k): v for k, v in OWNER_PINS.items() | MORE_OWNERS.items()},
        reference='offline physical unchanged i386', authored_notice=profile[2],
        full_original_returns=sum(row['completed'] for row in observed),
        ordinary_accepted_frames=sum(row['return_pc'] == RETURN for row in observed),
        cinematic_tail_frames=sum(row['return_pc'] == STOP for row in observed),
        native_ordered_stores=sum(len(row['writes']) for row in rows),
        sound_child_handoffs=sum(row['sound'] for row in observed),
        observed_locale_transactions=len(locale_inputs), native_locale_provider_claim=False,
        native_results=results, source_hashes=pins, owned_scratch=str(scratch),
        retained_large_artifacts=[], production_binding=False)
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2) + '\n')


if __name__ == '__main__':
    main()
