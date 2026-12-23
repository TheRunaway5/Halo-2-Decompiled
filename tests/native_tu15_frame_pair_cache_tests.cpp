#include "physics/runtime/native_tu15_frame_pair_cache_kernel.hpp"
#include "physics/runtime/native_tu15_frame_collection_entry.hpp"
#include "physics/runtime/native_tu15_frame_mopp_ray_entry.hpp"
#include "physics/runtime/native_tu15_mopp_ray_collector.hpp"
#include "native_tu15_swept_pair_cases.hpp"
#include "physics/runtime/native_tu15_collision_pair_2f88d0.hpp"
#include "physics/runtime/native_tu15_object_collision_pairs.hpp"
#include "physics/runtime/native_tu15_polygon_support_frame.hpp"
#include "physics/runtime/native_tu15_update_motion.hpp"
#include <iostream>
#include <random>

namespace pair_test {
using namespace halo2;
namespace seed = native_frame_pair_cache;
namespace pair = native_collision_pair_2f88d0_detail;
using seed::State;
using seed::Word;
using seed::Services;
using Snapshot = native_object_tick_detail::Registers<State>;
using Access = SourceRuntimeMemory::Access;
using Image = SourcePhysicsContactImage;
constexpr Word top = 0x600f0000, stack = top - 0x100, frame_end = top + 0x300;
constexpr Word arena = 0x11000000, sphere = arena + 0x40, polygon = 0x12000000;
constexpr Word table_a = 0x4613a0, table_b = 0x4620d0;
enum class Test {
    normal, replaced, individual_slots, guard, observed, record, serial, trace, changed, policy, service, no_cursor,
    foreign, missing, owner, anchor, bounds, image, float_stack, mmx, split, uncommitted, private_stack,
    shape_alias, vertex_alias, wrapped, unaligned, short_header, short_vertices,
    short_table, missing_mask, missing_best, zero, negative, overflow, unsupported,
    transform_alias, transform_hole, transform_end, transform_observer, transform_guard
};

void require(bool ok, const char *message) { if (!ok) throw std::logic_error(message); }

enum class Slice { cache, relative, normal, type, collection, contact };

namespace source {
using namespace physics_world_runtime_detail;
using ObservedWorldState = WorldState;
struct Accesses {
    unsigned cache{}, virtuals{}, pops{}, scalar{}, vectors{}, transforms{};
    bool operator==(const Accesses &) const = default;
};
static Accesses accesses;
static bool during_seed;
void note(Word address, unsigned &count) {
    if (during_seed && address >= top - 0xf0 && address < top) ++count;
}
auto record_read(const SourcePhysicsContactMemory &m, Word at, unsigned bytes) {
    note(at, accesses.scalar);
    return physics_step_detail::r(m, at, bytes);
}
auto record_vector(const SourcePhysicsContactMemory &m, Word at) {
    note(at, accesses.vectors);
    return physics_step_detail::v(m, at);
}
auto record_pop(State &s) {
    note(s.gp[4], accesses.pops);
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
static void run_309150(State &) { throw std::logic_error("unexpected triangle route"); }
static void run_253ee0(State &);
static void run_303800(State &);
static void run_2e4360(State &);
static void run_1f1d20(State &);
#include "native_tu15_swept_pair_reference.hpp"
void collection_child(State &, Word, Word);
void query_callback(State &, Word);
void query_obb(State &, Word, Word);
void mopp_dispatch(State &, Word, Word, bool);
void listener_dispatch(State &, Word, Word);
void dispatch(State &s, Word target, Word site, bool tail) {
    if (site == 0x3159c0 || site == 0x3159dc) return listener_dispatch(s, target, site);
    if (site == 0x2f4a56 || site == 0x2f4adc || site == 0x2f4af4) return collection_child(s, target, site);
    if (site == 0x1f262e) return query_obb(s, target, site);
    if (during_seed) ++accesses.virtuals;
    if (swept_dispatch(s, target)) return;
    switch (target) {
    case 0x2e7e10: run_2e4360(s); return;
    case 0x1f6610: run_1f1d20(s); return;
    case 0x1cb030: run_253ee0(s); return;
    case 0x303800: run_303800(s); return;
    default: s.required(site, target, tail);
    }
}
#include "pair_cache_reference.inc"

void invoke(State &s, bool whole, bool direct, Slice slice) {
    if (!direct) {
        if (whole) native_collision_pair_reference_2f88d0_live(s);
        else if (slice == Slice::relative) relative_site(s);
        else if (slice == Slice::normal) normal_site(s);
        else if (slice == Slice::contact) contact_site(s);
        else if (slice == Slice::type) shape_site(s);
        else if (slice == Slice::collection) collection_site(s);
        else call_site(s);
        return;
    }
    if (slice == Slice::collection) {
        auto route = [](State &v, Word target, Word pc) { dispatch(v, target, pc, false); };
        native_object_motion_tail::pairs::CollisionPairs<State, decltype(route)> caller(
            s, s.services.instruction_cursor.position, nullptr, route);
        caller.load();
        caller.relative_transform();
        return;
    }
    if (whole) {
        if (!pair::bridge(s, native_collision_pair_reference_2f88d0, dispatch, run_309150))
            native_collision_pair_reference_2f88d0_live(s);
    } else {
        pair::ClockSamples clocks;
        pair::Pair caller(s, s.services.instruction_cursor.position, (native_object_tick_detail::Trace<State> *)nullptr,
                          dispatch, run_309150, clocks);
        caller.load();
        if (slice == Slice::relative) caller.relative_transform();
        else if (slice == Slice::normal) caller.rotate_contact_normal();
        else if (slice == Slice::contact) caller.closest_points();
        else if (slice == Slice::type) caller.shape_type();
        else caller.seed_pair();
    }
}
} // namespace source

struct Result {
    Snapshot exit, next;
    SourceRuntimeMemory::Checkpoint memory;
    std::vector<SourcePhysicsContactRecordStore> events;
    std::vector<std::array<Word, 2>> policy;
    std::string error;
    Word cursor{};
    std::uint64_t writes{};
    source::Accesses accesses;
    bool shape_replaced{};
};

struct Child {
    Services *services;
    Test test;
    Result *result;
    static bool matches(const Services::RequiredOwner &fn, const void *owner) noexcept {
        const auto *self = fn.target<Child>();
        return self && self->services == owner;
    }
    void operator()(SourcePhysicsContactMemory &memory, const SourcePhysicsContactRuntimeCall &call,
                    SourcePhysicsWorldRuntimeAbi &abi, const SourcePhysicsContactRecordObserver &observe) const {
        State s(memory, observe, *services, Image::TitleUpdate15);
        s.load(abi);
        try {
            switch (call.target) {
            case 0xadb50: source::run_a47b0(s); break;
            case 0xa9520: source::run_a0120(s); break;
            case 0x2e4550: ++source::accesses.transforms; source::run_2e0a60(s); break;
            case 0x2e4760: ++source::accesses.transforms; source::run_2e0c70(s); break;
            case 0x30d350: ++source::accesses.transforms; source::run_309860(s); break;
            case 0xab4b0: {
                ++source::accesses.transforms;
                source::run_9ddc0(s);
                if (test == Test::policy) services->required_owner_policy.owner = nullptr;
                if (test == Test::replaced) {
                    auto &bank = static_cast<SourceRuntimeMemory &>(memory);
                    std::vector<std::byte> shape(96);
                    bank.read(polygon, shape);
                    const Word feature = 0x3f005555;
                    std::memcpy(shape.data() + 44, &feature, 4);
                    bank.release(polygon);
                    bank.mount(polygon, std::move(shape), Access::ReadWrite, "replacement polygon");
                    result->shape_replaced = true;
                }
                break;
            }
            case 0x309060:
                require(call.instruction == 0x2f895f && !call.tail, "wrong cache request");
                ++source::accesses.cache;
                source::during_seed = true;
                source::run_305560(s);
                source::during_seed = false;
                break;
            case 0x2e8d70: source::run_2e8d70(s); break;
            case 0x2e8d90:
                require(call.instruction == 0x2f4a15 && !call.tail, "wrong bounds request");
                ++result->accesses.virtuals;
                source::run_2e8d90(s);
                break;
            case 0x2e8d20: source::run_2e8d20(s); break;
            case 0xad740: source::run_ad740(s); break;
            case 0x30e930:
                // The next real child sees the complete cache and machine
                // state. Select its no-contact result to finish this caller.
                result->next = Snapshot::capture(s);
                require(s.pop() == 0x2f8994, "wrong separation return");
                s.gp[4] += 20;
                s.gp[0] = 1;
                break;
            default: throw std::runtime_error("unknown shape " + std::to_string(call.target));
            }
        } catch (...) { abi = s.save(); throw; }
        abi = s.save();
    }
};

Result run(bool whole, Word seed, Test test, bool direct, unsigned swept = 0,
           swept_test::Fault fault = swept_test::Fault::none, Slice slice = Slice::cache) {
    // Fixture generation does floating point division. A preceding case
    // may have left a different rounding mode or FTZ/DAZ selection.
    _mm_setcsr(0x1f80);
    Result result{};
    SourceRuntimeMemory bank;
    std::mt19937 random(seed);
    const auto put = [&](Word at, Word value) { bank.write(at, std::as_bytes(std::span(&value, 1))); };
    const auto mount = [&](Word at, Word bytes) {
        bank.mount(at, std::vector<std::byte>(bytes), Access::ReadWrite, "pair");
    };
    if (test == Test::private_stack) {
        auto data = std::make_shared<std::array<std::byte, frame_end - stack>>();
        SourceRuntimeMemoryBacking::WriteGuard guard = [](Word, std::size_t) {};
        bank.mount(stack, std::make_shared<SourceRuntimeMemoryBacking>(data, *data, guard), Access::ReadWrite, "stack");
    } else if (test == Test::split) {
        mount(stack, 92);
        mount(stack + 92, frame_end - stack - 92);
    } else mount(stack, frame_end - stack);
    mount(arena, 512);
    mount(0x48c974, 8);
    if (test == Test::individual_slots) {
        for (Word table : {table_a, table_b})
            for (Word offset : {0x30u, 0x38u, 0x3cu}) mount(table + offset, 4);
        mount(table_b + 0x14, 4);
    } else {
        mount(table_a, test == Test::short_table ? 0x3c : 64);
        mount(table_b, 64);
    }
    put(table_a + 0x30, 0x2e8d20);
    put(table_a + 0x38, 0x2e8d70);
    if (test != Test::short_table) put(table_a + 0x3c, 0xad740);
    put(table_b + 0x14, 0xab4b0);
    put(table_b + 0x30, test == Test::unsupported ? 0x777777 : 0x1f6610);
    put(table_b + 0x38, 0x2e7e10);
    put(table_b + 0x3c, 0x1cb030);
    if (test != Test::missing_mask) {
        mount(0x461960, 16);
        for (Word i = 0; i < 4; ++i)
            put(0x461960 + i * 4, seed % 11 ? 0x80000000 : random());
    }
    if (test != Test::missing_best) {
        mount(0x44aac8, 4);
        put(0x44aac8, seed % 13 ? 0xff7fffff : random());
    }
    const Word first = test == Test::shape_alias ? top - 4 : sphere;
    const Word second = test == Test::vertex_alias ? top - 0xc0 :
                        test == Test::wrapped ? 0xfffffff0u : polygon + (test == Test::unaligned);
    const Word count = test == Test::normal ? 1u + seed % 17u : 4u;
    put(first, table_a);
    if (test == Test::uncommitted) bank.reserve(polygon, 4096, 4096, "sparse");
    else {
        if (test == Test::wrapped) {
            mount(second, 16);
            mount(0, 80);
        } else if (test != Test::vertex_alias)
            mount(second, test == Test::short_header ? 12u :
                          test == Test::short_vertices ? 52u : 32u + 16u * count);
        put(second, table_b);
        if (test != Test::short_header)
            put(second + 20, test == Test::zero ? 0u : test == Test::negative ? ~0u :
                             test == Test::overflow ? 0x50000000u : count);
    }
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
    if (test != Test::short_header && test != Test::uncommitted && test != Test::short_vertices)
        for (Word i = 0; i < count; ++i)
            for (Word j = 0; j < 4; ++j)
                put(second + 32 + i * 16 + 4 * j, j < 3 || seed % 4 ? number() : 0x3f000000 + i);
    if (swept) {
        swept_test::prepare(bank, seed, number, fault, top - 0xf0);
        put(table_a + 0x14, 0xab4b0);
    }
    const Word a = swept == 2 ? swept_test::shape : first;
    const Word b = swept == 2 ? first : swept == 1 ? swept_test::shape : second;
    const Word sp = whole ? top + 0x264 : top;
    put(top + 0x10, a);
    if (whole) {
        put(sp, 0x29292929);
        put(sp + 4, arena);
        put(sp + 8, arena + 16);
        put(arena, a); put(arena + 8, arena + 0x60);
        put(arena + 16, b); put(arena + 24, arena + 0xe0);
    }
    for (Word offset = 0; offset < 64; offset += 4) {
        put(top + 0x20 + offset, number());
        put(arena + 0x80 + offset, number());
        put(arena + 0x100 + offset, number());
    }
    SourcePhysicsContactRecordObserver observer;
    if (test == Test::record) observer = [&](const auto &event) { result.events.push_back(event); };
    Services services;
    bool trace = test == Test::trace;
    const std::array sites{test == Test::service ? 0x3090c1u : 0x38846eu, 0x21f590u, 0x33b595u};
    services.instruction = [&](Word pc) { result.cursor = pc; };
    services.instruction_cursor = {test == Test::no_cursor ? nullptr : &result.cursor, &trace, nullptr, sites,
                                    std::this_thread::get_id(), &services.instruction.target_type(), true, true};
    if (test != Test::missing) services.required_owner = Child{&services, test, &result};
    services.required_owner_policy = {&services.required_owner.target_type(), std::this_thread::get_id(),
                                       &services, Child::matches};
    if (test == Test::foreign) services.required_owner_policy.executor = {};
    State s(bank, observer, services, test == Test::image ? Image::MapPack11 : Image::TitleUpdate15);
    SourcePhysicsWorldRuntimeAbi abi{};
    for (auto &reg : abi.gp) reg = random();
    abi.gp[3] = b; abi.gp[4] = sp;
    if (slice != Slice::cache) {
        require(!whole, "isolated transform also requested whole pair");
        abi.gp[5] = top + 0x240;
        abi.gp[6] = arena;
        put(abi.gp[5] + 8, arena);
        put(abi.gp[5] + 12, arena + 16);
        put(arena, a);
        put(arena + 16, b);
        put(arena + 24, arena + 0xe0);
        put(arena + 8, test == Test::transform_alias ? top - 0x30 :
                       test == Test::transform_hole ? arena + 0x1c0 :
                       test == Test::transform_end ? 0xffffffc0u : arena + 0x60);
        for (Word j = 0; j < 16; j += 4) put(top + 0x60 + j, number());
        if (slice == Slice::type && test == Test::unsupported) put(table_b + 0x14, 0x777777);
        if (slice == Slice::contact) {
            for (auto at : {0xe0u, 0x110u, 0x190u, 0x220u})
                for (Word j = 0; j < 16; j += 4) put(top + at + j, number());
            put(top + 0xf0, seed % 3 == 0 ? 1u : 2u);
            put(top + 0xf4, seed % 3 == 1 ? 1u : 2u);
        }
    }
    abi.eflags = 0x602 | (random() & 0x8d5);
    abi.fs_base = random();
    abi.x87_status = std::uint16_t(seed & 0x3f);
    if (test == Test::float_stack) { abi.x87[0] = -1.5L; abi.x87_depth = 1; }
    if (test == Test::mmx) abi.active_mmx.emplace();
    s.load(abi);
    for (auto &x : s.xmm) x = _mm_castsi128_ps(_mm_set1_epi32(int(random())));
    if (test == Test::changed) services.instruction = [&](Word pc) { result.cursor = pc; };
    _mm_setcsr(0x1f80u | ((seed % 4) << 13) | (seed & 4 ? 0x40 : 0) | (seed & 8 ? 0x8000 : 0) | (seed & 63));
    auto watch = [&](Word address, std::size_t bytes) {
        if (address < top - 0xc0 || address >= top + (slice == Slice::cache ? 0x20u : 0xb0u)) return;
        result.policy.push_back({address, Word(bytes)});
        if (result.policy.size() == 1 + seed % 72) throw std::runtime_error("observed stack store");
    };
    const bool guard = test == Test::guard || test == Test::transform_guard;
    const bool observe = test == Test::observed || test == Test::transform_observer;
    if (guard) source_runtime_register_write_guard(bank, &watch, watch);
    if (observe) source_runtime_register_write_observer(bank, &watch, watch);
    SourceRuntimeWriteSerial serial(bank, SourceRuntimeWriteSerial::Visibility::CallBoundary);
    std::optional<SourceRuntimeWriteSerial> watched;
    if (test == Test::serial) watched.emplace(bank);
    seed::Owner owner{bank, serial, &test, result.cursor,
        top - (test == Test::bounds ? 188u : swept ? 240u : 192u), frame_end,
        [](const void *owner, Word, std::size_t) noexcept { return *static_cast<const Test *>(owner) != Test::anchor; }};
    Services other;
    source::accesses = {};
    source::during_seed = false;
    try {
        std::optional<seed::Scope> active;
        if (direct) active.emplace(owner, test == Test::owner ? other : services, &result,
            [](const void *context, const seed::Owner &, const Services &live) noexcept {
                // The query that changes the owner or replaces a polygon
                // must run. Only after it completes may the next child use
                // the fresh shape through the current service policy.
                const auto *child = live.required_owner.target<Child>();
                return child && child->result == context && Child::matches(live.required_owner, &live) &&
                       child->test != Test::policy && (child->test != Test::replaced || child->result->shape_replaced);
            });
        source::invoke(s, whole, direct, slice);
    } catch (const std::exception &error) {
        if (fault == swept_test::Fault::none &&
            (test == Test::normal || test == Test::replaced || test == Test::individual_slots)) throw;
        result.error = error.what();
    }
    require(!seed::Provider::current, "leaked seed provider");
    if (guard) source_runtime_unregister_write_guard(bank, &watch);
    if (observe) source_runtime_unregister_write_observer(bank, &watch);
    result.exit = Snapshot::capture(s);
    result.accesses = source::accesses;
    result.writes = serial.load();
    result.memory = bank.checkpoint();
    return result;
}
#include "native_tu15_frame_collection_tests.hpp"
#include "native_tu15_frame_mopp_ray_tests.hpp"
#include "native_tu15_frame_listener_tests.hpp"
#include "native_tu15_frame_weld_tests.hpp"
} // namespace pair_test

int main(int argc, char **argv) {
    using namespace pair_test;
    const bool verify = argc == 2 && std::string(argv[1]) == "verify";
    const bool reference = argc == 2 && std::string(argv[1]) == "reference";
    setenv("HALO2_NATIVE_FRAME_TICK_STATS", "1", 1);
    if (reference) setenv("HALO2_REFERENCE_FRAME_PAIR_CACHE", "1", 1);
    if (verify) setenv("HALO2_VERIFY_COLLISION_PAIR_2F88D0", "1", 1);
    weld_checks::compare_all(!std::getenv("HALO2_REFERENCE_FRAME_WELD"));
    collection_checks::compare_all(!reference && !verify &&
        !std::getenv("HALO2_REFERENCE_FRAME_COLLECTION_ARGUMENTS"));
    collection_checks::compare_bounds(!reference && !verify &&
        !std::getenv("HALO2_REFERENCE_FRAME_COLLECTION_ARGUMENTS") &&
        !std::getenv("HALO2_REFERENCE_FRAME_SPHERE_BOUNDS") &&
        !std::getenv("HALO2_REFERENCE_SPHERE_BOUNDS_2E8D90"));
    mopp_checks::compare_all(!std::getenv("HALO2_REFERENCE_FRAME_MOPP_RAY") &&
        !std::getenv("HALO2_REFERENCE_FRAME_COLLECTION_ARGUMENTS"));
    auto &counts = *seed::metrics();
    // Capture before the next parent instruction, including flags and all
    // volatile lanes. Mutations and denied stores must use the original call.
    const bool transforms = !verify && !reference && !std::getenv("HALO2_REFERENCE_FRAME_PAIR_TRANSFORMS");
    listener_checks::compare_all(transforms && !std::getenv("HALO2_REFERENCE_UPDATE_MOTION"));
    auto &products = *seed::transform_metrics();
    unsigned slices{}, direct_slices{}, slice_faults{};
    const auto inspect = [&](Slice slice, Test test, Word id) {
        const auto trial = [&](bool direct) {
            return run(false, id, test, direct, 0, swept_test::Fault::none, slice);
        };
        const auto original = trial(false);
        const auto calls = [&] {
            return products.relative + products.normals + products.types + products.collections + products.contacts;
        };
        const auto before = calls(), writes = products.stores;
        const auto actual = trial(true);
        const bool typed = transforms && test == Test::normal;
        const auto expected_stores = slice == Slice::relative ? 17u : slice == Slice::collection ? 16u :
                                     slice == Slice::contact ? 12u + (id % 3 == 1) : slice == Slice::normal ? 6u : 1u;
        if (calls() - before != typed ||
            products.stores - writes != (typed ? expected_stores : 0u) ||
            original.accesses.transforms != actual.accesses.transforms + typed ||
            !actual.exit.same(original.exit) || actual.cursor != original.cursor ||
            actual.memory != original.memory || actual.error != original.error ||
            actual.events != original.events || actual.policy != original.policy ||
            actual.writes != original.writes) {
            std::cerr << "slice=" << int(slice) << " seed=" << id << " test=" << int(test)
                      << " typed=" << calls() - before
                      << " state=" << actual.exit.same(original.exit) << " memory=" << (actual.memory == original.memory)
                      << " writes=" << actual.writes << '/' << original.writes << " pc=" << std::hex
                      << actual.cursor << '/' << original.cursor << " flags=" << actual.exit.flags.bits()
                      << '/' << original.exit.flags.bits() << " mxcsr=" << actual.exit.mxcsr << '/'
                      << original.exit.mxcsr << " errors=" << actual.error << '/' << original.error << '\n';
            return false;
        }
        ++slices;
        direct_slices += typed;
        slice_faults += !original.error.empty();
        return true;
    };
    for (const auto slice : {Slice::relative, Slice::normal, Slice::type, Slice::collection, Slice::contact}) {
        for (Word id = 0; id < (transforms ? 1024u : 32u); ++id)
            if (!inspect(slice, Test::normal, id)) return 1;
        if (transforms) {
            if (slice == Slice::type) {
                for (auto test : {Test::policy, Test::replaced, Test::unsupported})
                    if (!inspect(slice, test, 0)) return 1;
            } else if (slice == Slice::contact) {
                for (Word id = 0; id < 4; ++id)
                    if (!inspect(slice, Test::missing_mask, id)) return 1;
            } else {
                for (auto test : {Test::transform_alias, Test::transform_hole, Test::transform_end})
                    for (Word id = 0; id < 4; ++id)
                        if (!inspect(slice, test, id)) return 1;
            }
            for (auto test : {Test::record,Test::serial,Test::trace,Test::service,Test::foreign,
                              Test::missing,Test::owner,Test::anchor,Test::image,Test::float_stack,
                              Test::mmx,Test::private_stack,Test::transform_guard,Test::transform_observer})
                for (Word id = 0; id < (test == Test::transform_guard ||
                        test == Test::transform_observer ? 18u : 4u); ++id)
                    if (!inspect(slice, test, id)) return 1;
        }
    }
    if (transforms) require(slice_faults > 40, "missing transform faults");
    std::cout << "transform comparisons=" << slices << " direct=" << direct_slices
              << " faults=" << slice_faults << " stores=" << products.stores << '\n';
    unsigned cases{}, accepted{}, refused{}, reads{}, calls{}, faults{};
    const auto compare = [&](bool whole, Word id, Test test, unsigned swept = 0,
                             swept_test::Fault fault = swept_test::Fault::none) {
        const auto original = run(whole, id, test, false, swept, fault);
        const auto before = counts.pairs, relative = products.relative, types = products.types;
        const auto actual = run(whole, id, test, true, swept, fault);
        const bool ordinary = fault == swept_test::Fault::none &&
            (test == Test::normal || test == Test::replaced || test == Test::individual_slots);
        const bool use = ordinary && !verify && !reference;
        auto expected = use ? source::Accesses{} : original.accesses;
        expected.transforms = original.accesses.transforms - (products.relative - relative) - (products.types - types);
        const bool transfer = transforms && test != Test::replaced;
        if ((whole && ordinary && (products.relative - relative != transfer || products.types - types != transfer)) ||
            counts.pairs - before != use || !actual.exit.same(original.exit) ||
            !actual.next.same(original.next) || actual.cursor != original.cursor ||
            actual.memory != original.memory || actual.error != original.error ||
            actual.events != original.events || actual.policy != original.policy ||
            actual.writes != original.writes ||
            actual.accesses != expected) {
            std::cerr << "whole=" << whole << " seed=" << id << " test=" << unsigned(test)
                      << " sweep=" << swept << " fault=" << unsigned(fault)
                      << " direct=" << counts.pairs - before << " state=" << actual.exit.same(original.exit)
                      << " next=" << actual.next.same(original.next) << " bank=" << (actual.memory == original.memory)
                      << " writes=" << actual.writes << '/' << original.writes << " pc=" << std::hex
                      << actual.cursor << '/' << original.cursor << " mxcsr=" << actual.exit.mxcsr << '/'
                      << original.exit.mxcsr << " flags=" << actual.exit.flags.bits() << '/'
                      << original.exit.flags.bits() << " errors=" << actual.error << '/' << original.error << '\n';
            return false;
        }
        ++cases;
        if (ordinary) {
            require(original.accesses.cache == 1 && original.accesses.virtuals == (swept ? 8u : 6u),
                    "missing cache or shape call");
            if (use) {
                ++accepted;
                reads += original.accesses.scalar + original.accesses.vectors + original.accesses.pops;
                calls += original.accesses.virtuals + original.accesses.cache;
            }
        } else {
            ++refused;
            faults += !actual.error.empty();
        }
        return true;
    };
    for (bool whole : {false, true}) {
        if (!whole && verify) continue;
        for (Word n = 0; n < (verify || reference ? 32u : 1024u); ++n)
            if (!compare(whole, n, Test::normal)) return 1;
        for (Word n = 0; n < 64; ++n)
            if (!compare(whole, n, Test::individual_slots)) return 1;
        for (unsigned swept : {1u,2u})
            for (Word n = 0; n < (verify || reference ? 24u : 384u); ++n)
                if (!compare(whole, n, Test::normal, swept)) return 1;
    }
    if (!verify && !reference) {
        for (Word n = 0; n < 64; ++n)
            if (!compare(true, n, Test::replaced)) return 1;
        for (int value = int(Test::guard); value <= int(Test::unsupported); ++value) {
            const auto test = Test(value);
            for (Word n = 0; n < (test == Test::guard || test == Test::observed ? 72u : 4u); ++n)
                if (!compare(true, n, test)) return 1;
        }
        using F = swept_test::Fault;
        for (unsigned swept : {1u,2u}) {
            for (auto fault : {F::child_owner,F::child_data,F::alias,F::zero,F::branch,F::threshold})
                if (!compare(true, 3, Test::normal, swept, fault)) return 1;
            for (auto test : {Test::guard,Test::observed,Test::anchor,Test::policy,Test::missing_mask})
                for (Word n = 0; n < 32; ++n)
                    if (!compare(true, n, test, swept)) return 1;
        }
        require(reads && calls && faults && counts.stores, "insufficient coverage");
    }
    std::cout << "pair cache comparisons=" << cases << " direct=" << accepted << " refused=" << refused
              << " faults=" << faults << " removed virtual/cache calls=" << calls
              << " removed scratch reads=" << reads << " direct stores=" << counts.stores << '\n';
}
