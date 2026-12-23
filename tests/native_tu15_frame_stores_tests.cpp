#include "physics/runtime/native_tu15_frame_stores_kernel.hpp"
#include "physics/runtime/native_tu15_frame_impact_request.hpp"
#include "gameplay/weapons/native_tu15_projectile_impact_effect.hpp"
#include "halo2/source_runtime_host_physical_memory.hpp"
#include <iostream>
#include <random>
#include <thread>
#include <tuple>

namespace {
using namespace halo2;
using namespace native_frame_stores;

enum class Case { valid, guard, observer, trace, receipt, watch, service, record, replaced,
                  image, outside, missing, overflow, width, empty, machine };
constexpr Word base = 0x12000f80, first_site = 0x1d31cf;
struct Port {
    State &s;
    bool trace;
    Word stores{};
    void store(Word, Word address, Word value, Word width) {
        ++stores;
        s.memory.write(address, std::as_bytes(std::span(&value, 1)).first(width));
    }
};

// Compare the combined contact handoff to the ordinary seven pushes and
// the real presentation callee. Include emitter edits to the saved caller
// and failures after admission, where replay would duplicate a visible effect.
void contact_request(unsigned seed) {
    using Request = native_update_common::actions::impact::Presentation;
    constexpr Word first = base - 0xf80;
    constexpr Word effect = first + 0x200, frame = first + 0x700;
    const Word top = first + 0x1000 + (seed % 31);
    const bool emitted = seed % 3 != 0;
    const bool failed = emitted && seed % 5 == 0;
    auto run_request = [&](bool direct) {
        SourceRuntimeMemory memory;
        memory.mount(first, std::vector<std::byte>(8192, std::byte{0x9a}),
                     SourceRuntimeMemory::Access::ReadWrite, "impact frame");
        memory.mount(0x48a000, std::vector<std::byte>(4096),
                     SourceRuntimeMemory::Access::ReadWrite, "impact mode");
        const auto put = [&](Word at, Word bits) {
            memory.write(at, std::as_bytes(std::span(&bits, 1)));
        };
        put(top + 0x44, seed * 347);
        put(top + 0x24, effect);
        put(top + 0x22c, 0xffffffff);
        put(effect + 0x58, emitted ? 0x127efe : 0xffffffff);
        put(0x48a0b0, seed * 73);
        Word cursor = 0;
        SourcePhysicsWorldRuntimeServices services;
        services.instruction = [&](Word pc) { cursor = pc; };
        std::array sites{0x38846eu, 0x21f590u, 0x33b595u};
        bool trace = false;
        services.instruction_cursor = {&cursor, &trace, nullptr, sites, std::this_thread::get_id(),
            &services.instruction.target_type(), true};
        SourcePhysicsContactRecordObserver observer;
        State state(memory, observer, services, SourcePhysicsContactImage::TitleUpdate15);
        state.load(SourcePhysicsWorldRuntimeAbi{});
        state.gp = {15 + seed % 6, 4, 5, seed * 193, top, frame, seed + 12, 14};
        SourceRuntimeWriteSerial serial(memory, SourceRuntimeWriteSerial::Visibility::CallBoundary);
        const Owner owner{memory, serial, &seed, cursor, first, first + 8192,
            [](const void *, Word, std::size_t) noexcept { return true; }};
        Scope scope(owner);
        std::array<Word, 8> input{};
        unsigned calls = 0;
        const auto emit = [&](State &live) {
            input = live.gp;
            ++calls;
            put(top - 44, seed + 42);
            if (failed) throw std::runtime_error("interrupt emission");
            live.gp[4] += 52;
        };
        if (direct) {
            const auto saved = state.gp;
            for (Word site : {0x100152u, 0x10018du, 0x1027d2u, 0x1027d7u}) {
                sites[0] = site;
                if (Request::submit(state, state.gp[0], emit) || serial.load() || state.gp != saved || calls)
                    throw std::runtime_error("Observed contact entry changed the caller");
            }
            sites[0] = 0x38846e;
        }
        bool interrupted = false;
        try {
            if (direct) {
                if (!Request::submit(state, state.gp[0], emit))
                    throw std::logic_error("Direct presentation refused");
            } else {
                native_projectile_impact_effect::prepare_presentation(state);
                state.push(0x10018d, 0x100192);
                native_projectile_impact_presentation::run(state, emit);
            }
        } catch (const std::runtime_error &error) {
            if (std::string_view(error.what()) != "interrupt emission") throw;
            interrupted = true;
        }
        if (interrupted != failed || calls != unsigned(emitted))
            throw std::runtime_error("Incorrect effect emission count or fault");
        return std::tuple{memory.checkpoint(), input, state.gp, state.flags.bits(), serial.load(), cursor};
    };
    if (run_request(false) != run_request(true))
        throw std::runtime_error("Changed projectile presentation frame " + std::to_string(seed));
}

void run(unsigned seed, Case test) {
    std::mt19937 random(seed);
    SourceRuntimeMemory bank, other;
    auto initialize = [](SourceRuntimeMemory &m) {
        m.mount(base - 0xf80, std::vector<std::byte>(8192, std::byte{0xa5}),
                SourceRuntimeMemory::Access::ReadWrite, "field test");
    };
    initialize(bank);
    initialize(other);
    Word cursor{};
    SourcePhysicsWorldRuntimeServices services;
    services.instruction = [&](Word pc) { cursor = pc; };
    const std::array sites{test == Case::service ? first_site + 3 : 0x38846eu, 0x21f590u, 0x33b595u};
    bool tracing = test == Case::trace;
    services.instruction_cursor = {&cursor, &tracing, nullptr, sites, std::this_thread::get_id(),
        &services.instruction.target_type(), true};
    SourcePhysicsContactRecordObserver observer;
    if (test == Case::record) observer = [](const auto &) { throw std::runtime_error("Record observed"); };
    State state(test == Case::outside ? other : bank, observer, services,
                test == Case::image ? SourcePhysicsContactImage::MapPack11 : SourcePhysicsContactImage::TitleUpdate15);
    state.load(SourcePhysicsWorldRuntimeAbi{});
    if (test == Case::replaced) services.instruction = [&](Word pc) { cursor = pc; };
    if (test == Case::machine) state.active_mmx.emplace();
    auto fail = [](Word, std::size_t) { throw std::runtime_error("Observed a refused write"); };
    if (test == Case::guard) source_runtime_register_write_guard(bank, &fail, fail);
    if (test == Case::observer) source_runtime_register_write_observer(bank, &fail, fail);
    SourceRuntimeWriteSerial serial(bank, SourceRuntimeWriteSerial::Visibility::CallBoundary);
    std::optional<SourceRuntimeWriteSerial> watch;
    if (test == Case::watch) watch.emplace(bank);
    const Owner owner{bank, serial, &test, cursor, 0, 0,
        [](const void *ctx, Word, std::size_t) noexcept { return *static_cast<const Case *>(ctx) != Case::receipt; }};
    const auto address = test == Case::overflow ? 0xfffffffcu : test == Case::missing ? base + 0x1078 : base + seed % 9;
    std::vector<Field> writes;
    const auto length = test == Case::empty ? 0u : 8u + seed % 57;
    for (unsigned i = 0; i < length; ++i) {
        auto width = std::uint16_t(1 << (random() % 3));
        if (i == 6 && test == Case::width) width = 3;
        writes.push_back({first_site + i, std::uint16_t(i == 0 ? 0 : i == 1 ? 192 : random() % 204), width, Word(random())});
    }
    const auto before = bank.checkpoint();
    if (test == Case::valid) {
        Port port{state, false};
        {
            Scope scope(owner);
            publish(port, address, writes);
        }
        for (auto write : writes)
            other.write(address + write.offset, std::as_bytes(std::span(&write.value, 1)).first(write.width));
        if (Provider::current || port.stores || cursor != writes.back().site || serial.load() != length ||
            bank.checkpoint() != other.checkpoint()) throw std::runtime_error("Field publication mismatch");
        // A recording port must visit each source instruction, even when
        // this state still has an otherwise eligible ordinary cursor.
        port.trace = true;
        {
            Scope scope(owner);
            publish(port, address, writes);
        }
        if (port.stores != length || serial.load() != length * 2) throw std::runtime_error("Trace bypassed");
    } else if (submit(owner, state, address, writes) || cursor || serial.load() || bank.checkpoint() != before) {
        throw std::runtime_error("Unexpected admission or partial write in case " + std::to_string(unsigned(test)));
    }
    // Exercise unaligned, cross-page and backward STOSD with identical
    // admission checks. A rejected operation may resume one store at a time.
    {
        Scope scope(owner);
        const bool reverse = seed & 1;
        state.other_flags = reverse ? 0x400 : 0;
        const Word start = test == Case::valid ? address + 96 : address;
        const Word original = start + (reverse ? 76 : 0);
        Word next = original, count = test == Case::empty ? 0 : test == Case::width ? 19 : 20;
        const auto initial = count;
        const auto serial_before = serial.load();
        const auto observed = cursor;
        const bool cleared = clear_words<0x5068b, 20>(state, next, count);
        if (test == Case::valid) {
            const std::array<std::byte, 80> expected{};
            other.write(start, expected);
            if (!cleared || count || next != (reverse ? start - 4 : start + 80) ||
                serial.load() != serial_before + 20 || cursor != 0x5068b ||
                bank.checkpoint() != other.checkpoint())
                throw std::runtime_error("Direct fill disagrees with twenty word stores");
        } else if (cleared || next != original || count != initial || cursor != observed ||
                   serial.load() != serial_before || bank.checkpoint() != before) {
            throw std::runtime_error("Rejected fill advanced the caller");
        }
    }
    if (test == Case::guard) source_runtime_unregister_write_guard(bank, &fail);
    if (test == Case::observer) source_runtime_unregister_write_observer(bank, &fail);
}

// The impact packet copies nine words twice per forward/backward pair.
// Exercise the complete allowed count range around that specific case.
void copy_case(unsigned seed, Case test) {
    constexpr Word site = 0x100ad6;
    SourceRuntimeMemory bank, other;
    std::mt19937 random(seed);
    std::array<Word, 128> expected;
    for (auto &word : expected) word = random();
    bank.mount(base, std::as_bytes(std::span(expected)), SourceRuntimeMemory::Access::ReadWrite, "copy stack");
    Word cursor{};
    SourcePhysicsWorldRuntimeServices services;
    services.instruction = [&](Word pc) { cursor = pc; };
    bool tracing = test == Case::trace;
    const std::array sites{0x38846eu, 0x21f590u, 0x33b595u};
    services.instruction_cursor = {&cursor, &tracing, nullptr, sites, std::this_thread::get_id(),
                                    &services.instruction.target_type(), true};
    SourcePhysicsContactRecordObserver observe;
    if (test == Case::record) observe = [](const auto &) { throw std::runtime_error("recorded bulk write"); };
    State state(test == Case::outside ? other : bank, observe, services, test == Case::image ?
        SourcePhysicsContactImage::MapPack11 : SourcePhysicsContactImage::TitleUpdate15);
    if (test == Case::replaced) services.instruction = [&](Word pc) { cursor = pc; };
    const bool backward = seed & 1;
    const Word count = test == Case::width ? 17u : test == Case::empty ? 0u : (seed / 2) % 16 + 1u;
    Word src = base + 128, dst = base + 128 + 0x34;
    if (count > 12) dst = src + 96;
    if (test == Case::overflow) dst = 0xfffffffe;
    if (test == Case::machine) dst = src;
    if (test == Case::missing) src = base - 256;
    if ((seed / 32) & 1) std::swap(src, dst);
    const Word stride = backward ? 0xfffffffcu : 4u;
    state.gp = {Word(random()), count, Word(random()), Word(random()), base + 80, Word(random()), src, dst};
    state.other_flags = backward ? 0x400u : 0;
    auto &g = state.gp;
    const auto entry = g;
    auto fail = [](Word, std::size_t) { throw std::runtime_error("unchecked write"); };
    if (test == Case::guard) source_runtime_register_write_guard(bank, &fail, fail);
    if (test == Case::observer) source_runtime_register_write_observer(bank, &fail, fail);
    SourceRuntimeWriteSerial serial(bank, SourceRuntimeWriteSerial::Visibility::CallBoundary);
    std::optional<SourceRuntimeWriteSerial> watched;
    if (test == Case::watch) watched.emplace(bank);
    const Owner owner{bank, serial, &test, cursor, base, base + sizeof expected,
        [](const void *test, Word, std::size_t) noexcept {
            return *static_cast<const Case *>(test) != Case::receipt;
        }};
    struct CopyPort { State &s; std::array<Word, 8> &gp; bool trace; };
    CopyPort port{state, g, false};
    {
        Scope scope(owner);
        const Word pc = test == Case::service ? sites[0] : site;
        if (copy_words(port, pc) != (test == Case::valid))
            throw std::runtime_error("wrong packet admission");
        if (test == Case::valid) {
            for (Word n = 0; n < count; ++n)
                expected[(dst + n * stride - base) / 4] = expected[(src + n * stride - base) / 4];
            if (g[1] || g[6] != src + count * stride || g[7] != dst + count * stride ||
                cursor != site || serial.load() != count) throw std::runtime_error("copy cursor or serial");
            g = entry;
            port.trace = true;
            if (copy_words(port, pc) || g != entry || serial.load() != count)
                throw std::runtime_error("copy trace bypass");
        } else if (g != entry || cursor || serial.load()) throw std::runtime_error("partial copy");
    }
    if (test == Case::guard) source_runtime_unregister_write_guard(bank, &fail);
    if (test == Case::observer) source_runtime_unregister_write_observer(bank, &fail);
    const auto bytes = bank.try_read_view(base, sizeof expected);
    if (!bytes || std::memcmp(bytes->data(), expected.data(), sizeof expected))
        throw std::runtime_error("packet byte mismatch");
}

void physical_channels() {
    SourceRuntimeMemory bank;
    SourceRuntimeHostPhysicalMemory pages(bank);
    const auto page = pages.allocate({0x2000, 0x2d89000, 0x2d8afff, 4096, 4});
    if (page != 0x82d89000u) throw std::runtime_error("Missing physical channel storage");
    const Word block = page + 0xff6;
    Word cursor{};
    SourcePhysicsWorldRuntimeServices services;
    services.instruction = [&](Word pc) { cursor = pc; };
    const std::array sites{0x38846eu, 0x21f590u, 0x33b595u};
    bool tracing{};
    services.instruction_cursor = {&cursor, &tracing, nullptr, sites, std::this_thread::get_id(),
        &services.instruction.target_type(), true};
    SourcePhysicsContactRecordObserver observer;
    State state(bank, observer, services, SourcePhysicsContactImage::TitleUpdate15);
    state.load(SourcePhysicsWorldRuntimeAbi{});
    SourceRuntimeWriteSerial serial(bank, SourceRuntimeWriteSerial::Visibility::CallBoundary);
    const Owner owner{bank, serial, &pages, cursor, 0, 0,
        [](const void *, Word, std::size_t) noexcept { return true; }};
    const auto group = [&](Word value, bool allowed) {
        const std::array writes{Field{first_site, 0, 4, value}, Field{first_site+2, 8, 4, value},
                                Field{first_site+5, 12, 2, value}, Field{first_site+9, 1, 1, value}};
        std::array<std::byte, 16> expected;
        std::memcpy(expected.data(), bank.view(block, expected.size()).data(), expected.size());
        if (allowed) for (const auto& w : writes)
            std::memcpy(expected.data() + w.offset, &w.value, w.width);
        cursor = 0;
        const auto before = serial.load();
        if (submit(owner, state, block, writes) != allowed ||
            serial.load() - before != (allowed ? writes.size() : 0) ||
            cursor != (allowed ? writes.back().site : 0) ||
            std::memcmp(expected.data(), bank.view(block, expected.size()).data(), expected.size()))
            throw std::runtime_error("Physical field batch escaped admission, lost order or changed the serial");
    };
    const auto nested = [&](Word value, bool allowed) {
        using Lease = SourceRuntimeNativeWriteLease;
        using Window = SourceRuntimeNativeWriteWindow;
        const std::array scratch{SourceRuntimeNativeWriteRange{0x60060000, 32}};
        const auto lease = Lease::for_call_boundary(bank, scratch, serial);
        if (!lease) throw std::runtime_error("Placement stack admission failed");
        const Window::WithinCall within{lease};
        const SourceRuntimeNativeWriteRange output{block, 16};
        const auto before = serial.load();
        std::array<std::byte, 16> expected;
        std::memcpy(expected.data(), bank.view(block, expected.size()).data(), expected.size());
        bool stolen{};
        std::thread intruder([&] {
            Window window(bank, output, serial, {}, within);
            stolen = bool(window);
        });
        intruder.join();
        if (stolen) throw std::runtime_error("Foreign executor borrowed a placement lease");
        {
            SourceRuntimeMemory other;
            other.mount(block, std::vector<std::byte>(16), SourceRuntimeMemory::Access::ReadWrite, "other");
            SourceRuntimeWriteSerial remote(other, SourceRuntimeWriteSerial::Visibility::CallBoundary);
            if (Window(other, output, remote, {}, within))
                throw std::runtime_error("Placement lease escaped its bank");
        }
        {
            Window window(bank, output, serial, {}, within);
            if (bool(window) != allowed || Window(bank, output, serial, {}, within))
                throw std::runtime_error("Incorrect nested permission or recursive admission");
            for (Word offset : {0u, 8u, 12u}) {
                const auto data = std::as_bytes(std::span(&value, 1));
                if (window.store(block + offset, data) != allowed)
                    throw std::runtime_error("Nested write disagreed with physical admission");
                if (allowed) std::memcpy(expected.data() + offset, data.data(), data.size());
            }
        }
        if (serial.load() - before != (allowed ? 3 : 0) ||
            std::memcmp(expected.data(), bank.view(block, expected.size()).data(), expected.size()) ||
            Lease::for_call_boundary(bank, scratch, serial))
            throw std::runtime_error("Child window lost stores or released its caller");
    };
    group(0x01020304, true);
    nested(0xdecafbad, true);
    for (Word at : {page, page + 4096}) {
        pages.protect(at, 4096, 2);
        group(0xaabbccdd, false);
        nested(0x55667788, false);
        pages.protect(at, 4096, 4);
        nested(at + 1, true);
        group(at, true);
    }
    {
        SourceRuntimeWriteSerial watch(bank);
        group(0x0708090a, false);
    }
    group(0x11223344, true);
}
}

int main() {
    setenv("HALO2_NATIVE_FRAME_TICK_STATS", "1", 1);
    physical_channels();
    for (unsigned seed = 0; seed < 512; ++seed) contact_request(seed);
    for (unsigned test = 0; test <= unsigned(Case::machine); ++test)
        for (unsigned seed = 0; seed < 64; ++seed) copy_case(seed, Case(test));
    for (unsigned seed = 0; seed < 4096; ++seed) run(seed, Case::valid);
    for (unsigned test = 1; test <= unsigned(Case::machine); ++test)
        for (unsigned seed = 0; seed < 64; ++seed) run(seed, Case(test));
    if (metrics()->impact_requests != 512 || metrics()->weather_blocks != 4096)
        throw std::runtime_error("Incorrect impact or weather publication count");
    std::cout << "4096 direct and recorded field groups matched, " << unsigned(Case::machine)*64
              << " rejections left memory, cursor and store serial unchanged\n";
}
