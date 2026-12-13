#include "halo2/death_startup_native.hpp"
#include "halo2/detail/native_crt_image.hpp"
#include "halo2/detail/physics_scalar_memory.hpp"
#include "halo2/source_process_heap_platform.hpp"
#include "halo2/source_runtime_image.hpp"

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

constexpr auto image = SourcePhysicsContactImage::MapPack11;
constexpr SourcePhysicsFactoryFloatingPoint fp{0x27fu, 0x1f80u};
constexpr Word stack = 0x6000f000u, fs = 0x60200000u, caller = 0x603f0000u;
constexpr Word stack_end = 0x60010000u, main_thread = 0x60300000u;
constexpr Word path_address = fs + 0x800u, buffer = fs + 0x900u;
constexpr Word open_descriptor = 0x32eb7au, read_descriptor = 0x32da9cu;
constexpr Word close_descriptor = 0x32c543u, resize_descriptor = 0x32fa5du;
constexpr Word file_read_site = native_crt_image::Addresses<image>::xapi(0x2dc1c5u);
constexpr Word file_extent_site = native_crt_image::Addresses<image>::xapi(0x2dc33fu);
constexpr Word file_allocation_site = native_crt_image::Addresses<image>::xapi(0x2dc360u);

void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

void put(SourceRuntimeMemory& bank, Word address, Word value) {
    w(bank, {}, 0u, address, 4u, value);
}

void frame(SourceRuntimeMemory& bank, std::initializer_list<Word> arguments) {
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

int main(int argc, char** argv) try {
#if !defined(__linux__)
    return 77; // The production CRT CreateFile owner is currently Linux-only.
#endif
    if (argc != 2 || !std::filesystem::is_regular_file(argv[1])) return 77;
    const auto* scratch = std::getenv("HALO2_TEST_SCRATCH");
    require(scratch && *scratch, "Run through tools/run_test.py");
    const auto directory = std::filesystem::path(scratch) / "mappack11-crt-text";
    require(std::filesystem::create_directory(directory), "Could not create the owned save directory");
    const auto save = directory / "savegame0.bin";
    constexpr std::string_view original = "A\r\nB\x1a";
    {
        std::ofstream seed(save, std::ios::binary);
        seed.write(original.data(), original.size());
        seed.close();
        require(seed.good(), "Could not seed the save file ending in Ctrl-Z");
    }

    auto bank = load_source_runtime_image_1_1(argv[1]);
    using Access = SourceRuntimeMemory::Access;
    constexpr Word stack_base = 0x60000000u;
    bank.mount(stack_base, std::vector<std::byte>(stack_end - stack_base), Access::ReadWrite, "CRT caller stack");
    bank.mount(fs, std::vector<std::byte>(0x2000u), Access::ReadWrite, "CRT exception head and caller data");
    bank.mount(main_thread, std::vector<std::byte>(0x1000u), Access::ReadWrite, "Native main-thread context");
    bank.mount(0x60400250u, std::array<std::byte, 4>{}, Access::ReadOnly, "Empty allocation notification list");
    put(bank, fs, 0xffffffffu);
    put(bank, fs + 0x20u, 0x60400000u);
    put(bank, fs + 0x28u, main_thread);
    put(bank, main_thread + 0x12cu, 1u);
    constexpr char source_path[] = "n:\\savegame0.bin";
    bank.write(path_address, std::as_bytes(std::span(source_path)));

    SourceRuntimeHostVirtualMemory storage(bank, 0x08000000u);
    PhysicsPlatformLocks locks;
    const PhysicsPlatformLockServices thread{[]{ return 1u; }, {}, {}};
    SourcePhysicsContactRuntimeServices heap;
    unsigned descriptor_allocations = 0;
    heap.required_owner = [&](auto& memory, const auto& call, auto& abi, const auto& observer) {
        if (source_try_native_process_heap_memory_call(bank, call, abi, image, storage)) return;
        // The CRT wrappers use a synchronized view of the same source bank.
        if (source_try_native_physics_lock_call(memory, call, abi, image, locks, thread)) return;
        if (source_try_native_mappack11_heap_call(bank, memory, call, abi, fp, heap, storage, locks, thread, observer)) return;
        if (native_crt_image::mappack11_table_heap_call(call.instruction, call.target)) {
            require(&memory == &bank && !call.tail && r(bank, abi.gp[4], 4u) == call.instruction + 5u,
                    "CRT heap allocation lost its authenticated frame");
            source_run_physics_world_with_native_platform(bank, call.target, abi, image, fp, heap, locks, thread, observer);
            if (call.instruction == 0x32c8c1u && abi.gp[0]) ++descriptor_allocations;
            return;
        }
        if (call.target == 0x326b74u || call.target == 0x326bafu || call.target == 0x2db3c6u) {
            source_run_physics_world_with_native_platform(memory, call.target, abi, image, fp, heap, locks, thread, observer);
            return;
        }
        if (call.target == 0x2d9d19u && call.instruction == 0x2db217u) {
            source_run_process_heap_with_native_platform(bank, call.target, abi, image, fp, heap, storage, locks, thread, observer);
            return;
        }
        std::ostringstream message;
        message << "Unexpected external owner " << std::hex << call.instruction << " -> " << call.target;
        throw std::runtime_error(message.str());
    };
    SourceDeathWorldSchedulerServices external;
    external.runtime.required_owner = [&](auto& memory, const auto& call, auto& abi, const auto& observer) {
        heap.required_owner(memory, call, abi, observer);
    };

    SourceUnitAnimationRuntimeAbi input{};
    input.gp[4] = stack;
    input.fs_base = fs;
    input.eflags = 2u;
    input.floating_point = fp;
    auto process = input;
    constexpr Word parameters = fs + 0x1000u;
    put(bank, parameters, 0x30u);
    frame(bank, {2u, 0u, r(bank, 0x10134u, 4u), r(bank, 0x10138u, 4u), 0u, parameters});
    source_run_process_heap_with_native_platform(bank, 0x2da83au, process, image, fp, heap, storage, locks, thread);
    require(process.gp[0] && process.gp[4] == stack + 28u, "The process heap constructor failed");
    put(bank, 0x566f08u, process.gp[0]);

    std::vector<SourcePhysicsContactRecordStore> file_stores;
    const SourcePhysicsContactRecordObserver observe = [&](const auto& store) {
        if (store.instruction == file_read_site || store.instruction == file_extent_site ||
            store.instruction == file_allocation_site) file_stores.push_back(store);
    };
    SourceDeathStartupNative startup(bank, {directory, 0x60110000u, fp, {}}, external, observe);
    const auto run = [&](Word entry, std::initializer_list<Word> args = {}) {
        auto abi = input;
        frame(bank, args);
        try {
            startup.run(entry, abi);
        } catch (const std::exception& error) {
            std::ostringstream message;
            message << "Public CRT entry " << std::hex << entry << " failed: " << error.what();
            throw std::runtime_error(message.str());
        }
        require(abi.gp[4] == stack + 4u && r(bank, fs, 4u) == 0xffffffffu,
                "The public CRT entry lost its caller frame or exception head");
        return abi.gp[0];
    };

    require(run(0x32cffcu) == 1u, "Could not initialize the real CRT locks");

    // Mount the native main thread's TLS block using the image descriptor,
    // as the MapPack11 multiplayer startup owner does before CRT file I/O.
    constexpr Word tls_descriptor = 0x418070u;
    const auto tls_index = r(bank, tls_descriptor + 8u, 4u);
    const auto zero_fill = r(bank, tls_descriptor + 16u, 4u);
    require(r(bank, tls_descriptor, 4u) == 0u && r(bank, tls_descriptor + 4u, 4u) == 0u &&
            tls_index == 0x487620u && zero_fill == 0x90u, "The authenticated MapPack11 TLS descriptor differs");
    const auto tls_bytes = ((zero_fill + 15u) & ~15u) + 4u;
    const auto tls_block = stack_end - tls_bytes;
    put(bank, fs + 4u, stack_end);
    put(bank, main_thread + 0x28u, tls_block);
    put(bank, tls_index, 0u - tls_bytes / 4u);
    put(bank, 0x566ef8u, tls_bytes);
    put(bank, tls_block, tls_block + 4u);

    require(run(0x32c8bcu) == 0u && descriptor_allocations == 1u && r(bank, 0x56b804u, 4u) == 32u,
            "Could not allocate the real CRT descriptor table");
    constexpr Word read_write_text = 0x4002u, deny_none = 0x40u;
    const auto fd = run(open_descriptor, {path_address, read_write_text, deny_none, 0u});
    require(fd == 3u, "Text open did not allocate the first nonstandard descriptor");
    const auto record = r(bank, 0x56b820u, 4u) + fd * 40u;
    require((r(bank, record + 4u, 1u) & 0x83u) == 0x81u, "Text descriptor flags differ after open");
    const auto trailing_read = std::ranges::find_if(file_stores, [](const auto& store) {
        return store.instruction == file_read_site && store.written == std::vector{std::byte{0x1a}};
    });
    const auto extent = std::ranges::find(file_stores, file_extent_site, &SourcePhysicsContactRecordStore::instruction);
    const auto allocation = std::ranges::find(file_stores, file_allocation_site, &SourcePhysicsContactRecordStore::instruction);
    require(trailing_read != file_stores.end() && extent != file_stores.end() && allocation != file_stores.end() &&
            trailing_read < extent && extent < allocation && file_bytes(save) == "A\r\nB",
            "Text open did not read and trim Ctrl-Z through the ordered host file operations");

    const std::array untouched{std::byte{0x7f}, std::byte{0x7f}, std::byte{0x7f}, std::byte{0x7f},
                               std::byte{0x7f}, std::byte{0x7f}, std::byte{0x7f}, std::byte{0x7f}};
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
    std::cout << "MapPack11 public CRT save file verified Ctrl-Z trim, CRLF read, EOF, zero extension and close\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
