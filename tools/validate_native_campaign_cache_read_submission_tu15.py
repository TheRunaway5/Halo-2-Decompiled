#!/usr/bin/env python3
"""Compare the native TU1.5 cache file selector with its original queue."""

import argparse
from contextlib import ExitStack
import ctypes
from dataclasses import dataclass
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess

from validate_native_campaign_cache_blocking_read_tu15 import (
    IMPORTS, QUEUE, Platform, authenticate as authenticate_platform, initialize_queue,
    put, step, u32, word,
)
from validate_native_campaign_menu_local_users_tu15 import (
    COMPARE_PREFIX, NEW_DEFAULT, NEW_PIN, OriginalAudioCpu, REGS, ROOT, RETURN,
    STACK, Xbe, _Code, destinations, frame,
)


HEADER = 'src/campaign/native_campaign_cache_read_submission_tu15.hpp'
ENTRY, RET, END = 0x1a3b70, 0x1a3bf8, 0x1a3bfb
BODY_SHA = 'a52addb4d9b14ed3ec89855c925643e9a6a360a7201de65e550124f8e9b74329'
TABLE, TABLE_SHA = 0x1a3bfc, 'b415813fe2c3e3fcc538746200fbfcaa63f7fdeb87a9b4732ccd962ffbf8ef50'
LOWER, LOWER_CALL, LOWER_JOIN = 0x1aab20, 0x1a3bf1, 0x1a3bf6
LOWER_SHA = '6abe908204a969a18f576d28a51531ba4ed7f44d24074f7e7d0fce2177ccd813'
ACTIVE, REGISTRY, SLOT_BYTES = 0x569af0, 0x566ad8, 0x804
RECORD, RECORD_BYTES = 0x4ecc38, 0x40
QUEUE_TICKET = 0x4ecc34
DESTINATION, OUTPUTS, DESCRIPTOR, ANIMATION_RECORD = 0x4000000, 0x1004000, 0x1005000, 0x1005200
PRIORITIES = 0x474d70
CALLERS = {'blocking': (0x125870, 0x125888, 0x12588d),
           'animation': (0x12610f, 0x126139, 0x12613e)}
SELECTOR_SLOTS = (None, 2, 0, 1)
FILE_PINS = (
    ('shared.map', '084c817fa82bb9bc416d9ba847cec05be431abc419e3a1087cdf211fbf47f5af'),
    ('single_player_shared.map', '6e4d64620daaf5fa1d5169d34078e69b17762454b3088a87074d194d6d5a0500'),
    ('mainmenu.map', '1b5de78212ee7439b086ef3554885a4188884864ce1040b24ec6604af4a0143b'),
    ('00a_introduction.map', '5093e2f8ef7f0df41c11c6621bac5785a36f78a1cff3b8b2bc6c14b561c02a28'),
    ('01a_tutorial.map', '623598449e34a51da6fb131ad66aaf2bb0de57113abe616d4c4009e877398faf'),
    ('03a_oldmombasa.map', '7ea355ef79f13be83fe78546c0fd3b1009ef71c0dd2257b24996420d856f78f4'),
)


@dataclass(frozen=True)
class Profile:
    route: str
    selector: int
    active: int
    offset: int
    size: int
    generation: int


def authenticate(image, code):
    authenticate_platform(image, code)
    assert hashlib.sha256(image.read(ENTRY, END - ENTRY)).hexdigest() == BODY_SHA
    assert hashlib.sha256(image.read(LOWER, 0x1aabb7 - LOWER)).hexdigest() == LOWER_SHA
    assert hashlib.sha256(image.read(TABLE, 16)).hexdigest() == TABLE_SHA
    assert struct.unpack('<4I', image.read(TABLE, 16)) == (0x1a3b97, 0x1a3b9c, 0x1a3ba0, 0x1a3ba7)
    for site, owner, join in [(LOWER_CALL, LOWER, LOWER_JOIN),
                              *((site, ENTRY, join) for _, site, join in CALLERS.values())]:
        op = code.at(site)
        assert op.bytes[0] == 0xe8 and op.operands[0].imm == owner and site + op.size == join
    assert code.at(RET).bytes.hex() == 'c21800'


class FilePlatform(Platform):
    def __init__(self, cpu, code, files):
        super().__init__(cpu, code, None)
        self.files = files

    def step(self, regs):
        imported = IMPORTS.get(regs.rip)
        if imported is None or imported[3] not in ('seek', 'read'):
            return super().step(regs)
        site, _, argc, operation = imported
        cpu = self.cpu
        resume, *args = struct.unpack(f'<{argc + 1}I', cpu.read(regs.rsp, 4 * (argc + 1)))
        assert resume == site + self.code.at(site).size
        self.counts[operation] += 1
        result = 0
        if operation == 'seek':
            handle, status, position, width, information_class = args
            assert (width, information_class) == (8, 0xe)
            offset = struct.unpack('<Q', cpu.read(position, width))[0]
            os.lseek(self.files[handle].fileno(), offset, os.SEEK_SET)
            cpu.write(status, struct.pack('<II', 0, width))
        else:
            handle, event, notify, context, status, destination, requested, explicit_offset = args
            assert (event, notify, context, explicit_offset) == (0, 0, 0, 0)
            fd = self.files[handle].fileno()
            offset = os.lseek(fd, 0, os.SEEK_CUR)
            data = os.read(fd, requested)
            if data:
                cpu.write(destination, data)
            elif requested:
                result = 0xc0000011
            cpu.write(status, struct.pack('<II', result, len(data)))
            self.file_reads.append([handle, offset, destination, requested, len(data)])
        regs.rip, regs.rsp, regs.rax = resume, regs.rsp + 4 * (argc + 1), result
        cpu.trace(13, 0, ctypes.addressof(regs))
        return regs


def profiles(files):
    for mode in range(4):
        yield Profile('blocking', mode, 3, 0, 0x800, 11 + mode)
        yield Profile('animation', mode, 4, 0x800, 0x400, 45 + mode)
        active = 5
        slot = active if mode == 0 else SELECTOR_SLOTS[mode]
        size = os.fstat(files[slot].fileno()).st_size
        yield Profile('short', mode, active, size - 0x200, 0x400, 91 + mode)
        yield Profile('offset_mask', mode, 3 + mode % 3, 0x3fffffff, 0x200, 174 + mode)


def initialize(cpu, image, queue, profile):
    cpu.write(QUEUE, queue)
    put(cpu, QUEUE_TICKET, profile.generation)
    put(cpu, ACTIVE, profile.active)
    slots = {REGISTRY + SLOT_BYTES * slot: 0x601 + slot * 0x25 for slot in range(len(FILE_PINS))}
    for address, handle in slots.items():
        put(cpu, address, handle)
    cpu.write(DESTINATION, b'\xa5' * profile.size)
    cpu.write(OUTPUTS, b'\xa5' * 8)
    encoded = profile.offset | (profile.selector << 30)
    base = STACK - 0x500
    stack = bytearray((i + profile.generation * 9) % 251 + 1 for i in range(0x560))
    gp = [0x81721200 + profile.generation * 0x153 + i * 0x103 for i in range(8)]
    gp[4] = STACK
    call = CALLERS.get(profile.route)
    if profile.route == 'blocking':
        start, _, _ = call
        gp[2], gp[6] = DESTINATION, profile.size
        struct.pack_into('<3I', stack, 0x500, RETURN, 0xffffffff, encoded)
        group, priority = 2, 6
        completion, transferred = STACK + 8, STACK - 4
    elif profile.route == 'animation':
        start, _, _ = call
        index = profile.selector
        gp[0], gp[1], gp[2], gp[3] = DESTINATION, profile.size, DESCRIPTOR, OUTPUTS
        gp[6], gp[7] = index, ANIMATION_RECORD
        put(cpu, DESCRIPTOR, 0xe71e00d1)
        put(cpu, DESCRIPTOR + 8, encoded)
        put(cpu, ANIMATION_RECORD + 8, 0xffffffff)
        struct.pack_into('<I', stack, 0x500, RETURN)
        group, priority = 6, u32(image.read(PRIORITIES + index * 12, 4))
        completion, transferred = OUTPUTS, 0
    else:
        start = ENTRY
        gp[1] = encoded
        group, priority = 4 + profile.selector, 2 + profile.selector
        completion, transferred = OUTPUTS, OUTPUTS + 4
        struct.pack_into('<7I', stack, 0x500, RETURN, profile.size, DESTINATION,
                         transferred, completion, group, priority)
    cpu.write(base, stack)
    cpu.prepare(start, STACK, dict(zip(REGS, gp, strict=True)))
    cpu.trace(6, cpu.debug_offset + 7 * 8, 0)
    return cpu.registers(), call, base, len(stack), slots, encoded, group, priority, completion, transferred


def capture(cpu, image, code, files, queue, profile):
    (regs, caller, base, stack_size, slots, encoded, group,
     priority, completion, transferred) = initialize(cpu, image, queue, profile)
    owner_slot = profile.active if profile.selector == 0 else SELECTOR_SLOTS[profile.selector]
    active_address = REGISTRY + SLOT_BYTES * profile.active
    owner_address = REGISTRY + SLOT_BYTES * owner_slot
    handle = slots[owner_address]
    platform = FilePlatform(cpu, code, dict(zip(slots.values(), files, strict=True)))
    if caller:
        _, site, join = caller
        for _ in range(24):
            pc = regs.rip
            regs = step(cpu, regs, code)
            if regs.rip == ENTRY:
                assert pc == site
                break
        assert regs.rip == ENTRY
    else:
        site, join = None, RETURN
    assert regs.rcx == encoded
    entry_args = [join, profile.size, DESTINATION, transferred, completion, group, priority]
    assert struct.unpack('<7I', cpu.read(regs.rsp, 28)) == tuple(entry_args)
    before = frame(cpu, regs)
    count_before = word(cpu, transferred) if transferred else None
    banks = {base: cpu.read(base, stack_size), OUTPUTS: cpu.read(OUTPUTS, 8), RECORD: cpu.read(RECORD, RECORD_BYTES),
             ACTIVE: cpu.read(ACTIVE, 4), **{at: cpu.read(at, 4) for at in slots}}
    stores, sites, reads = [], [], []
    registry_reads = {ENTRY: ACTIVE, 0x1a3b7d: active_address,
                      0x1a3bb7: REGISTRY + SLOT_BYTES, 0x1a3bbf: REGISTRY, 0x1a3bc7: REGISTRY + 2 * SLOT_BYTES}
    while regs.rip != join:
        pc = regs.rip
        assert ENTRY <= pc < END and len(sites) < 50
        sites.append(pc)
        if pc in registry_reads:
            address = registry_reads[pc]
            reads.append([address, word(cpu, address)])
        pending = [(at, width, cpu.read(at, width)) for at, width in destinations(code.at(pc), regs)]
        regs = step(cpu, regs, code)
        stores.extend([pc, at, old.hex(), cpu.read(at, width).hex()] for at, width, old in pending)
        if pc != LOWER_CALL:
            continue
        assert regs.rip == LOWER
        arguments = cpu.read(regs.rsp, 28)
        assert struct.unpack('<7I', arguments) == (LOWER_JOIN, handle, profile.size, profile.offset,
                                                 group, priority, transferred)
        assert (regs.rbx, regs.rdx, regs.rcx, regs.rax, regs.rsi) == (completion, DESTINATION, profile.offset,
                                                                  profile.size, handle)
        lower_before = frame(cpu, regs)
        for _ in range(1100):
            if regs.rip == LOWER_JOIN:
                break
            regs = platform.step(regs)
        assert regs.rip == LOWER_JOIN
        lower_after = frame(cpu, regs)
        lower_banks = {at: cpu.read(at, len(data)) for at, data in banks.items()}
    assert reads == [[ACTIVE, profile.active], [active_address, slots[active_address]]] + (
        [[owner_address, handle]] if profile.selector else [])
    after = frame(cpu, regs)
    job = profile.generation << 8
    assert regs.rax == job and regs.rsp == before['gp'][4] + 28
    assert regs.rbx == before['gp'][3] and regs.rsi == before['gp'][6]
    assert word(cpu, 0x4ef1bc) == RECORD and cpu.read(completion, 1) == b'\0'
    if transferred:
        assert word(cpu, transferred) == count_before
    assert cpu.read(DESTINATION, profile.size) == b'\xa5' * profile.size
    expected = (priority, job, handle, DESTINATION, profile.size, profile.offset, transferred,
                0, 0, 0, 0, 0, group, 0x1aaa80, completion, 0)
    assert struct.unpack('<16I', cpu.read(RECORD, RECORD_BYTES)) == expected
    final_banks = {at: cpu.read(at, len(data)) for at, data in banks.items()}
    if profile.route == 'animation':
        regs = step(cpu, regs, code)
        assert word(cpu, ANIMATION_RECORD + 8) == job
    platform.complete(regs, completion)
    payload = os.pread(files[owner_slot].fileno(), profile.size, profile.offset)
    assert cpu.read(DESTINATION, profile.size) == payload + b'\xa5' * (profile.size - len(payload))
    assert platform.file_reads == [[handle, profile.offset, DESTINATION, profile.size, len(payload)]]
    if transferred:
        assert word(cpu, transferred) == len(payload)
    if profile.route == 'blocking':
        for _ in range(20):
            if regs.rip == RETURN:
                break
            regs = step(cpu, regs, code)
        assert regs.rip == RETURN and regs.rax & 0xff == int(profile.size == len(payload))
    return dict(name=f'{profile.route}_{profile.selector}', mode=profile.selector, active=profile.active,
                caller=site, caller_resume=join, caller_frame=entry_args, job=job, handle=handle,
                encoded_offset=encoded, file=FILE_PINS[owner_slot][0], offset=profile.offset, size=profile.size,
                transferred=len(payload), payload_sha256=hashlib.sha256(payload).hexdigest(),
                original_queue_record=list(expected), original_file_reads=platform.file_reads,
                before=before, after=after, stores=stores, reads=reads, sites=sites,
                lower_before=lower_before, lower_after=lower_after, lower_frame=arguments.hex(),
                banks=[[at, data.hex(), lower_banks[at].hex(), final_banks[at].hex()] for at, data in banks.items()])


COMPARE = COMPARE_PREFIX.replace(
    '#include "campaign/native_campaign_menu_local_users_tu15.hpp"',
    '#include "campaign/native_campaign_cache_read_submission_tu15.hpp"').replace(
    'namespace menu = native_campaign_menu_local_users_tu15;',
    'namespace submission = native_campaign_cache_read_submission_tu15;').replace(
    '    void read(std::uint32_t address, std::span<std::byte> bytes) const override {',
    '    std::function<void(std::uint32_t,std::span<const std::byte>)> read_observer;\n'
    '    void read(std::uint32_t address, std::span<std::byte> bytes) const override {').replace(
    'bytes.size()), bytes.begin());\n    }',
    'bytes.size()), bytes.begin());\n        if (read_observer) read_observer(address, bytes);\n    }') + r'''
void load_frame(physics_world_runtime_detail::WorldState &state, const json &data) {
    SourcePhysicsWorldRuntimeAbi abi{};
    abi.gp = data.at("gp").get<decltype(abi.gp)>();
    abi.eflags = data.at("flags");
    abi.x87_status = data.at("fp")[1];
    abi.floating_point = SourcePhysicsFactoryFloatingPoint{data.at("fp")[0], data.at("fp")[2]};
    const auto xmm = unhex(data.at("xmm"));
    std::memcpy(abi.xmm.data(), xmm.data(), xmm.size());
    state.load(abi);
}

unsigned compare(const json &fixture) {
    Memory memory;
    for (const auto &bank : fixture.at("banks")) memory.banks.emplace(bank.at(0), unhex(bank.at(1)));
    auto stores = json::array(), sites = json::array(), reads = json::array();
    memory.read_observer = [&](std::uint32_t address, std::span<const std::byte> bytes) {
        constexpr std::uint32_t registry = 0x566ad8u;
        constexpr std::uint32_t record_size = 0x804u;
        const bool file_handle = address >= registry && address < registry + 6u * record_size &&
                                 (address - registry) % record_size == 0;
        if (address == 0x569af0u || file_handle) {
            if (bytes.size() != 4u) throw std::runtime_error("Cache registry read width differs");
            std::uint32_t value{};
            std::memcpy(&value, bytes.data(), sizeof(value));
            reads.push_back(json::array({address, value}));
        }
    };
    physics_step_detail::FpScope fp({fixture.at("before").at("fp")[0], fixture.at("before").at("fp")[2]});
    SourcePhysicsContactRecordObserver observer = [&](const auto &store) {
        stores.push_back(json::array({store.instruction, store.address, hex(store.before), hex(store.written)}));
    };
    SourcePhysicsContactRuntimeServices services;
    services.instruction = [&](std::uint32_t site) { sites.push_back(site); };
    physics_world_runtime_detail::WorldState state{memory, observer, services, SourcePhysicsContactImage::TitleUpdate15};
    load_frame(state, fixture.at("before"));
    unsigned providers = 0;
    const auto dispatch = [&](auto &child, std::uint32_t owner, std::uint32_t site) {
        if (owner != 0x1aab20u || site != 0x1a3bf1u || ++providers != 1u)
            throw std::runtime_error("Cache selector called the wrong queue provider");
        check_frame(child.save(), fixture.at("lower_before"), 0xec5u);
        std::array<std::byte, 28> arguments;
        memory.read(child.gp[4], arguments);
        if (hex(arguments) != fixture.at("lower_frame").get_ref<const std::string &>())
            throw std::runtime_error("Cache selector queue frame differs");
        // Compare the selector independently of the queue implementation. Its
        // authenticated original child effects and frame come from the capture.
        for (const auto &bank : fixture.at("banks")) memory.write(bank.at(0), unhex(bank.at(2)));
        load_frame(child, fixture.at("lower_after"));
    };
    submission::submit_read(state, dispatch);
    check_frame(state.save(), fixture.at("after"), 0xed5u);
    if (providers != 1u || stores != fixture.at("stores") || reads != fixture.at("reads") || sites != fixture.at("sites"))
        throw std::runtime_error("Cache selector instruction, registry read or store order differs");
    for (const auto &bank : fixture.at("banks"))
        if (memory.banks.at(bank.at(0)) != unhex(bank.at(3))) throw std::runtime_error("Cache selector final bank differs");
    return unsigned(stores.size());
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    std::ifstream input(argv[1]);
    const auto fixtures = json::parse(input);
    unsigned stores = 0;
    for (const auto &row : fixtures) try {
        stores += compare(row);
    } catch (const std::exception &failure) {
        std::cerr << row.at("name") << ": " << failure.what() << '\n';
        return 1;
    }
    std::cout << fixtures.size() << " physical cache submission returns, " << stores << " ordered stores\n";
}
'''


def source_pins():
    paths = (HEADER, 'src/physics/runtime/physics_world_runtime_internal.hpp',
             'src/physics/runtime/physics_contact_runtime_internal.hpp', 'src/physics/runtime/physics_step_internal.hpp',
             'src/physics/runtime/physics_solver_internal.hpp', 'tools/original_audio_cpu.py',
             'tools/validate_native_campaign_menu_local_users_tu15.py', 'tools/validate_native_campaign_game_exit_tu15.py',
             'tools/validate_native_campaign_cache_blocking_read_tu15.py', 'tools/validate_native_campaign_cache_build_check_tu15.py',
             str(Path(__file__).resolve().relative_to(ROOT)))
    return {path: hashlib.sha256((ROOT / path).read_bytes()).hexdigest() for path in paths}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path, required=True)
    args = parser.parse_args()
    scratch = Path(os.environ['HALO2_TEST_SCRATCH'])
    image = Xbe(NEW_DEFAULT)
    code = _Code(image, '.text')
    authenticate(image, code)
    sources = source_pins()
    with ExitStack() as opened:
        files = [opened.enter_context((ROOT / 'assets/disc/maps' / name).open('rb')) for name, _ in FILE_PINS]
        assert all(hashlib.file_digest(file, 'sha256').hexdigest() == pin for file, (_, pin) in zip(files, FILE_PINS))
        with OriginalAudioCpu(image, scratch / 'original.elf', 0x27f, 0x1f80,
                              extra_declared_regions=[(DESTINATION, 0x1000)]) as cpu:
            queue = initialize_queue(cpu, code)
            rows = []
            for profile in profiles(files):
                try:
                    rows.append(capture(cpu, image, code, files, queue, profile))
                except Exception as failure:
                    failure.add_note(str(profile))
                    raise
        for file in files:
            file.seek(0)
        assert all(hashlib.file_digest(file, 'sha256').hexdigest() == pin for file, (_, pin) in zip(files, FILE_PINS))
    assert {row['mode'] for row in rows} == {0, 1, 2, 3}
    assert len({row['payload_sha256'] for row in rows if row['name'].startswith('blocking_')}) == 4
    fixture = scratch / 'original-returns.json'
    fixture.write_text(json.dumps(rows, separators=(',', ':')))
    probe = scratch / 'compare.cpp'
    probe.write_text(COMPARE)
    compilers = {}
    for compiler in ('g++', 'clang++'):
        binary = scratch / compiler
        subprocess.run([compiler, '-std=c++20', '-O2', '-fno-fast-math', '-ffp-contract=off', '-frounding-math',
                        '-Iinclude', '-Isrc', str(probe), '-o', str(binary)], cwd=ROOT, check=True)
        compilers[compiler] = subprocess.check_output([binary, fixture], text=True).strip()
        print(compiler, compilers[compiler], flush=True)
    assert source_pins() == sources
    public_keys = ('name', 'mode', 'active', 'caller', 'caller_resume', 'caller_frame', 'job', 'handle',
                   'encoded_offset', 'file', 'offset', 'size', 'transferred', 'payload_sha256',
                   'original_queue_record', 'original_file_reads', 'lower_frame', 'reads')
    receipt = dict(passed=True, original_sha256=NEW_PIN, original_body_sha256=BODY_SHA, original_table_sha256=TABLE_SHA,
                   original_queue_owner_sha256=LOWER_SHA, original_files=dict(FILE_PINS), source_sha256=sources,
                   cases=len(rows), stores=sum(len(row['stores']) for row in rows),
                   ordered_registry_reads=sum(len(row['reads']) for row in rows), compilers=compilers,
                   original_instructions_patched=False, original_gameplay_provider_returns_injected=False,
                   checks=[{key: row[key] for key in public_keys} for row in rows], owned_scratch=str(scratch),
                   retained_large_artifacts=[])
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(receipt, indent=2) + '\n')


if __name__ == '__main__':
    main()
