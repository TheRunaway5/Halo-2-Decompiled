#include "physics/runtime/native_tu15_frame_iterator_kernel.hpp"
#include "physics/runtime/native_tu15_object_scan.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"
#include <iostream>
#include <random>
#include <thread>

namespace {
using namespace halo2;
using namespace native_frame_iterator;
using Snapshot = native_object_tick_detail::Registers<State>;
using Port = native_object_tick_detail::boundary::Port<State>;
constexpr Word top = 0x600ee000u, pool = 0x12000000u, data = pool + 0x50;
enum class Test {
    regular, header_alias, table_alias, datum_alias, high_limit, negative, wrap, missing,
    short_stack, short_local, unaligned, wrong_cursor, service, obsolete, observed, trace,
    reference, foreign, mmx, image, watch, guard, receipt, swapped_owner, replaced_argument, record
};
struct Result {
    Snapshot registers;
    SourceRuntimeMemory::Checkpoint storage;
    std::uint64_t writes;
    Word cursor;
};

Result run(Word seed, bool direct, Test test = Test::regular) {
    std::mt19937 random(seed);
    const bool pushed = (seed & 1u) || test == Test::replaced_argument;
    const Word it = top + std::array{4u, 8u, 12u, 20u, 28u}[(seed / 2) % 5];
    const Word resume = std::array{0x15c73fu, 0x15c541u, 0x10296du, 0x102941u,
                                    0xbd904u, 0xbd8dcu}[seed % 6];
    SourceRuntimeMemory bank;
    auto mount = [&](Word at, Word count) {
        bank.mount(at, std::vector<std::byte>(count, std::byte{0xa5}),
                   SourceRuntimeMemory::Access::ReadWrite, "iteration");
    };
    auto put = [&](Word at, Word value) { bank.write(at, std::as_bytes(std::span(&value, 1))); };
    mount(top - 64, 192);
    mount(pool, 4096);
    mount(0x4ecbd0, 4);
    const Word limit = test == Test::regular ? seed % 299 : test == Test::high_limit ? 32768u : 4u;
    const Word first = test == Test::regular ? random() % (limit + 3) : test == Test::negative ? 0xffffu : 0u;
    const Word rows = test == Test::table_alias ? top - 12 : test == Test::datum_alias ? it + 8 :
        test == Test::wrap ? 0xfffffffeu : test == Test::missing ? pool + 4080 : data + seed % 4;
    put(0x4ecbd0, test == Test::header_alias ? top - 0x40 : pool);
    put(pool + 0x38, limit);
    put(pool + 0x44, rows);
    if (test == Test::regular) {
        for (Word i = 0; i < limit; ++i) {
            const Word generation = random() % 3 ? 0x8001u + random() % 0x7fff : 0;
            const Word kind = random() & 0xff;
            put(rows + i * 12, generation | (random() & 0xff0000) | (kind << 24));
            put(rows + i * 12 + 8, seed % 13 ? random() : 0);
        }
    }
    put(it, seed % 11 ? random() : 0);
    put(it + 4, (first << 16) | 0x6d00 | (seed % 7 ? random() & 0xffu : 0u));
    if (pushed) put(top - 4, test == Test::replaced_argument ? it + 4 : it);

    Word cursor{}, other{};
    SourcePhysicsWorldRuntimeServices services;
    services.instruction = [&](Word pc) { cursor = pc; };
    const std::array sites{test == Test::service ? 0xbcf3du : 0x38846eu, 0x21f590u, 0x33b595u};
    bool trace = test == Test::trace;
    services.instruction_cursor = {&cursor, nullptr, &trace, sites, std::this_thread::get_id(),
                                   &services.instruction.target_type(), true};
    SourcePhysicsContactRecordObserver observe;
    if (test == Test::record) observe = [](const auto &) { throw std::runtime_error("unexpected observation"); };
    State state(bank, observe, services, test == Test::image ? SourcePhysicsContactImage::MapPack11 :
                SourcePhysicsContactImage::TitleUpdate15);
    SourcePhysicsWorldRuntimeAbi abi{};
    for (auto &word : abi.gp) word = random();
    abi.eflags = (random() & 0x8d5u) | 2u;
    abi.gp[4] = top + (test == Test::unaligned) - (pushed ? 4 : 0);
    state.load(abi);
    if (test == Test::mmx) state.active_mmx.emplace();
    for (auto &lane : state.xmm) lane = _mm_castsi128_ps(_mm_set1_epi32(int(random())));
    if (test == Test::obsolete) services.instruction = [&](Word pc) { cursor = pc; };
    auto fail = [](Word, std::size_t) { throw std::runtime_error("unexpected mutable access"); };
    if (test == Test::observed) source_runtime_register_write_observer(bank, &fail, fail);
    if (test == Test::guard) source_runtime_register_write_guard(bank, &fail, fail);
    SourceRuntimeWriteSerial serial(bank, SourceRuntimeWriteSerial::Visibility::CallBoundary);
    std::optional<SourceRuntimeWriteSerial> watch;
    if (test == Test::watch) watch.emplace(bank);
    const Owner owner{bank, serial, &test, cursor, top - (test == Test::short_stack ? 20u : 64u),
        test == Test::short_local ? it + 15 : top + 128u,
        [](const void *test, Word at, std::size_t) noexcept {
            return *static_cast<const Test *>(test) != Test::receipt || at < top;
        }};
    if (direct) {
        const auto before = Snapshot::capture(state);
        const auto initial = bank.checkpoint();
        bool accepted = false;
        native_object_tick_detail::Trace<State> recording{};
        Port port(state, test == Test::wrong_cursor ? &other : &cursor,
                  test == Test::reference ? &recording : nullptr, {});
        port.load();
        {
            const auto copy = services;
            Scope scope(owner, test == Test::swapped_owner ? copy : services);
            const auto call = [&] { accepted = advance(port, it, resume, pushed); };
            if (test == Test::foreign) std::thread(call).join();
            else call();
        }
        if (Provider::current || accepted != (test == Test::regular))
            throw std::runtime_error("iterator admission " + std::to_string(int(test)));
        state.gp = port.gp;
        state.flags = port.flags;
        if (!accepted && (serial.load() || cursor || other || !before.same(Snapshot::capture(state)) ||
                          initial != bank.checkpoint()))
            throw std::runtime_error("rejected advance changed state");
    } else {
        if (!pushed) state.push(resume - 6, it);
        state.push(resume - 5, resume);
        native_object_scan_detail::run_source_abi(state);
    }
    if (test == Test::guard) source_runtime_unregister_write_guard(bank, &fail);
    if (test == Test::observed) source_runtime_unregister_write_observer(bank, &fail);
    return {Snapshot::capture(state), bank.checkpoint(), serial.load(), cursor};
}
}

int main() {
    std::array<unsigned, 3> exits{};
    unsigned rejected{};
    for (Word seed = 0; seed < 16384; ++seed) {
        const auto reference = run(seed, false);
        const auto native = run(seed, true);
        if (!reference.registers.same(native.registers) || reference.writes != native.writes ||
            reference.storage != native.storage || reference.cursor != native.cursor) {
            std::cerr << "iterator mismatch at " << seed << '\n';
            return 1;
        }
        if (native.cursor == 0xbcf58) ++exits[0];
        else if (native.cursor == 0xbcf47) ++exits[1];
        else if (native.cursor == 0xbcf65) ++exits[2];
        else return 1;
    }
    for (unsigned test = 1; test <= unsigned(Test::record); ++test)
        for (Word seed = 0; seed < 20; ++seed) {
            run(seed, true, Test(test));
            ++rejected;
        }
    std::cout << exits[0] << " matches, " << exits[1] << " exhausted, " << exits[2] << " initial bounds, "
              << rejected << " unchanged refusals\n";
    return !(exits[0] && exits[1] && exits[2]);
}
