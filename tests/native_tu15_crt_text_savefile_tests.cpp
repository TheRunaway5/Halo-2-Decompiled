#include "halo2/detail/physics_scalar_memory.hpp"
#include "halo2/native_tu15_heap_data.hpp"
#include "halo2/native_tu15_world_memory.hpp"
#include "halo2/physics_game_arena_native.hpp"
#include "halo2/physics_live_support_tu15.hpp"
#include "halo2/source_process_heap_platform.hpp"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <initializer_list>
#include <iostream>
#include <sstream>
#include <string_view>

namespace {
using namespace halo2;
using Word = std::uint32_t;
using physics_step_detail::r;
using physics_step_detail::w;

constexpr auto image = SourcePhysicsContactImage::TitleUpdate15;
constexpr SourcePhysicsFactoryFloatingPoint fp{0x27fu, 0x1f80u};
constexpr Word stack = 0x600f0000u, fs = 0x60200000u, caller = 0x603f0000u;
constexpr Word path_address = fs + 0x800u, buffer = fs + 0x900u;
constexpr Word open_descriptor = 0x3326eau, read_descriptor = 0x33160cu;
constexpr Word close_descriptor = 0x3300b3u, resize_descriptor = 0x3335cdu;
constexpr Word file_read_site = 0x2dc1c5u, file_extent_site = 0x2dc33fu, file_allocation_site = 0x2dc360u;

void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

void put(SourceRuntimeMemory& bank, Word address, Word value) {
    w(bank, {}, 0u, address, 4u, value);
}

void frame(SourceRuntimeMemory& bank, std::span<const Word> arguments) {
    put(bank, stack, caller);
    Word address = stack + 4u;
    for (const auto value : arguments) {
        put(bank, address, value);
        address += 4u;
    }
}

std::string file_bytes(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    require(file.is_open(), "Could not read the owned save file");
    return {std::istreambuf_iterator<char>(file), {}};
}
}

int main() try {
#if !defined(__linux__)
    return 77; // The production CRT CreateFile owner is currently Linux-only.
#endif
    const auto* scratch = std::getenv("HALO2_TEST_SCRATCH");
    require(scratch && *scratch, "Run through tools/run_test.py");
    const auto directory = std::filesystem::path(scratch) / "tu15-crt-text";
    require(std::filesystem::create_directory(directory), "Could not create the owned save directory");
    const auto save = directory / "savegame0.bin";
    constexpr std::string_view original = "A\r\nB\x1a";
    {
        std::ofstream seed(save, std::ios::binary);
        seed.write(original.data(), original.size());
        seed.close();
        require(seed.good(), "Could not seed the save file ending in Ctrl-Z");
    }

    auto bank = native_tu15_world_memory(SourceRuntimeKernelTickCount{
        0x60212000u, {}, "Native millisecond clock data import"});
    using Access = SourceRuntimeMemory::Access;
    bank.mount(0x60000000u, std::vector<std::byte>(0x100000u), Access::ReadWrite, "CRT caller stack");
    bank.mount(fs, std::vector<std::byte>(0x2000u), Access::ReadWrite, "CRT exception head and caller data");
    bank.mount(0x60400250u, std::array<std::byte, 4>{}, Access::ReadOnly, "Empty allocation notification list");
    put(bank, fs, 0xffffffffu);
    put(bank, fs + 0x20u, 0x60400000u);

    // The live TU1.5 executor binds one compiler TLS slot in its caller bank.
    constexpr Word tls_index = 0x48c920u, tls_table = fs + 0x600u, tls_data = fs + 0x700u;
    if (!bank.try_read_view(tls_index, 4u)) {
        bank.mount(tls_index, std::array<std::byte, 4>{}, Access::ReadWrite, "Native retained TLS index");
    }
    require(r(bank, tls_index, 4u) == 0u, "The native TLS index must identify its single retained slot");
    put(bank, fs + 4u, tls_table);
    put(bank, tls_table, tls_data);
    put(bank, fs + 0x28u, fs + 0x400u);
    put(bank, fs + 0x400u + 0x12cu, 1u);
    constexpr char source_path[] = "n:\\savegame0.bin";
    bank.write(path_address, std::as_bytes(std::span(source_path)));

    require(r(bank, 0x41b624u, 4u) == 0x800000bbu && r(bank, 0x41b6acu, 4u) == 0x800000dbu,
            "The production cold bank lacks the authenticated CloseHandle or ReadFile import");

    SourceRuntimeHostVirtualMemory storage(bank, 0x08000000u);
    PhysicsPlatformLocks locks;
    const PhysicsPlatformLockServices thread{[]{ return 1u; }, {}, {}};
    SourcePhysicsWorldRuntimeServices services;
    SourcePhysicsGameArenaNative arena(bank, {directory, 0x60110000u, fp, {}}, services);
    unsigned descriptor_allocations = 0;
    services.required_owner = [&](auto& memory, const auto& call, auto& abi, const auto& observer) {
        require(&memory == &bank, "The public TU1.5 caller lost its native bank");
        if (call.target >= 0x80000000u && arena.try_crt_file_call(memory, call, abi, observer)) return;
        if (source_try_native_process_heap_memory_call(bank, call, abi, image, storage) ||
            source_try_native_physics_lock_call(memory, call, abi, image, locks, thread)) return;

        Word selected;
        switch (call.target) {
        case 0x32cf16u:
            if (!call.tail && call.instruction == 0x330431u && r(bank, abi.gp[4], 4u) == 0x330436u &&
                r(bank, abi.gp[4] + 4u, 4u) == 0x500u) ++descriptor_allocations;
            selected = 0x3293a6u;
            break;
        case 0x32a6e4u: selected = 0x326b74u; break;
        case 0x32a71fu: selected = 0x326bafu; break;
        case 0x2db419u: selected = 0x2d7969u; break;
        case 0x2de70eu: selected = 0x2dac5eu; break;
        default:
            if (source_physics_live_support_tu15_owns_entry(call.target)) {
                source_run_physics_live_support_tu15(memory, call.target, abi, fp, services, observer);
                return;
            }
            std::ostringstream message;
            message << "Unexpected external owner " << std::hex << call.instruction << " -> " << call.target;
            throw std::runtime_error(message.str());
        }
        source_run_physics_world_runtime_selected_observations(memory, selected, abi, image, fp, services, observer);
    };

    SourcePhysicsWorldRuntimeAbi input{};
    input.gp[4] = stack;
    input.fs_base = fs;
    input.eflags = 2u;
    input.floating_point = fp;
    auto process = input;
    constexpr Word parameters = fs + 0x1000u;
    put(bank, parameters, 0x30u);
    frame(bank, native_tu15_process_heap_arguments(parameters));
    source_run_process_heap_with_native_platform(bank, 0x2da83au, process, image, fp, services, storage, locks, thread);
    require(process.gp[0] && process.gp[4] == stack + 28u, "The process heap constructor failed");
    put(bank, 0x56ee28u, process.gp[0]);

    std::vector<SourcePhysicsContactRecordStore> file_stores;
    const SourcePhysicsContactRecordObserver observe = [&](const auto& store) {
        if (store.instruction == file_read_site || store.instruction == file_extent_site ||
            store.instruction == file_allocation_site) file_stores.push_back(store);
    };
    const auto run = [&](Word entry, std::initializer_list<Word> arguments = {}) {
        auto abi = input;
        frame(bank, arguments);
        try {
            source_run_physics_live_support_tu15(bank, entry, abi, fp, services, observe);
        } catch (const std::exception& error) {
            std::ostringstream message;
            message << "Public TU1.5 CRT entry " << std::hex << entry << " failed: " << error.what();
            throw std::runtime_error(message.str());
        }
        require(abi.gp[4] == stack + 4u && r(bank, fs, 4u) == 0xffffffffu,
                "The public CRT entry lost its caller frame or exception head");
        return abi.gp[0];
    };

    require(run(0x330b6cu) == 1u, "Could not initialize the real CRT locks");
    require(run(0x33042cu) == 0u && descriptor_allocations == 1u && r(bank, 0x573724u, 4u) == 32u,
            "Could not allocate the real CRT descriptor table");
    constexpr Word read_write_text = 0x4002u, deny_none = 0x40u;
    const auto fd = run(open_descriptor, {path_address, read_write_text, deny_none, 0u});
    require(fd == 3u, "Text open did not allocate the first nonstandard descriptor");
    const auto record = r(bank, 0x573740u, 4u) + fd * 40u;
    require((r(bank, record + 4u, 1u) & 0x83u) == 0x81u, "Text descriptor flags differ after open");
    const auto trailing_read = std::ranges::find_if(file_stores, [](const auto& store) {
        return store.instruction == file_read_site && store.written == std::vector{std::byte{0x1a}};
    });
    const auto extent = std::ranges::find(file_stores, file_extent_site, &SourcePhysicsContactRecordStore::instruction);
    const auto allocation = std::ranges::find(file_stores, file_allocation_site, &SourcePhysicsContactRecordStore::instruction);
    require(trailing_read != file_stores.end() && extent != file_stores.end() && allocation != file_stores.end() &&
            trailing_read < extent && extent < allocation && file_bytes(save) == "A\r\nB",
            "Text open did not read and trim Ctrl-Z through the ordered host file operations");

    std::array<std::byte, 8> untouched;
    untouched.fill(std::byte{0x7f});
    bank.write(buffer, untouched);
    require(run(read_descriptor, {fd, buffer, untouched.size()}) == 3u && r(bank, buffer, 3u) == 0x420a41u &&
            r(bank, buffer + 4u, 4u) == 0x7f7f7f7fu, "Text read did not rewind and translate CRLF");
    bank.write(buffer, untouched);
    require(run(read_descriptor, {fd, buffer, untouched.size()}) == 0u &&
            std::ranges::equal(bank.view(buffer, untouched.size()), untouched), "EOF changed the caller buffer");

    require(run(resize_descriptor, {fd, 7u}) == 0u && file_bytes(save) == std::string("A\r\nB\0\0\0", 7u),
            "Public resize did not extend the real file with zeros");
    require(r(bank, record + 4u, 1u) & 0x80u, "Public resize did not restore text mode");
    require(run(read_descriptor, {fd, buffer, untouched.size()}) == 3u && r(bank, buffer, 3u) == 0u,
            "Public resize did not restore the previous file offset");
    require(run(close_descriptor, {fd}) == 0u && r(bank, record, 4u) == 0xffffffffu &&
            !(r(bank, record + 4u, 1u) & 1u), "Close did not retire the public descriptor and backing alias");
    require(file_bytes(save) == std::string("A\r\nB\0\0\0", 7u), "Persisted save bytes differ after close");
    std::cout << "TU1.5 public CRT save file verified Ctrl-Z trim, CRLF read, EOF, zero extension and close\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
