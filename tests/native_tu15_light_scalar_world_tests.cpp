// CPU timing through the actual model render and World call chain. The
// diagnostic runner links this file against an already-built halo2_systems.
#include "halo2/cache.hpp"
#include "halo2/physics_live_world_tu15.hpp"
#include "halo2/source_effect_compiled_symbols_tu15.hpp"
#include <array>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <vector>

using namespace halo2;
using Word = std::uint32_t;

// The World comparison can run alongside other builds. Count this worker's
// CPU time, excluding any interval for which the kernel deschedules it.
static std::int64_t worker_time_ns() {
    timespec now{};
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &now))
        throw std::runtime_error("Could not measure attachment worker CPU time");
    return static_cast<std::int64_t>(now.tv_sec) * 1000000000 + now.tv_nsec;
}

int main(int argc, char **argv) try {
    if (argc != 3) throw std::runtime_error("Supply MCC map and private save directory");
    const Cache cache(argv[1]);
    const std::filesystem::path files(argv[2]);
    std::filesystem::create_directories(files);
    PhysicsLiveWorldTu15 world(cache, files);
    auto &bank = world.memory();
    const auto word = [&](Word at) {
        Word value;
        std::memcpy(&value, bank.view(at, 4).data(), 4);
        return value;
    };
    const auto put = [&](Word at, Word value) {
        world.write_source_call_input(at, std::as_bytes(std::span(&value, 1)));
    };
    const auto one = source_object_function_compiled_symbol_tu15(bank, 0xbcbd9u, 0x030005a6u);
    const auto zero = source_object_function_compiled_symbol_tu15(bank, 0xbcbe5u, 0x040005a7u);
    const auto base = bank.find_unowned_range(0x61000000u, 0x68000000u, 0x4000, 4096).value();
    const Word headers = base, slot = base + 0x100, body = base + 0x400;
    const Word instances = base + 0x1000, definition = base + 0x1400, rows = base + 0x1800;
    const Word handle = 0x81000000u;
    const Word previous_headers = word(0x4ecbd0u), previous_instances = word(0x4f0414u);
    const std::vector<std::byte> initial(0x4000);
    bank.mount(base, initial, SourceRuntimeMemory::Access::ReadWrite, "C0756 CPU timing object");
    put(0x4ecbd0u, headers);
    put(headers + 0x44, slot);
    put(slot + 8, body);
    put(body + 0x14, 0xffffffffu);
    put(body + 0xa0, 0x3f000000u);
    put(body + 0x116, 0x240);
    for (Word i : {0, 1, 5, 9}) put(body + 0x240 + i * 4, 0x3f800000u);
    put(0x4f0414u, instances);
    put(instances + 8, definition);
    put(definition, 0x02000000u);
    put(definition + 0x38, 0xffffffffu);
    put(definition + 0x98, rows);
    // Real BAD60 with a named marker and no model returns zero markers.
    // 41970 still evaluates its scale, then bypasses lens submission.
    for (Word i = 0; i < 64; ++i) {
        put(rows + 24 * i, 0x6c656e73u);
        put(rows + 24 * i + 4, 1);
        put(rows + 24 * i + 8, 0x12345678u);
    }
    const auto input = world.prepare_source_call(std::array{0u, handle});
    const auto scale = input.gp[4] - 0x1c90u;
    std::cout << "ready " << one << ' ' << zero << std::endl;
    Word repeats, attachments, named;
    while (std::cin >> repeats >> attachments >> named) {
        if (!repeats || !attachments || attachments > 64 || named > 1)
            throw std::runtime_error("Invalid C0756 timing sample");
        put(definition + 0x94, attachments);
        for (Word i = 0; i < attachments; ++i) put(rows + 24 * i + 16, named ? (i & 1 ? one : zero) : 0);
        const Word expected = named && (attachments & 1) ? 0 : 0x3f000000u;
        const auto run = [&] {
            NativeTu15PhysicsFrameFp fp{input.floating_point->x87_control_word, input.x87_status,
                                        input.floating_point->mxcsr};
            if (!world.try_run_native_render_attachment_tu15(0, handle, fp))
                throw std::runtime_error("World denied unobserved 41970 render entry");
        };
        run();
        if (word(scale) != expected)
            throw std::runtime_error("41970 used an unexpected scale at 41A56");
        const auto start = worker_time_ns();
        for (Word i = 0; i < repeats; ++i) run();
        const auto elapsed = worker_time_ns() - start;
        if (word(scale) != expected)
            throw std::runtime_error("41970 scale drifted during timing");
        std::cout << elapsed << ' ' << word(scale) << std::endl;
    }
    put(0x4ecbd0u, previous_headers);
    put(0x4f0414u, previous_instances);
    bank.release(base);
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
