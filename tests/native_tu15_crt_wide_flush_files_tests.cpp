#include "halo2/detail/physics_scalar_memory.hpp"
#include "halo2/native_tu15_heap_data.hpp"
#include "halo2/native_tu15_world_memory.hpp"
#include "halo2/physics_game_arena_native.hpp"
#include "halo2/physics_live_support_tu15.hpp"
#include "halo2/source_combat_action_tu15.hpp"
#include "halo2/source_process_heap_platform.hpp"

#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string_view>

namespace {
using namespace halo2;
using Word = std::uint32_t;
using physics_step_detail::r;
using physics_step_detail::w;

constexpr auto image = SourcePhysicsContactImage::TitleUpdate15;
constexpr SourcePhysicsFactoryFloatingPoint floating_point{0x27fu, 0x1f80u};
constexpr Word stack = 0x600f0000u, fs = 0x60200000u, caller = 0x603f0000u;
constexpr Word path_address = fs + 0x800u, stream = fs + 0x900u, stream_buffer = fs + 0xa00u;
constexpr Word open_descriptor = 0x3326eau, close_descriptor = 0x3300b3u;
constexpr Word wide_flush = 0x330491u, byte_flush = 0x32d0b1u, buffer_flush = 0x32ca07u;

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

std::string bytes(const SourcePhysicsContactMemory& bank, Word address, Word count) {
    std::string value(count, '\0');
    bank.read(address, std::as_writable_bytes(std::span(value)));
    return value;
}

std::string file_bytes(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    require(file.is_open(), "Could not read owned save file");
    return {std::istreambuf_iterator<char>(file), {}};
}
}

int main() try {
#if !defined(__linux__)
    return 77;
#endif
    const auto* scratch = std::getenv("HALO2_TEST_SCRATCH");
    require(scratch && *scratch, "Run through tools/run_test.py");
    const auto directory = std::filesystem::path(scratch) / "tu15-crt-wide-flush";
    require(std::filesystem::create_directory(directory), "Could not create owned save directory");
    const auto binary_save = directory / "savegame0.bin";
    const auto text_save = directory / "savegame1.bin";
    for (const auto& save : {binary_save, text_save}) {
        std::ofstream initial(save, std::ios::binary);
        initial.write("----", 4);
        initial.close();
        require(initial.good(), "Could not seed owned save file");
    }

    auto bank = native_tu15_world_memory(SourceRuntimeKernelTickCount{0x60212000u, {}, "Native CRT test clock"});
    using Access = SourceRuntimeMemory::Access;
    bank.mount(0x60000000u, std::vector<std::byte>(0x100000u), Access::ReadWrite, "CRT caller stack");
    bank.mount(fs, std::vector<std::byte>(0x2000u), Access::ReadWrite, "CRT thread and caller data");
    bank.mount(0x60400250u, std::array<std::byte, 4>{}, Access::ReadOnly, "Empty allocation notification list");
    put(bank, fs, 0xffffffffu);
    put(bank, fs + 0x20u, 0x60400000u);
    put(bank, fs + 0x28u, fs + 0x400u);
    put(bank, fs + 0x400u + 0x12cu, 1u);
    constexpr Word tls_index = 0x48c920u, tls_table = fs + 0x600u, tls_data = fs + 0x700u;
    if (!bank.try_read_view(tls_index, 4u)) {
        bank.mount(tls_index, std::array<std::byte, 4>{}, Access::ReadWrite, "Retained compiler TLS index");
    }
    require(r(bank, tls_index, 4u) == 0u, "Unexpected native TLS index");
    put(bank, fs + 4u, tls_table);
    put(bank, tls_table, tls_data);
    require(r(bank, 0x41b658u, 4u) == 0x800000ecu, "Cold bank lacks NtWriteFile import");

    SourceRuntimeHostVirtualMemory storage(bank, 0x08000000u);
    PhysicsPlatformLocks locks;
    const PhysicsPlatformLockServices thread{[]{ return 1u; }, {}, {}};
    SourcePhysicsWorldRuntimeServices services;
    SourcePhysicsGameArenaNative arena(bank, {directory, 0x60110000u, floating_point, {}}, services);
    std::vector<std::string> host_writes;
    std::vector<Word> wide_descriptor_sites;
    services.required_owner = [&](auto& memory, const auto& call, auto& abi, const auto& observer) {
        require(&memory == &bank, "Public TU1.5 caller lost its native bank");
        if (call.target >= 0x80000000u) {
            if (call.target == 0x800000ecu) {
                require(call.instruction == 0x2dc2a6u && !call.tail && r(bank, abi.gp[4], 4u) == 0x2dc2acu,
                        "Unexpected original NtWriteFile call frame");
                const auto payload = r(bank, abi.gp[4] + 24u, 4u);
                const auto count = r(bank, abi.gp[4] + 28u, 4u);
                require(count > 0u && count <= 3u, "Unexpected NtWriteFile byte count");
                const auto written = bytes(bank, payload, count);
                require(arena.try_crt_file_call(memory, call, abi, observer) && abi.gp[0] == 0u,
                        "Arena synchronous NtWriteFile failed");
                host_writes.push_back(written);
                return;
            }
            if (arena.try_crt_file_call(memory, call, abi, observer)) return;
        }
        if (source_try_native_process_heap_memory_call(bank, call, abi, image, storage) ||
            source_try_native_physics_lock_call(memory, call, abi, image, locks, thread)) return;

        Word selected;
        switch (call.target) {
        case 0x32cf16u: selected = 0x3293a6u; break;
        case 0x32a6e4u: selected = 0x326b74u; break;
        case 0x32a71fu: selected = 0x326bafu; break;
        case 0x2db419u: selected = 0x2d7969u; break;
        case 0x2de70eu: selected = 0x2dac5eu; break;
        default:
            if (source_physics_live_support_tu15_owns_entry(call.target)) {
                if (call.target == 0x330ac1u) wide_descriptor_sites.push_back(call.instruction);
                source_run_physics_live_support_tu15(memory, call.target, abi, floating_point, services, observer);
                return;
            }
            std::ostringstream message;
            message << "Unexpected CRT owner " << std::hex << call.instruction << " -> " << call.target;
            throw std::runtime_error(message.str());
        }
        source_run_physics_world_runtime_selected_observations(memory, selected, abi, image, floating_point,
                                                                services, observer);
    };

    SourcePhysicsWorldRuntimeAbi input{};
    input.gp[4] = stack;
    input.fs_base = fs;
    input.eflags = 2u;
    input.floating_point = floating_point;
    auto process = input;
    constexpr Word parameters = fs + 0x1000u;
    put(bank, parameters, 0x30u);
    frame(bank, native_tu15_process_heap_arguments(parameters));
    source_run_process_heap_with_native_platform(bank, 0x2da83au, process, image, floating_point, services,
                                                 storage, locks, thread);
    require(process.gp[0] && process.gp[4] == stack + 28u, "Could not initialize native process heap");
    put(bank, 0x56ee28u, process.gp[0]);

    const auto run = [&](Word entry, std::initializer_list<Word> arguments = {}) {
        auto abi = input;
        frame(bank, arguments);
        if (entry == wide_flush) {
            source_run_combat_action_tu15(bank, entry, abi, floating_point, services);
        } else {
            require(source_physics_live_support_tu15_owns_entry(entry), "Missing public CRT entry");
            source_run_physics_live_support_tu15(bank, entry, abi, floating_point, services);
        }
        require(abi.gp[4] == stack + 4u && r(bank, fs, 4u) == 0xffffffffu,
                "Public CRT entry lost its caller frame or exception head");
        return abi.gp[0];
    };

    require(run(0x330b6cu) == 1u && run(0x33042cu) == 0u, "Could not initialize native CRT locks and table");
    const auto open = [&](std::string_view name, Word mode) {
        bank.write(path_address, std::as_bytes(std::span(name.data(), name.size() + 1u)));
        const auto descriptor = run(open_descriptor, {path_address, mode | 2u, 0x40u, 0u});
        require(descriptor == 3u, "Native CRT did not open the first regular descriptor");
        return descriptor;
    };
    const auto init_stream = [&](Word descriptor, Word flags, Word used) {
        put(bank, stream, stream_buffer + used);
        put(bank, stream + 4u, 0u);
        put(bank, stream + 8u, stream_buffer);
        put(bank, stream + 0xcu, flags);
        put(bank, stream + 0x10u, descriptor);
        put(bank, stream + 0x18u, 8u);
    };

    const auto binary = open("n:\\savegame0.bin", 0x8000u);
    init_stream(binary, 6u, 0u);
    require(run(wide_flush, {0x123403a9u, stream}) == 0x03a9u &&
            file_bytes(binary_save) == "\xa9\x03--", "Unbuffered wide flush must persist the low WCHAR");
    require(run(byte_flush, {0x12345662u, stream}) == 0x62u &&
            file_bytes(binary_save) == "\xa9\x03" "b-", "Unbuffered byte flush must persist one byte");
    init_stream(binary, 0x102u, 2u);
    put(bank, stream_buffer, 0x7675u);
    require(run(wide_flush, {0x123403a3u, stream}) == 0x03a3u &&
            file_bytes(binary_save) == "\xa9\x03" "buv" &&
            r(bank, stream, 4u) == stream_buffer + 2u && r(bank, stream + 4u, 4u) == 6u &&
            r(bank, stream_buffer, 2u) == 0x03a3u, "Buffered wide flush must publish pending bytes and stage the WCHAR");
    require(run(buffer_flush, {stream}) == 0u && file_bytes(binary_save) == "\xa9\x03" "buv\xa3\x03",
            "Native stream flush must persist the staged WCHAR");
    require(run(close_descriptor, {binary}) == 0u, "Could not close binary descriptor");

    const auto text = open("n:\\savegame1.bin", 0x4000u);
    init_stream(text, 6u, 0u);
    require(run(wide_flush, {0xau, stream}) == 0xau && file_bytes(text_save) == std::string("\r\n\0-", 4),
            "Wide text flush must preserve its second byte and translate newline");
    require(run(byte_flush, {0xau, stream}) == 0xau && file_bytes(text_save) == std::string("\r\n\0\r\n", 5),
            "Byte text flush must translate newline");
    require(run(close_descriptor, {text}) == 0u, "Could not close text descriptor");

    const std::vector<std::string> expected_writes{"\xa9\x03", "b", "uv", "\xa3\x03", std::string("\r\n\0", 3), "\r\n"};
    require(host_writes == expected_writes, "Synchronous host write payloads differ");
    require(wide_descriptor_sites == std::vector<Word>{0x33058au, 0x330530u, 0x33058au},
            "CombatAction wide flush did not use the three observed descriptor routes");
    std::cout << "TU1.5 CombatAction wide flush and LiveSupport byte flush passed six real arena file writes\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
