#include "physics/runtime/native_tu15_frame_simplex_kernel.hpp"
#include "native_tu15_swept_pair_cases.hpp"
#include "physics/runtime/native_tu15_simplex_owner_source.hpp"
#include "physics/runtime/native_tu15_pair_simplex_continuation.hpp"
#include "physics/runtime/native_tu15_contact_features_handoff_internal.hpp"
#include "physics/runtime/native_tu15_collision_pair_2f88d0.hpp"
#include "physics/runtime/native_tu15_polygon_support_frame.hpp"
#include <iostream>
#include <random>

namespace simplex_test {
using namespace halo2;
namespace solve = native_frame_simplex;
using solve::Word;
using solve::Services;
using solve::Activity;
using Support = NativeTu15SimplexSupportEntry;
using Next = NativeTu15SimplexSupportNext;
using Side = NativeTu15SimplexCandidateSide;
struct State : physics_world_runtime_detail::WorldState {
    using WorldState::WorldState;
    bool selected_observation_pcs = true;
};
using Snapshot = native_object_tick_detail::Registers<State>;
using Access = SourceRuntimeMemory::Access;
using Image = SourcePhysicsContactImage;
constexpr Word top = 0x600f0000, stack = top - 256, end = top + 768, local = top - 160;
constexpr Word cache = top + 20, matrix = top + 32, work = top + 240, bp = top - 28, axis = work + 0x120;
constexpr Word sphere = 0x11000040, polygon = 0x12000000, table_a = 0x4613a0, table_b = 0x4620d0;
constexpr unsigned bare_hull = 3;
enum class Path { source, retained, hardware, live };
enum class PairControl { normal, invalid_world, receipt, trace, guard, observer, serial, estimate_fault };
enum class Test {
    normal, replaced, guard, observer, record, serial, trace, changed, policy, service, no_cursor,
    foreign, missing, owner, anchor, bounds, image, float_stack, mmx, split, uncommitted, private_stack,
    alias, wrapped, unaligned, short_header, short_vertices, short_table, zero, overflow,
    unsupported, df, remapped_return, hook, other_pc, unauthenticated, nested, active_trace, feature_bounds,
    invalid_id, missing_mask, missing_best, at_limit, stalled, whole,
    cache_alias, short_cache, wrong_output, short_shape, wrong_wrapper, wrong_child,
    alias_sweep, missing_sign, short_xyz, misaligned_endpoint, zero_first, too_many, alias_child, parity,
    wrong_row, wrong_point
};

void require(bool ok, const char *message) { if (!ok) throw std::logic_error(message); }

namespace source {
using namespace physics_world_runtime_detail;
using ObservedWorldState = simplex_test::State;
struct Accesses {
    unsigned calls{}, reads{}, pops{}, score_reads{};
    bool operator==(const Accesses &) const = default;
};
static Accesses accesses;
auto record_read(const SourcePhysicsContactMemory &m, Word at, unsigned bytes) {
    if (at >= local - 80 && at < top) ++accesses.reads;
    if (at >= local + 0x28 && at < local + 0x4c) ++accesses.score_reads;
    return physics_step_detail::r(m, at, bytes);
}
auto record_vector(const SourcePhysicsContactMemory &m, Word at) {
    if (at >= local - 80 && at < top) ++accesses.reads;
    return physics_step_detail::v(m, at);
}
auto record_pop(ObservedWorldState &s) {
    ++accesses.pops;
    return s.pop();
}
__m128 oracle_mul_ps(__m128 x, __m128 y) {
    asm volatile("mulps %1,%0" : "+x"(x) : "x"(y) : "memory");
    return x;
}
__m128 oracle_add_ps(__m128 x, __m128 y) {
    asm volatile("addps %1,%0" : "+x"(x) : "x"(y) : "memory");
    return x;
}
__m128 oracle_sub_ps(__m128 x, __m128 y) {
    asm volatile("subps %1,%0" : "+x"(x) : "x"(y) : "memory");
    return x;
}
static bool handoff_native_contact_features(ObservedWorldState &s, Word target, Word pc) {
    ++accesses.calls;
    return physics_world_runtime_detail::handoff_native_contact_features(s, target, pc);
}
static void run_1f1d20(ObservedWorldState &);
#include "native_tu15_swept_pair_reference.hpp"
static void dispatch(ObservedWorldState &s, Word target, Word site, bool tail) {
    ++accesses.calls;
    if (swept_dispatch(s, target)) return;
    if (target == 0x2e8d20) return run_2e8d20(s);
    if (!tail && target == 0x1f6610 && site == 0x30b822) return run_1f1d20(s);
    throw std::runtime_error("unexpected dispatch");
}
#include "simplex_reference.inc"

void child(ObservedWorldState &s, Word target, Word pc) {
    if (pc == 0x30e96d || pc == 0x30e985) {
        if (handoff_native_contact_features(s, target, pc)) return;
    }
    if (target == 0x1f6610 && pc == 0x30f312 && native_polygon_support_detail::bridge(s)) {
        ++accesses.calls;
        return;
    }
    dispatch(s, target, pc - 0x3af0, false);
}
} // namespace source

struct Result {
    Snapshot machine;
    SourceRuntimeMemory::Checkpoint memory;
    std::vector<SourcePhysicsContactRecordStore> events;
    std::vector<std::array<Word,2>> effects;
    std::string error;
    Word cursor{};
    std::optional<Next> next;
    std::optional<bool> improved;
    Word threshold{};
    Activity activity{};
    std::uint64_t stores{};
    source::Accesses accesses;
    auto counts() const {
        const auto &a = activity;
        return std::array{a.attempts, a.completed, a.refusals, a.first_shape_calls, a.second_shape_calls,
                          a.swept_calls, a.soa_calls, a.box_calls, a.capsule_calls, a.polygon_calls, a.sphere_calls};
    }
};
struct Required {
    Services *services;
    static bool matches(const Services::RequiredOwner &fn, const void *owner) noexcept {
        const auto *self = fn.target<Required>();
        return self && self->services == owner;
    }
    void operator()(SourcePhysicsContactMemory &, const SourcePhysicsContactRuntimeCall &,
                    SourcePhysicsWorldRuntimeAbi &, const SourcePhysicsContactRecordObserver &) const {
        throw std::runtime_error("unexpected owner");
    }
};
struct Hook {
    Result &result;
    void operator()(State &, Word pc) { result.effects.push_back({pc, 0}); }
};

template<class Before>
void execute(State &s, Before before, bool init, Support stage, Result &result, std::optional<Side> candidate) {
    native_simplex_owner_retained_detail::Frame frame{s, source::child, before};
    if (candidate) result.improved = frame.candidate(*candidate);
    else if (init) frame.initialize();
    else result.next = frame.support(stage);
}

// Enter with 2F898F's real stack packet. Let the retained controller reach
// both optimized stages itself, consume its candidate and return a plane.
void separation(State &s) {
    namespace pair = native_collision_pair_2f88d0_detail;
    auto dispatch = [](State &actual, Word target, Word pc, bool tail) {
        require(target == 0x30e930 && pc == 0x2f898f && !tail, "wrong separation call");
        // A traced World would enter the translated body here. Stop at that
        // precise transfer so the prefix and stack can still be compared.
        require(native_simplex_source_owner_detail::bridge(actual, source::child), "ordinary simplex dispatch");
    };
    auto compound = [](State &) { throw std::logic_error("unexpected compound"); };
    pair::ClockSamples clocks;
    pair::Pair caller(s, s.services.instruction_cursor.position, (native_object_tick_detail::Trace<State> *)nullptr,
                      dispatch, compound, clocks);
    caller.load();
    require(caller.separation_query() && caller.gp[4] == top, "simplex did not return a separation");
    s.gp = caller.gp;
    s.flags = caller.flags;
}

Result run(Path path, bool init, Word seed, Test test, solve::Caller caller = solve::Caller::pair,
           unsigned swept = 0, swept_test::Fault fault = swept_test::Fault::none,
           Support stage = Support::second, std::optional<Side> candidate = {},
           PairControl control = PairControl::normal) {
    const bool collection = caller == solve::Caller::collection;
    const bool first_query = !init && (stage == Support::first || stage == Support::last_first);
    const Word matrix = collection ? local + 0xd0 : simplex_test::matrix;
    const Word work = collection ? local + 0x110 : simplex_test::work;
    const Word axis = work + 0x120;
    const Word cache = collection ? (test == Test::cache_alias ? local + 0x44 : 0x13000014u) :
                                    simplex_test::cache;
    _mm_setcsr(0x1f80);
    Result result{};
    SourceRuntimeMemory bank;
    std::mt19937 random(seed);
    const auto put = [&](Word at, Word value) { bank.write(at, std::as_bytes(std::span(&value, 1))); };
    const auto mount = [&](Word at, Word bytes) {
        bank.mount(at, std::vector<std::byte>(bytes), Access::ReadWrite, "simplex");
    };
    if (test == Test::private_stack) {
        auto data = std::make_shared<std::array<std::byte,end-stack>>();
        SourceRuntimeMemoryBacking::WriteGuard guard = [](Word, std::size_t) {};
        bank.mount(stack, std::make_shared<SourceRuntimeMemoryBacking>(data, *data, guard), Access::ReadWrite, "stack");
    } else if (test == Test::split) {
        mount(stack, 100);
        mount(stack + 100, end - stack - 100);
    } else mount(stack, end - stack);
    auto number = [&]() -> Word {
        if (seed % 5 == 0) return random();
        if (seed % 5 == 1) {
            constexpr Word special[]{0u, 0x80000000u, 0x7f801234u, 0xffc01234u, 1u,
                                     0x80000001u, 0x3f800000u, 0x7f800000u, 0xff800000u};
            return special[random() % std::size(special)];
        }
        if (seed % 5 == 2) return 0;
        return std::bit_cast<Word>(float(int(random() % 4001) - 2000) / 43.0f);
    };
    const Word first = test == Test::alias_sweep ? work + 0x20 : sphere;
    if (test != Test::alias_sweep) mount(first, collection && test != Test::short_shape ? 0x34 : 4);
    put(first, table_a);
    mount(table_a, 64); put(table_a + 0x34, collection && test != Test::wrong_wrapper ? 0x2e5e20 : 0x2e8d40);
    mount(table_b, test == Test::short_table ? 0x30 : 64);
    if (test != Test::short_table) {
        put(table_b + 0x30, test == Test::unsupported ? 0x777777 : 0x1f6610);
        put(table_b + 0x34, test == Test::unsupported ? 0x777777 : 0x1f6690);
    }
    if (test != Test::missing_mask) {
        mount(0x461960, 16);
        for (unsigned i = 0; i < 4; ++i) put(0x461960 + i*4, seed % 11 ? 0x80000000u : random());
    }
    if (test != Test::missing_best) {
        mount(0x44aac8, 4);
        put(0x44aac8, seed % 13 ? 0xff7fffff : random());
    }
    const Word second = test == Test::alias ? work + 0x40 : test == Test::wrapped ? 0xfffffff0u :
                        polygon + (test == Test::unaligned);
    const Word count = test == Test::normal ? 1 + seed % 17 : 4;
    const Word pick = test == Test::invalid_id ? count : test == Test::short_vertices ? 3u : seed % count;
    if (test == Test::uncommitted) bank.reserve(polygon, 4096, 4096, "sparse");
    else {
        if (test == Test::wrapped) {
            mount(second, 16);
            mount(0, 80);
        } else if (test != Test::alias)
            mount(second, test == Test::short_header ? 12u :
                          test == Test::short_vertices ? 48u : 32u + 16u * count);
        put(second, table_b);
        if (test != Test::short_header)
            put(second + 20, test == Test::zero ? 0u : test == Test::overflow ? 0x50000000u : count);
        if (test != Test::short_header && test != Test::short_vertices)
            for (Word i = 0; i < count; ++i)
                for (Word j = 0; j < 4; ++j)
                    put(second + 32 + i*16 + j*4, j < 3 || seed % 4 ? number() : 0x3f000000 + i);
    }
    for (Word i = 0; i < 16; ++i) put(matrix + 4*i, number());
    for (Word i = 0; i < 4; ++i) put(axis + 4*i, number());
    if (collection && first_query) {
        mount(cache, 12);
        put(cache + 8, 0xffff0101u);
    } else if (collection) {
        constexpr Word child_table = 0x467000, positions = 0x11200000;
        constexpr Word children[]{0x3079c0,0x3067d0,0x3070f0};
        constexpr Word sizes[]{0x0101,0x0102,0x0201,0x0301,0x0202,0x0103};
        const Word method = children[seed % 3], sizes_word = sizes[(seed / 3) % std::size(sizes)];
        const Word child = test == Test::alias_child ? local + 0x30 : 0x11100000;
        const Word n = sizes_word & 255, m = sizes_word >> 8;
        if (test != Test::cache_alias) mount(cache, test == Test::short_cache ? 8 : 12);
        if (test != Test::alias_child) mount(child, 0x34);
        mount(child_table, 64);
        put(child, child_table);
        put(child_table + 0x34, test == Test::wrong_child ? 0x777777 : method);
        if (test != Test::short_shape) {
            put(first + 0x30, child);
            for (Word i = 0; i < 4; ++i) put(first + 16 + i * 4, number());
        }
        if (method == 0x3079c0) {
            put(child + 0x30, positions);
            const Word length = test == Test::short_xyz ? 24 : 192;
            mount(positions, length);
            for (Word i = 0; i < length; i += 4) put(positions + i, number());
        } else {
            for (Word i = 0; i < 8; ++i) put(child + 16 + i * 4, number());
            if (method == 0x3067d0 && test != Test::missing_sign) {
                mount(0x41d2f0, 128);
                for (Word i = 0; i < 128; i += 4) put(0x41d2f0 + i, number());
            }
        }
        std::array<std::uint16_t,4> ids{};
        for (Word i = 0; i < n; ++i) {
            ids[i] = method == 0x3079c0 ? random() % 16 : method == 0x3067d0 ? random() % 8 :
                     test == Test::misaligned_endpoint ? 1 : (random() % 2) * 16;
        }
        for (Word i = 0; i < m; ++i) ids[n + i] = i ? (pick + i) % count : pick;
        bank.write(cache, std::as_bytes(std::span(ids)));
        if (test != Test::short_cache)
            put(cache + 8, test == Test::at_limit ? 0x01010101u :
                           test == Test::too_many ? 0xffff0303u :
                           test == Test::zero_first ? 0xffff0100u : 0xffff0000u | sizes_word);
    } else {
        put(cache, pick << 16);
        put(cache + 4, ~0u);
        put(cache + 8, test == Test::at_limit ? 0x01010101u : 0xff010101u);
    }
    put(work + 4, test == Test::at_limit ? 1 : 1 + seed % 3);
    put(work + 16, test == Test::stalled ? ~0u : 0);
    put(bp + 4, test == Test::remapped_return ? 0x127184 : collection ? 0x2f876a : 0x2f8994);
    put(bp + 8, first); put(bp + 12, second); put(bp + 16, matrix);
    put(bp + 20, cache); put(bp + 24, collection && test != Test::wrong_output ? local + 0xc0 : top + 0xe0);
    if (swept || first_query) {
        swept_test::prepare(bank, seed, number, fault, local - 80);
        const Word id = seed % 3 == 0 ? seed % (4 * (1 + seed / 3 % 8)) :
                        seed % 3 == 1 ? (seed % 2) * 16 : seed % 8;
        if (swept == bare_hull) {
            require(seed % 3 == 0 && !collection, "expected bare hull and sphere");
            put(bp + 8, swept_test::child);
            put(bp + 12, first);
            put(cache, id);
            put(cache + 8, 0x01ff0101u);
        } else {
            put(bp + 8, first_query || swept == 2 ? swept_test::shape : first);
            put(bp + 12, first_query ? second : swept == 2 ? first : swept_test::shape);
            put(cache, swept == 2 ? id : id << 16);
            if (swept == 2) put(cache + 8, 0x01ff0101u);
        }
        if (first_query) {
            put(work, test == Test::at_limit ? 1 : 1 + seed % 3);
            put(work + 16, test == Test::stalled ? 1 : 0);
            put(local + 0x4c, test == Test::parity ? ~0u : 0);
            if (test == Test::at_limit) put(cache + 8, 0x01010101u);
        }
    }
    SourcePhysicsContactRecordObserver observer;
    if (test == Test::record) observer = [&](const auto &event) { result.events.push_back(event); };
    Services services;
    if (test == Test::whole) {
        mount(0x30f70c, 4); put(0x30f70c, 0x03020100);
        mount(0x30f6e0, 4); put(0x30f6e0, 0x30f253);
        mount(0x41d658, 4); put(0x41d658, 0x34000000);
        put(0x44aac8, 0xff7fffff);
        for (Word i = 0; i < 4; ++i) {
            put(0x461960 + 4*i, 0x80000000);
            for (Word j = 0; j < 4; ++j) {
                put(matrix + i*16 + j*4, i == j ? 0x3f800000 : 0);
                put(second + 32 + i*16 + j*4, j == 3 ? 0x3f000000 + i : 0x40000000 + seed*128 + j);
            }
        }
        put(work + 16, 0);
        if (swept == bare_hull) {
            const Word groups = 1 + seed / 3 % 8;
            for (Word n = 0; n < 12 * groups; ++n)
                put(swept_test::points + n * 4, 0x40000000u + seed * 128 + n / 4 % 3);
            put(top + 0x80, swept_test::child);
            put(top + 0x90, sphere);
        } else {
            put(top + 0x80, sphere); put(top + 0x90, second);
        }
        services.reciprocal_sqrt = [&](Word input) {
            result.effects.push_back({result.cursor,input});
            if (control == PairControl::estimate_fault) throw std::runtime_error("interrupted simplex estimate");
            return std::bit_cast<Word>(_mm_cvtss_f32(_mm_rsqrt_ss(_mm_set_ss(std::bit_cast<float>(input)))));
        };
    }
    bool trace = test == Test::trace || control == PairControl::trace;
    const std::array sites{test == Test::service ? 0x30e96du : 0x38846eu, 0x21f590u, 0x33b595u};
    services.instruction = [&](Word pc) { result.cursor = pc; };
    services.instruction_cursor = {test == Test::no_cursor ? nullptr : &result.cursor, &trace, nullptr, sites,
                                    std::this_thread::get_id(), &services.instruction.target_type(), true, true};
    if (test != Test::missing) services.required_owner = Required{&services};
    services.required_owner_policy = {&services.required_owner.target_type(), std::this_thread::get_id(),
                                       &services, Required::matches};
    if (test == Test::foreign) services.required_owner_policy.executor = {};
    if (test == Test::policy) services.required_owner_policy.owner = nullptr;
    State s(bank, observer, services, test == Test::image ? Image::MapPack11 : Image::TitleUpdate15);
    s.selected_observation_pcs = test != Test::other_pc;
    SourcePhysicsWorldRuntimeAbi abi{};
    for (auto &reg : abi.gp) reg = random();
    if (init) { abi.gp[4] = bp + 4; abi.gp[1] = work; }
    else { abi.gp[4] = local; abi.gp[3] = axis; abi.gp[5] = bp; abi.gp[6] = work; abi.gp[7] = work + 4; }
    if (stage == Support::transform_second) {
        const Word rows = 1 + seed % 3;
        abi.gp[1] = rows + (test == Test::wrong_row);
        abi.gp[2] = work + 0xe0 + rows * 16 + (test == Test::wrong_point ? 16 : 0);
        for (Word i = 0; i < 4; ++i) put(abi.gp[2] + i * 4, number());
    }
    if (candidate) {
        const bool other = *candidate == Side::second;
        const Word points = work + (other ? 0xe0 : 0x20), direction = other ? local + 0x70 : axis;
        const Word rows = test == Test::zero ? 0 : test == Test::too_many ? 4 : 1 + seed % 3;
        put(work + (other ? 4 : 0), rows);
        put(local + 0x10, number());
        for (Word i = 0; i < 4; ++i) put(direction + i * 4, number());
        for (Word i = 0; i < 16; ++i) put(points + i * 4, number());
        if (seed % 5 == 3 && rows && rows <= 3) {
            const Word rejected = (seed / 5) % 4;
            put(local + 0x10, std::bit_cast<Word>(rejected == 1 ? 17.f : 1.f));
            for (Word i = 0; i < 4; ++i) {
                put(direction + i * 4, i ? 0 : 0x3f800000);
                const bool reject = (rejected == 2 && i == 2) || (rejected == 3 && i == 1);
                const float x = i == rows ? 4.f : reject ? 8.f : float(i);
                for (Word j = 0; j < 4; ++j) put(points + i * 16 + j * 4, j ? 0 : std::bit_cast<Word>(x));
            }
        }
        if (test == Test::wrong_point) abi.gp[other ? 7 : 3] += 16;
        result.threshold = solve::load<Word>(bank.view(local + 0x10, 4));
    }
    if (test == Test::whole) { abi.gp[4] = top; abi.gp[6] = top + 0x80; abi.gp[7] = top + 0x90; }
    abi.eflags = (test == Test::df ? 0x602 : 0x202) | (random() & 0x8d5);
    abi.fs_base = random();
    abi.x87_status = std::uint16_t(seed & 63);
    if (test == Test::float_stack) { abi.x87[0] = -1.5L; abi.x87_depth = 1; }
    if (test == Test::mmx) abi.active_mmx.emplace();
    s.load(abi);
    for (auto &x : s.xmm) x = _mm_castsi128_ps(_mm_set1_epi32(int(random())));
    if (test == Test::changed) services.instruction = [&](Word pc) { result.cursor = pc; };
    _mm_setcsr(0x1f80u | ((seed % 4) << 13) | (seed & 4 ? 0x40 : 0) | (seed & 8 ? 0x8000 : 0) | (seed & 63));
    auto watch = [&](Word address, std::size_t bytes) {
        result.effects.push_back({address, Word(bytes)});
        if (result.effects.size() == 1 + seed) throw std::runtime_error("interrupted simplex write");
    };
    const bool guard_write = test == Test::guard || control == PairControl::guard;
    if (guard_write) source_runtime_register_write_guard(bank, &watch, watch);
    const bool observer_write = test == Test::observer || control == PairControl::observer;
    if (observer_write) source_runtime_register_write_observer(bank, &watch, watch);
    SourceRuntimeWriteSerial serial(bank, SourceRuntimeWriteSerial::Visibility::CallBoundary);
    std::optional<SourceRuntimeWriteSerial> watched;
    if (test == Test::serial || control == PairControl::serial) watched.emplace(bank);
    solve::Owner owner{bank, serial, &test, result.cursor, test == Test::bounds ? local : stack, end,
        [](const void *owner, Word, std::size_t) noexcept { return *static_cast<const Test *>(owner) != Test::anchor; }};
    if (control == PairControl::receipt) {
        owner.unwatched = [](const void *, Word address, std::size_t bytes) noexcept {
            return address > top + 0x10 || top + 0x10 - address >= bytes;
        };
    }
    Services other;
    bool tracing = test == Test::active_trace;
    NativeTu15ContactFeaturesHandoffPolicy policy{
        test == Test::feature_bounds ? local : stack, end, true, &tracing, nullptr,
        [&](Word pc) { result.cursor = pc; }, test == Test::unauthenticated ? nullptr : &result.cursor};
    solve::Features binding(bank, policy, &result.activity);
    std::optional<solve::Features> shadow;
    if (test == Test::nested) {
        policy.final_cursor = nullptr;
        policy.instruction = [&](Word pc) { result.effects.push_back({pc, 0}); };
        shadow.emplace(bank, policy, &result.activity);
    }
    source::accesses = {};
    try {
        std::optional<solve::Scope> scope;
        if (path == Path::live)
            scope.emplace(owner, test == Test::owner ? other : services, binding, result.activity, caller,
                solve::PairOwner{control == PairControl::invalid_world ? &other : &services,
                    [](const void *ctx, const solve::Owner &, const Services &live) noexcept {
                        return ctx == &live && Required::matches(live.required_owner, ctx);
                    },
                    [](solve::State &parent) { solve::resume_pair<State>(parent, source::child); }});
        if (test == Test::replaced) {
            std::vector<std::byte> bytes(96);
            bank.read(second, bytes);
            std::fill(bytes.begin() + 32, bytes.end(), std::byte{0x5a});
            bank.release(second);
            bank.mount(second, std::move(bytes), Access::ReadWrite, "new polygon");
        }
        if (test == Test::whole) separation(s);
        else if (path == Path::hardware) {
            result.improved = native_simplex_candidate_detail::run_private_stage(s, *candidate);
        } else if (path == Path::source) {
            if (candidate) {
                result.improved = *candidate == Side::second ? source::second_candidate(s) :
                                  *candidate == Side::first_early ? source::first_candidate(s) : source::last_candidate(s);
            } else if (init) source::run_30ae40(s);
            else if (stage == Support::first) result.next = source::first_support(s);
            else if (stage == Support::last_first) result.next = source::last_support(s);
            else if (stage == Support::transform_second) result.next = source::transform(s);
            else result.next = source::support(s);
        } else if (test == Test::hook) execute(s, Hook{result}, init, stage, result, candidate);
        else execute(s, native_simplex_source_owner_detail::NoInstructionHook{}, init, stage, result, candidate);
    } catch (const native_mopp_ray_caller_detail::AlignedLoadFault &fault) {
        require(test == Test::unaligned, "unexpected aligned load fault");
        result.error = std::to_string(fault.instruction) + "/" + std::to_string(fault.address) +
                       "/" + std::to_string(fault.execution_eflags) + "/" + std::to_string(fault.saved_eflags);
    } catch (const std::exception &error) {
        if (fault == swept_test::Fault::none &&
            (test == Test::normal || test == Test::replaced ||
             (test == Test::whole && control == PairControl::normal))) throw;
        result.error = error.what();
    }
    require(!solve::Provider::current, "leaked simplex provider");
    if (guard_write) source_runtime_unregister_write_guard(bank, &watch);
    if (observer_write) source_runtime_unregister_write_observer(bank, &watch);
    result.machine = Snapshot::capture(s);
    result.stores = serial.load();
    result.memory = bank.checkpoint();
    result.accesses = source::accesses;
    return result;
}

void equal(const Result &expected, const Result &actual, bool init, Word seed, Test test) {
    if (expected.machine.same(actual.machine) && expected.memory == actual.memory &&
        expected.cursor == actual.cursor && expected.events == actual.events && expected.error == actual.error &&
        expected.effects == actual.effects && expected.stores == actual.stores &&
        expected.counts() == actual.counts() && expected.next == actual.next &&
        expected.improved == actual.improved) return;
    std::cerr << "init=" << init << " id=" << seed << " test=" << unsigned(test)
              << " writes=" << actual.stores << '/' << expected.stores
              << " bank=" << (actual.memory == expected.memory) << " state=" << actual.machine.same(expected.machine)
              << " pc=" << std::hex << actual.cursor << '/' << expected.cursor
              << " gp=" << (actual.machine.gp == expected.machine.gp)
              << " xmm=" << (actual.machine.xmm == expected.machine.xmm)
              << " flags=" << actual.machine.flags.bits() << '/' << expected.machine.flags.bits()
              << " mxcsr=" << actual.machine.mxcsr << '/' << expected.machine.mxcsr
              << " errors=" << actual.error << '/' << expected.error << '\n';
    throw std::logic_error("simplex state mismatch");
}
} // namespace simplex_test

int main(int argc, char **argv) {
    using namespace simplex_test;
    const bool reference = argc == 2 && std::string(argv[1]) == "reference";
    setenv("HALO2_NATIVE_FRAME_TICK_STATS", "1", 1);
    if (reference) setenv("HALO2_REFERENCE_FRAME_SIMPLEX", "1", 1);
    unsigned accepted{}, refused{}, calls{}, reads{}, faults{}, score_reads{}, denormal_differences{};
    const auto stages = [&](solve::Caller caller) {
        auto &counts = *solve::totals(caller);
        for (const auto side : {Side::first_early, Side::second, Side::first_late}) {
            std::array<bool, 4> observed{};
            const auto candidate = [&](Word seed, Test test) {
                const auto attempt = [&](Path path) {
                    return run(path, false, seed, test, caller, 0, swept_test::Fault::none, Support::second, side);
                };
                const auto retained = attempt(Path::retained);
                const auto before = counts.candidates, scores = counts.scores;
                const auto live = attempt(Path::live);
                const bool ordinary = test == Test::normal;
                require(counts.candidates - before == unsigned(ordinary && !reference), "candidate route");
                if (!ordinary || reference) equal(retained, live, false, seed, test);
                if (!ordinary) {
                    ++refused;
                    if (!live.error.empty()) ++faults;
                    return;
                }
                const auto source = attempt(Path::source);
                equal(source, retained, false, seed, test);
                // FCOMPS consumes its real single-precision memory operand.
                // The retained source converts it before the comparison and
                // can additionally set DE on an unordered result. Compare
                // the native route to the XBE-qualified x87 path in full.
                const auto physical = attempt(Path::hardware);
                if (!reference) equal(physical, live, false, seed, test);
                if (source.machine.gp[0] == physical.machine.gp[0]) equal(source, physical, false, seed, test);
                else {
                    const auto lhs = source.machine.gp[0], rhs = physical.machine.gp[0];
                    const auto magnitude = source.threshold & 0x7fffffff;
                    require((lhs ^ rhs) == 2 && (lhs & 2) && magnitude && magnitude < 0x00800000,
                            "unexpected x87 candidate exception");
                    auto modeled = physical;
                    modeled.machine.gp[0] |= 2;
                    modeled.machine.fp.status |= 2;
                    equal(source, modeled, false, seed, test);
                    ++denormal_differences;
                }
                const Word checks = source.accesses.score_reads / 2;
                require(checks >= 1 && checks <= 3, "missing score reads");
                observed[*source.improved ? 0 : checks] = true;
                if (!reference) {
                    require(counts.scores - scores == checks, "score publications");
                    ++accepted;
                    score_reads += source.accesses.score_reads;
                }
            };
            for (Word i = 0; i < 384; ++i) candidate(i, Test::normal);
            for (auto test : {Test::guard,Test::observer,Test::record,Test::hook,Test::trace,Test::mmx,
                              Test::float_stack,Test::owner,Test::anchor,Test::service,Test::split,Test::df,
                              Test::zero,Test::too_many,Test::wrong_point,Test::private_stack,Test::serial})
                for (Word i = 0; i < 5; ++i) candidate(i, test);
            require(std::ranges::all_of(observed, [](bool v){ return v; }), "missing candidate comparison");
        }
        const auto compare = [&](bool init, Word seed, Test test, unsigned swept = 0,
                                 swept_test::Fault fault = swept_test::Fault::none,
                                 Support stage = Support::second) {
            const bool ordinary = (test == Test::normal || test == Test::replaced) &&
                                  fault == swept_test::Fault::none;
            const bool blocked = test == Test::at_limit || test == Test::stalled || test == Test::parity;
            const auto retained = run(Path::retained, init, seed, test, caller, swept, fault, stage);
            const auto completed = [&] {
                return counts.initialized + counts.supports + counts.first + counts.last_first + counts.transformed;
            };
            const auto before = completed(), skips = counts.blocked;
            const auto hull_init = counts.hull_initialized, hull_first = counts.hull_first,
                       hull_last = counts.hull_last_first;
            const auto actual = run(Path::live, init, seed, test, caller, swept, fault, stage);
            equal(retained, actual, init, seed, test);
            const bool use = ordinary && !reference;
            const bool bare = use && caller == solve::Caller::pair && swept == bare_hull;
            require(counts.hull_initialized - hull_init == unsigned(bare && init) &&
                    counts.hull_first - hull_first == unsigned(bare && !init && stage == Support::first) &&
                    counts.hull_last_first - hull_last == unsigned(bare && !init && stage == Support::last_first),
                    "wrong bare hull stage count");
            if (completed() - before != unsigned(use) || counts.blocked - skips != unsigned(blocked && !reference)) {
                std::cerr << "init=" << init << " seed=" << seed << " test=" << unsigned(test)
                          << " policy=" << counts.policy << " layout=" << counts.layout
                          << " data=" << counts.data << " writes=" << counts.writes << '\n';
                throw std::logic_error("unexpected simplex route");
            }
            if (ordinary || blocked) {
                const auto source = run(Path::source, init, seed, test, caller, swept, fault, stage);
                equal(source, actual, init, seed, test);
                const bool no_call = blocked || stage == Support::transform_second;
                const bool two_calls = init || (swept != bare_hull && (swept || stage != Support::second));
                require(source.accesses.calls == (no_call ? 0u : two_calls ? 2u : 1u) &&
                        source.accesses.calls == retained.accesses.calls,
                        "original support or feature call missing");
                if (use) {
                    ++accepted;
                    calls += source.accesses.calls;
                    reads += source.accesses.reads + source.accesses.pops;
                }
            } else {
                ++refused;
                if (!actual.error.empty()) ++faults;
            }
            require(actual.accesses == (use ? source::Accesses{} : retained.accesses), "wrong child traffic");
        };
        for (Word i = 0; i < 384; ++i)
            compare(false, i, Test::normal, 0, swept_test::Fault::none, Support::transform_second);
        for (auto test : {Test::guard,Test::observer,Test::trace,Test::wrong_row,Test::wrong_point,
                          Test::record,Test::hook,Test::anchor,Test::split})
            for (Word i = 0; i < 4; ++i)
                compare(false, i, test, 0, swept_test::Fault::none, Support::transform_second);
        for (auto stage : {Support::first, Support::last_first}) {
            using F = swept_test::Fault;
            const auto first = [&](Word seed, Test test, F fault = F::none) {
                compare(false, seed, test, caller == solve::Caller::pair ? 2 : 0, fault, stage);
            };
            for (Word i = 0; i < 384; ++i) first(i, Test::normal);
            if (caller == solve::Caller::pair) {
                for (Word i = 0; i < 384; ++i)
                    compare(false, 3 * i, Test::normal, bare_hull, F::none, stage);
                for (auto test : {Test::guard, Test::observer, Test::anchor, Test::trace, Test::hook,
                                  Test::record, Test::stalled, Test::at_limit})
                    compare(false, 3, test, bare_hull, F::none, stage);
                for (auto fault : {F::branch, F::child_data, F::child_owner, F::zero, F::alias})
                    compare(false, 3, Test::normal, bare_hull, fault, stage);
            }
            for (auto test : {Test::guard,Test::observer,Test::anchor,Test::trace,Test::hook,Test::record})
                for (Word i = 0; i < 16; ++i) first(i, test);
            for (auto fault : {F::branch,F::child_data,F::child_owner,F::zero,F::alias,F::threshold})
                first(3, Test::normal, fault);
            first(3, Test::stalled);
            first(3, Test::at_limit);
            if (stage == Support::last_first) first(3, Test::parity);
        }
        for (bool init : {true,false}) {
            for (Word seed = 0; seed < 1024; ++seed) compare(init, seed, Test::normal);
            for (Word seed = 0; seed < 16; ++seed) compare(init, seed, Test::replaced);
            for (auto test : {Test::guard,Test::observer})
                for (Word i = 0; i < 24; ++i) compare(init, i, test);
            for (unsigned i = unsigned(Test::record); i <= unsigned(Test::other_pc); ++i)
                compare(init, 2, Test(i));
            if (init) for (auto test : {Test::unauthenticated,Test::nested,Test::active_trace,
                                        Test::feature_bounds,Test::invalid_id}) compare(init, 3, test);
            else for (auto test : {Test::missing_mask,Test::missing_best,Test::at_limit,Test::stalled})
                compare(init, 3, test);
            if (caller == solve::Caller::collection) {
                for (auto test : {Test::cache_alias,Test::short_cache,Test::wrong_output}) compare(init, 2, test);
                if (init) {
                    for (auto test : {Test::short_shape,Test::wrong_wrapper,Test::wrong_child,Test::alias_sweep,
                                      Test::short_xyz,Test::zero_first,Test::too_many,Test::alias_child})
                        compare(true, 3, test);
                    compare(true, 4, Test::missing_sign);
                    compare(true, 5, Test::misaligned_endpoint);
                }
            } else {
                for (Word i = 0; i < 384; ++i) {
                    compare(init, i, Test::normal, 1);
                    if (init) compare(true, i, Test::normal, 2);
                    if (init) compare(true, 3 * i, Test::normal, bare_hull);
                }
                if (init) {
                    for (auto test : {Test::guard, Test::observer, Test::anchor, Test::trace, Test::record})
                        compare(true, 3, test, bare_hull);
                    compare(true, 3, Test::normal, bare_hull, swept_test::Fault::child_data);
                }
                for (auto test : {Test::observer,Test::guard,Test::record,Test::anchor,Test::policy})
                    for (Word i = 0; i < 24; ++i) compare(init, i, test, 1);
                using F = swept_test::Fault;
                if (init) compare(true, 2, Test::normal, 1, F::sign);
                else {
                    compare(false, 1, Test::at_limit, 2);
                    for (auto fault : {F::branch,F::child_data,F::child_owner,F::zero,F::alias,F::threshold})
                        compare(false, 3, Test::normal, 1, fault);
                }
            }
        }
    };
    stages(solve::Caller::pair);
    stages(solve::Caller::collection);
    auto &counts = *solve::totals();
    for (Word seed = 0; seed < 64; ++seed) {
        const auto &transfer = *solve::pair_stats();
        const auto calls_before = transfer.calls, stores_before = transfer.stores;
        const auto retained = run(Path::retained, true, seed, Test::whole);
        const auto features = counts.initialized, supports = counts.supports;
        const auto live = run(Path::live, true, seed, Test::whole);
        equal(retained, live, true, seed, Test::whole);
        const auto direct = unsigned(!reference && !std::getenv("HALO2_REFERENCE_FRAME_PAIR_SIMPLEX"));
        require(transfer.calls == calls_before + direct && transfer.stores == stores_before + 8 * direct,
                "wrong number of direct pair entries or stack writes");
        require(retained.effects.size() == 1 && retained.effects[0][0] == 0x30f612,
                "finalization estimate missed");
        require(counts.initialized - features == unsigned(!reference) &&
                counts.supports - supports == unsigned(!reference) && retained.accesses.calls == 3 &&
                live.accesses.calls == (reference ? 3 : 0), "missing composed simplex route");
    }
    for (Word seed = 0; seed < 64 * 3; seed += 3) {
        const auto &transfer = *solve::pair_stats();
        const auto entries = transfer.calls, stores = transfer.stores;
        const auto original = run(Path::retained, true, seed, Test::whole, solve::Caller::pair, bare_hull);
        const auto initialized = counts.initialized, first = counts.first + counts.last_first;
        const auto hull_init = counts.hull_initialized, hull_support = counts.hull_first + counts.hull_last_first;
        const auto actual = run(Path::live, true, seed, Test::whole, solve::Caller::pair, bare_hull);
        equal(original, actual, true, seed, Test::whole);
        const auto direct = unsigned(!reference && !std::getenv("HALO2_REFERENCE_FRAME_PAIR_SIMPLEX"));
        require(transfer.calls == entries + direct && transfer.stores == stores + 8 * direct &&
                counts.initialized == initialized + unsigned(!reference) &&
                counts.first + counts.last_first == first + unsigned(!reference) &&
                counts.hull_initialized == hull_init + unsigned(!reference) &&
                counts.hull_first + counts.hull_last_first == hull_support + unsigned(!reference) &&
                original.accesses.calls == 3 && actual.accesses.calls == (reference ? 3 : 0) &&
                original.effects.size() == 1 && original.effects[0][0] == 0x30f612,
                "hull and sphere did not complete a direct separation");
    }
    unsigned whole_controls{};
    for (const auto control : {PairControl::invalid_world, PairControl::receipt, PairControl::trace,
                               PairControl::guard, PairControl::observer, PairControl::serial,
                               PairControl::estimate_fault}) {
        for (Word seed = 0; seed < 16; ++seed) {
            auto run_whole = [&](Path path) {
                return run(path, true, seed, Test::whole, solve::Caller::pair, 0,
                           swept_test::Fault::none, Support::second, {}, control);
            };
            const auto &stats = *solve::pair_stats();
            const auto entries = stats.calls, stores = stats.stores, interrupted = stats.faults;
            const auto retained = run_whole(Path::retained);
            const auto live = run_whole(Path::live);
            equal(retained, live, true, seed, Test::whole);
            const bool write_fault = control == PairControl::guard || control == PairControl::observer;
            const bool estimate_fault = control == PairControl::estimate_fault;
            const bool entered = estimate_fault && !reference && !std::getenv("HALO2_REFERENCE_FRAME_PAIR_SIMPLEX");
            require(stats.calls == entries && stats.faults == interrupted + entered &&
                    stats.stores == stores + 8 * entered, "pair control entry or cleanup mismatch");
            const auto expected = write_fault ? "interrupted simplex write" :
                                  estimate_fault ? "interrupted simplex estimate" :
                                  control == PairControl::trace ? "ordinary simplex dispatch" : "";
            if (control == PairControl::trace)
                require(live.stores == 8 && live.effects.empty(), "trace passed the solver entry");
            if (live.error != expected) {
                std::cerr << "control=" << unsigned(control) << " seed=" << seed << " calls=" << live.effects.size()
                          << " writes=" << live.stores << " expected=" << expected << " error=" << live.error << '\n';
                throw std::logic_error("wrong whole-pair fault");
            }
            ++whole_controls;
        }
    }
    std::cout << "TU1.5 simplex whole=128 controls=" << whole_controls
              << " accepted=" << accepted << " fallback=" << refused << " faults=" << faults
              << " virtual calls removed=" << calls << " stack reads removed=" << reads
              << " candidate score reloads removed=" << score_reads
              << " retained denormal differences=" << denormal_differences << '\n';
}
