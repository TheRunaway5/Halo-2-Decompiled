#include "physics/runtime/native_tu15_frame_definition_kernel.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"
#include "rendering/effects/native_tu15_effect_reference_element_frame.hpp"
#include <iostream>
#include <random>
#include <thread>

namespace {
using namespace halo2;
using namespace native_frame_definition;
using Snapshot = native_object_tick_detail::Registers<State>;
using Port = native_object_tick_detail::boundary::Port<State>;
constexpr Word top = 0x600e5000, block = 0x12003000, instance = 0x48603c;

enum class Mode { original, draw, update };
enum class Test {
    regular, no_row, missing_base, alias, signed_alias, changed_method, nested, receipt, observer, guard,
    serial, service, wrong_thread, trace, no_stack, unaligned, wrong_owner, new_policy, watched,
    mmx, other_image, compare, invalid_target
};
struct Result {
    Snapshot regs;
    SourceRuntimeMemory::Checkpoint storage;
    std::uint64_t writes;
    Word cursor;
};

Result run(Word seed, Mode mode, Test test = Test::regular) {
    std::mt19937 random(seed);
    SourceRuntimeMemory bank;
    const auto mount = [&](Word at, Word size) {
        bank.mount(at, std::vector<std::byte>(size, std::byte{0x5a}),
                   SourceRuntimeMemory::Access::ReadWrite, "reference");
    };
    const auto put = [&](Word at, Word value, unsigned bytes = 4) {
        bank.write(at, std::as_bytes(std::span(&value, 1)).first(bytes));
    };
    mount(0x4f0414, 4);
    mount(0x486000, 128);
    mount(0x45f2d8, 0xac);
    mount(top - 64, 96);
    mount(block, 768);
    const bool ordinary = test == Test::regular;
    const bool accessor = ordinary ? seed % 6 >= 3 :
        (test != Test::nested && test != Test::no_row && test != Test::signed_alias);
    const Word tag = std::array{0x62736474u, 0x65666665u, 0x62736475u, 0x70727433u,
                                0x5052544du, 0xffffffffu}[ordinary ? seed % 6 : 3];
    const Word idx = ordinary ? std::array{0x8000u, 0x7fffu, 0xffffu, 0u, 1u, 0x100u}[(seed / 6) % 6] : 0;
    const Word handle = (random() & 0xffff0000u) | idx;
    const Word table = test == Test::alias ? instance - 4 : test == Test::signed_alias ? top - 8 :
        0x61000000u + (seed & 3u);
    const Word group = table + idx * 16u - (idx & 0x8000u ? 0x100000u : 0u);
    const Word definition = block + 0xb0;
    const Word event_list = block + 0x1c0;
    const Word element = test == Test::no_row ? block + 762 : block + 0x20 + (seed & 1u);
    const Word part = std::array{0u, 1u, 0xffffffffu, 0x80000000u, 2u}[(seed / 7) % 5];
    if (test != Test::alias && test != Test::signed_alias) {
        mount(group, 12);
        if (idx >= 0x8000) mount(table + idx * 16, 12);
    }
    put(0x4f0414, table);
    put(group, tag);
    put(table + idx * 16 + 8, definition);
    if (test != Test::no_row) {
        put(element + 0xe, random() & 0xffffu, 2);
        put(element + 0x10, handle);
        put(element + 0x14, part);
    }
    put(definition + 0x18, event_list);
    put(event_list + part * 56 + 0x34, random());
    put(instance, 0x45f330);
    put(instance + 12, 0x45f2d8);
    put(0x45f330 + 0x50, test == Test::changed_method ? 0x22b710 : 0x22b790);
    put(0x45f2d8 + 0x50, 0x22b790);
    if (test == Test::missing_base) put(0x4f0414, 0x100);
    Word cursor{};
    Services services;
    services.instruction = [&](Word value) { cursor = value; };
    const std::array sites{test == Test::service ? 0x13a6dcu : 0x38846eu, 0x21f590u, 0x33b595u};
    bool trace = test == Test::trace;
    services.instruction_cursor = {&cursor, &trace, nullptr, sites, std::this_thread::get_id(),
                                   &services.instruction.target_type(), true};
    SourcePhysicsContactRecordObserver observe;
    if (test == Test::observer) observe = [](const auto &) { throw std::runtime_error("unexpected record"); };
    State state(bank, observe, services, test == Test::other_image ? SourcePhysicsContactImage::MapPack11 :
                SourcePhysicsContactImage::TitleUpdate15);
    SourcePhysicsWorldRuntimeAbi abi{};
    for (auto &word : abi.gp) word = random();
    abi.gp[1] = element;
    abi.gp[2] = handle;
    abi.gp[4] = top + (test == Test::unaligned);
    abi.eflags = (random() & 0x8d5u) | 0x202;
    if (test == Test::mmx) abi.active_mmx.emplace();
    state.load(abi);
    for (auto &v : state.xmm) v = _mm_castsi128_ps(_mm_set1_epi32(int(random())));
    if (test == Test::new_policy) services.instruction = [&](Word value) { cursor = value; };
    auto fail = [](Word, std::size_t) { throw std::runtime_error("unexpected write"); };
    if (test == Test::watched) source_runtime_register_write_observer(bank, &fail, fail);
    if (test == Test::guard) source_runtime_register_write_guard(bank, &fail, fail);
    SourceRuntimeWriteSerial serial(bank, SourceRuntimeWriteSerial::Visibility::CallBoundary);
    std::optional<SourceRuntimeWriteSerial> subscriber;
    if (test == Test::serial) subscriber.emplace(bank);
    const Owner owner{bank, serial, &test, cursor, top - (test == Test::no_stack ? 4u : 64u), top + 32,
        [](const void *p, Word at, std::size_t) noexcept {
            return *static_cast<const Test *>(p) != Test::receipt || at > instance + 12;
        }};
    const Word target = test == Test::invalid_target ? 0x22b790 : accessor ? 0x13a6b0 : 0x178070;
    const Word resume = accessor ? 0x1772ec : 0x17711d;
    if (mode == Mode::original) {
        state.push(resume - 5, resume);
        auto before = [](State &, Word) {};
        auto dispatch = [&](State &s, Word child, Word) {
            if (child != 0x22b790) throw std::runtime_error("unexpected reference");
            auto none = [](State &, Word, Word) { throw std::runtime_error("nested call"); };
            native_effect_reference_element_detail::run_private(s, child, before, none);
        };
        native_effect_reference_element_detail::run_private(state, target, before, dispatch);
    } else {
        const auto before = Snapshot::capture(state);
        const auto bytes = bank.checkpoint();
        bool accepted = false;
        native_object_tick_detail::Trace<State> recording{};
        Port port(state, &cursor, test == Test::compare ? &recording : nullptr, {});
        port.load();
        {
            const auto copy = services;
            Scope scope(owner, test == Test::wrong_owner ? copy : services);
            const auto call = [&] {
                if (mode == Mode::draw) accepted = lookup(port, target, resume);
                else accepted = lookup(bank, abi, observe, services, target, resume);
            };
            if (test == Test::wrong_thread) std::thread(call).join();
            else call();
        }
        if (Provider::current || accepted != ordinary)
            throw std::runtime_error("wrong definition admission " + std::to_string(int(test)));
        if (mode == Mode::draw) { state.gp = port.gp; state.flags = port.flags; }
        else {
            state.gp = abi.gp;
            state.flags.load(abi.eflags);
            if ((abi.eflags & ~0x8d5u) != 0x202) throw std::runtime_error("unrelated flags changed");
        }
        if (!accepted && (serial.load() || cursor || !before.same(Snapshot::capture(state)) ||
                          bytes != bank.checkpoint()))
            throw std::runtime_error("refused definition changed state");
    }
    if (test == Test::guard) source_runtime_unregister_write_guard(bank, &fail);
    if (test == Test::watched) source_runtime_unregister_write_observer(bank, &fail);
    return {Snapshot::capture(state), bank.checkpoint(), serial.load(), cursor};
}
}
int main() {
    unsigned compared{}, refused{};
    for (Word seed = 0; seed < 8192; ++seed) {
        const auto original = run(seed, Mode::original);
        for (auto mode : {Mode::draw, Mode::update}) {
            const auto native = run(seed, mode);
            if (!native.regs.same(original.regs) || native.storage != original.storage ||
                native.writes != original.writes || native.cursor != original.cursor) {
                std::cerr << "mismatch at " << seed << " mode " << int(mode) << " writes " << native.writes
                          << '/' << original.writes << " pc " << native.cursor << '/' << original.cursor
                          << " flags " << native.regs.flags.bits() << '/' << original.regs.flags.bits()
                          << " same bytes " << (native.storage == original.storage) << '\n';
                for (unsigned i = 0; i < 8; ++i)
                    if (native.regs.gp[i] != original.regs.gp[i])
                        std::cerr << "r" << i << " " << std::hex << native.regs.gp[i] << '/'
                                  << original.regs.gp[i] << '\n';
                return 1;
            }
            ++compared;
        }
    }
    for (unsigned t = 1; t <= unsigned(Test::invalid_target); ++t)
        for (Word seed = 0; seed < 16; ++seed)
            for (auto mode : {Mode::draw, Mode::update}) {
                if (mode == Mode::update && (Test(t) == Test::other_image || Test(t) == Test::compare)) continue;
                run(seed, mode, Test(t));
                ++refused;
            }
    std::cout << compared << " direct references, " << refused << " unchanged refusals\n";
}
