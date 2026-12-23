#include "rendering/models/native_tu15_frame_bitmap_kernel.hpp"
#include "physics/runtime/native_tu15_update_queries.hpp"
#include <iostream>
#include <random>
#include <thread>

namespace {
using namespace halo2;
namespace bitmap = native_frame_bitmap;
using Word = bitmap::Word;
using Byte = bitmap::Byte;
using World = bitmap::State;
using Registers = native_object_tick_detail::Registers<World>;
constexpr Word top = 0x600ee000u, pool = 0x12000000u, manager = pool + 0x100, table = pool + 0x200,
               pages = pool + 0x300, records = pool + 0x400, tags = pool + 0x500, descriptor = pool + 0x600,
               list = pool + 0x700, entries = pool + 0x720, row = pool + 0x800;

// Compare the exact handoff to the real software builder or pager. Neither
// side guesses the callback's response or fabricates a resident page.
struct Handoff { Word target; };
namespace reference {
using namespace physics_world_runtime_detail;
static void run_12f330(WorldState &) { throw Handoff{0x12f330}; }
static void run_12f620(WorldState &) { throw Handoff{0x12f620}; }
static void run_12f4a0(WorldState &) { throw Handoff{0x12f4a0}; }
static __m128 ordered_add(__m128 a, __m128 b) {
    asm volatile("addss %1,%0" : "+x"(a) : "x"(b) : "memory");
    return a;
}
static __m128 ordered_mul(__m128 a, __m128 b) {
    asm volatile("mulss %1,%0" : "+x"(a) : "x"(b) : "memory");
    return a;
}
#include "bitmap_reference.inc"
}

enum class Test {
    regular, build_missing, build_expired, denied_receipt, denied_publication, no_receipts, no_policy,
    alias_stack, alias_bitmap, alias_ready, short_stack, short_row, missing_page, page_overflow,
    stamp_overflow, readonly_stamp, readonly_row, unknown_selector, wrong_mode, level, high_lane, mmx,
    observer, guard, trace, trace2, other_image, foreign, stale, record_observer, unaligned, watch,
    wrong_cursor, fp_unmasked, unbound
};
enum class Path { literal, direct, caller, verification };
struct Snapshot {
    Registers regs;
    SourceRuntimeMemory::Checkpoint bytes;
    std::uint64_t stores;
    Word cursor, handoff;
    std::string fault;
};
struct Coverage {
    Word checks{}, fallback{}, requests{}, builds{}, pager{}, faults{}, refusals{};
} counts;
const bool force_reference = native_small_queries_detail::flag("HALO2_REFERENCE_FRAME_BITMAP") ||
                             native_small_queries_detail::flag("HALO2_REFERENCE_BITMAP_RESIDENCY");

Snapshot run(Word seed, Path path, bool caller, Test test = Test::regular) {
    std::mt19937 random(seed);
    const auto bits = [&] { return Word(random()); };
    const bool regular = test == Test::regular;
    const bool build = test == Test::build_missing || test == Test::build_expired;
    const Word mode = regular ? seed % 20 : build || test == Test::unknown_selector ? 3u : 6u;
    SourceRuntimeMemory bank;
    using Access = SourceRuntimeMemory::Access;
    const auto mount = [&](Word address, Word size, Access access = Access::ReadWrite) {
        bank.mount(address, std::vector<std::byte>(size), access, "bitmap");
    };
    const auto put = [&](Word address, const auto &value) {
        bank.write(address, std::as_bytes(std::span(&value, 1)));
    };
    mount(top - 160, 192);
    mount(pool, 0x800);
    mount(0x4f0414, 4);
    mount(0x4f2d20, 0x40);
    mount(0x474d90, 0x20);
    mount(0x46a0d0, 0xc0);
    mount(0x12f7dc, 26);
    // Retail TU1.5 jump table at 12F7DC and selector bytes at 12F7E4.
    put(0x12f7dc, test == Test::unknown_selector ? 0x12f7d5u : 0x12f7d6u);
    put(0x12f7e0, 0x12f7d8u);
    put(0x12f7e4, std::array<Byte, 18>{0,0,0,0,0,0,0,0,0,0,0,1,1,1,1,1,0,0});
    put(0x46a0d0, 0x3f800000u);
    put(0x46a11c, 0x40000000u);
    put(0x46a18c, mode == 14 || test == Test::guard || test == Test::build_missing ?
                  0x7f812345u : mode == 15 ? bits() : 0x3c23d70au);
    put(0x474da1, Byte(mode != 5));
    put(0x4f2d38, Byte(mode == 3 || mode == 4));
    put(0x4f2d4b, Byte(mode == 2 || mode == 3 || mode == 4 || mode == 11 || mode == 12 || mode == 17));
    put(0x4f2d4c, !regular ? 0u : mode == 14 ? 0xffc43210u : mode >= 15 ? bits() : 0u);
    const Word clock = !regular ? 80 : mode == 5 ? 0x7ffffffe : mode == 6 ? 0xffffffff : bits();
    put(0x4f2d58, clock);
    put(0x4f2d24, pool);
    put(0x4f2d34, manager);
    put(pool + 0x44, test == Test::page_overflow ? 0xfffffff0u :
                    test == Test::missing_page ? 0x70000000u : pages);
    put(manager + 0x64, table);
    put(manager + 0x38, bits());
    const Word stamp_base = test == Test::alias_stack ? top - 8 - 44 :
        test == Test::alias_bitmap ? row + 0x50 - 44 :
        test == Test::alias_ready ? pages + 43 - 44 :
        test == Test::stamp_overflow ? 0xfffffffeu :
        test == Test::readonly_stamp ? 0x13000000u : records;
    if (test == Test::readonly_stamp) mount(stamp_base, 0x100, Access::ReadOnly);
    put(table + 0x44, stamp_base);
    for (Word i = 1; i <= 3; ++i)
        put(pages + i * 40 + 3, Byte(mode != 10));
    const Word address = row + (regular && (seed & 64));
    bitmap::Bitmap data{};
    data.flags = mode < 2 ? 0x80u : 2u;
    data.format = mode == 11 ? Byte(12 + bits() % 5) : mode == 12 ? 0 :
                  mode == 17 ? Byte(19 + bits() % 237) : Byte(1 + bits() % 11);
    data.bias = mode == 7 ? 100 : mode == 8 ? 200 : mode >= 13 ? Byte(bits()) : 0;
    data.cutoff = mode == 9 ? 0 : mode == 13 ? 0x7f812345 : mode > 15 ? bits() : 0x40a00000;
    data.resource = mode == 0 || (regular && mode >= 11 && (seed & 32)) ? bits() | 1 : 0;
    data.deadline = mode == 16 ? bits() : clock + ((seed / 20) % 3) - 1u;
    data.software = test == Test::build_expired ? 0x80000000 : mode == 3 && !build ? 24u : 0;
    data.count = build ? 1u : mode == 4 ? Word(0 - (bits() & 0x7fffffffu)) : 0u;
    for (Word i = 0; i < 3; ++i)
        data.handles[i] = mode == 18 ? bitmap::none : (bits() & 0xffff0000u) | (i + 1u);
    const auto bytes = std::as_bytes(std::span(&data, 1));
    bank.mount(address, bytes.first(test == Test::short_row ? bytes.size() - 1 : bytes.size()),
               test == Test::readonly_row ? Access::ReadOnly : Access::ReadWrite, "bitmap row");
    put(top, 0x13370000u);
    put(top + 4, list);
    put(list, 1u);
    put(list + 4, entries);
    put(entries + 4, 0x80010003u);
    put(0x4f0414, tags);
    put(tags + 3 * 16 + 8, descriptor);
    put(descriptor + 0x44, 1u);
    put(descriptor + 0x48, address);

    Word cursor{}, other_cursor{}, handoff{};
    std::string fault;
    SourcePhysicsWorldRuntimeServices services;
    services.instruction = [&](Word pc) { cursor = pc; };
    constexpr std::array sites{0x38846eu, 0x21f590u, 0x33b595u};
    bool trace = test == Test::trace, trace2 = test == Test::trace2;
    services.instruction_cursor = {&cursor, &trace, &trace2, sites, std::this_thread::get_id(),
                                   &services.instruction.target_type(), true};
    SourcePhysicsContactRecordObserver observer;
    if (test == Test::record_observer)
        observer = [](const auto &) { throw std::runtime_error("unexpected observation"); };
    World state(bank, observer, services, test == Test::other_image ? SourcePhysicsContactImage::MapPack11 :
                SourcePhysicsContactImage::TitleUpdate15);
    SourcePhysicsWorldRuntimeAbi abi{};
    for (auto &value : abi.gp) value = bits();
    abi.eflags = (bits() & 0xcd5u) | 2u;
    abi.gp[4] = top + (test == Test::unaligned);
    abi.gp[6] = address;
    abi.gp[2] = test == Test::wrong_mode ? 6u : 2u;
    state.load(abi);
    for (auto &value : state.xmm)
        value = _mm_castsi128_ps(_mm_set_epi32(int(bits()), int(bits()), int(bits()), int(bits())));
    state.xmm[1] = test == Test::level ? _mm_set_ss(1) : _mm_setzero_ps();
    state.xmm[2] = test == Test::high_lane ? _mm_set_ps(1,0,0,0) : _mm_setzero_ps();
    if (test == Test::mmx) state.begin_mmx();
    if (test == Test::stale) services.instruction = [&](Word pc) { cursor = pc; };
    auto fail = [](Word, std::size_t) { throw std::runtime_error("unexpected mutable access"); };
    if (test == Test::observer) source_runtime_register_write_observer(bank, &fail, fail);
    if (test == Test::guard) source_runtime_register_write_guard(bank, &fail, fail);
    SourceRuntimeWriteSerial serial(bank, SourceRuntimeWriteSerial::Visibility::CallBoundary);
    std::optional<SourceRuntimeWriteSerial> watch;
    if (test == Test::watch) watch.emplace(bank);
    bitmap::Owner owner{bank, serial, test == Test::no_receipts ? nullptr : &test,
        test == Test::wrong_cursor ? other_cursor : cursor, top - (test == Test::short_stack ? 12u : 160u),
        top + 32, [](const void *context, Word at, std::size_t) noexcept {
            const auto test = *static_cast<const Test *>(context);
            return !(test == Test::denied_receipt && at == records + 44) &&
                   !(test == Test::denied_publication && at == row + 0x50);
        }};
    if (test == Test::no_policy) owner.unwatched = nullptr;
    _mm_setcsr(test == Test::fp_unmasked ? 0x1f00u : 0x1f80u | (bits() & 0xe07fu));
    try {
        if (path == Path::literal) {
            if (caller) reference::run_171980(state);
            else {
                state.push(0x171a0a, 0x171a0f);
                reference::run_12f800(state);
            }
        } else if (caller) {
            bitmap::Scope scope(owner);
            native_object_tick_detail::Trace<World> replay;
            const bool verify = path == Path::verification;
            native_live_update_queries::Frame<World> frame(state, &cursor, verify ? &replay : nullptr);
            if (frame.refresh([&](World &world) {
                    ++counts.fallback;
                    if (regular && !verify && !force_reference)
                        throw std::runtime_error("admissible caller still pushed the translated query");
                    reference::run_12f800(world);
                }, [&](World &world) {
                    ++counts.requests;
                    reference::run_12f910(world);
                })) throw std::runtime_error("caller suspended");
            if (verify && replay.calls.empty() && !(std::int32_t(data.deadline) > std::int32_t(clock) &&
                                                    data.resource))
                throw std::runtime_error("caller verification lost the query boundary");
        } else {
            const auto before = Registers::capture(state);
            const auto snapshot = bank.checkpoint();
            bool accepted{};
            {
                std::optional<bitmap::Scope> scope;
                if (test != Test::unbound) scope.emplace(owner);
                auto call = [&] { accepted = bitmap::Provider::peek(state); };
                if (test == Test::foreign) std::thread(call).join();
                else call();
            }
            if (accepted != (regular && !force_reference))
                throw std::runtime_error("wrong bitmap admission " + std::to_string(int(test)) +
                                         " seed " + std::to_string(seed));
            if (!accepted) {
                ++counts.refusals;
                if (serial.load() || cursor || other_cursor || !before.same(Registers::capture(state)) ||
                    snapshot != bank.checkpoint() || bool(state.active_mmx) != (test == Test::mmx))
                    throw std::runtime_error("refused query changed machine or stores");
            } else ++counts.checks;
        }
    } catch (const Handoff &call) {
        handoff = call.target;
        if (path != Path::literal) {
            if (handoff == 0x12f330) ++counts.builds;
            if (handoff == 0x12f620) ++counts.pager;
        }
    } catch (const std::exception &error) {
        if (!caller || (test != Test::unknown_selector && test != Test::readonly_stamp &&
                        test != Test::readonly_row && test != Test::missing_page)) throw;
        fault = error.what();
        if (path != Path::literal) ++counts.faults;
    }
    const auto result = Registers::capture(state);
    _mm_setcsr(0x1f80);
    if (test == Test::guard) source_runtime_unregister_write_guard(bank, &fail);
    if (test == Test::observer) source_runtime_unregister_write_observer(bank, &fail);
    if (bitmap::Provider::current) throw std::runtime_error("bitmap scope leaked");
    return {result, bank.checkpoint(), serial.load(), cursor, handoff, fault};
}

void compare(Word seed, Path path, Test test = Test::regular) {
    const auto literal = run(seed, Path::literal, path != Path::direct, test);
    const auto actual = run(seed, path, path != Path::direct, test);
    if (literal.regs.same(actual.regs) && literal.stores == actual.stores && literal.bytes == actual.bytes &&
        literal.cursor == actual.cursor && literal.handoff == actual.handoff && literal.fault == actual.fault) return;
    std::cerr << "Mismatch seed=" << seed << " path=" << int(path) << " test=" << int(test) << std::hex
              << " flags=" << literal.regs.flags.bits() << "/" << actual.regs.flags.bits()
              << " mxcsr=" << literal.regs.mxcsr << "/" << actual.regs.mxcsr
              << " stores=" << literal.stores << "/" << actual.stores
              << " cursor=" << literal.cursor << "/" << actual.cursor
              << " handoff=" << literal.handoff << "/" << actual.handoff
              << " same bytes=" << (literal.bytes == actual.bytes) << '\n';
    for (unsigned i = 0; i < 8; ++i)
        if (literal.regs.gp[i] != actual.regs.gp[i])
            std::cerr << " gp[" << i << "]=" << literal.regs.gp[i] << "/" << actual.regs.gp[i] << '\n';
    for (unsigned i = 0; i < 32; ++i)
        if (literal.regs.xmm[i] != actual.regs.xmm[i])
            std::cerr << " xmm[" << i << "]=" << literal.regs.xmm[i] << "/" << actual.regs.xmm[i] << '\n';
    throw std::runtime_error("bitmap differential");
}
}

int main() {
    constexpr Word cases = 8192;
    for (Word seed = 0; seed < cases; ++seed) {
        if (force_reference) run(seed, Path::direct, false);
        else compare(seed, Path::direct);
        compare(seed, Path::caller);
        if (seed < 200) compare(seed, Path::verification);
    }
    for (unsigned test = 1; test <= unsigned(Test::unbound); ++test)
        for (Word seed = 0; seed < 16; ++seed) run(seed, Path::direct, false, Test(test));
    for (auto test : {Test::build_missing, Test::build_expired, Test::denied_receipt, Test::denied_publication,
                      Test::readonly_row, Test::readonly_stamp, Test::alias_ready, Test::no_policy,
                      Test::missing_page, Test::unknown_selector}) {
        for (Word seed = 0; seed < 16; ++seed) compare(seed, Path::caller, test);
    }
    if (!counts.pager || !counts.builds || !counts.requests || !counts.fallback || counts.faults != 64) return 1;
    std::cout << counts.checks << " direct bitmap checks, " << cases << " caller comparisons, "
              << counts.refusals << " unchanged refusals, " << counts.fallback << " retained queries, "
              << counts.requests << " original requests, " << counts.builds << " software builds and "
              << counts.pager << " pager boundaries, " << counts.faults << " fault comparisons\n";
}
