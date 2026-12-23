// Both native sort adapters and the real object-loop 18DC40 implementation.
// The only replacement is the World owner, limited to its comparator route.
#include "native_tu15_motion_transfer_common.hpp"
#include "audio/native_tu15_portal_gain_transfer_kernel.hpp"
#include "audio/native_tu15_sound_object_loop.hpp"
#include "campaign/native_tu15_level_handles_quicksort4.hpp"
#include "campaign/native_tu15_level_handles_selection_sort4.hpp"
#include <random>

namespace halo2::native_tu15_sound {
void object_loop_call(LoopContext &, Abi &, std::uint32_t) {
    throw std::logic_error("Unexpected child of the portal comparator");
}
}

namespace {
using namespace motion_transfer_test;
namespace gain = native_portal_gain_transfer;
namespace audio = native_object_sound_transfer;
namespace sound = native_tu15_sound;
using Owner = native_frame_tick::Owner;
constexpr Word base = 0x600d0000u, size = 0x2000u, top = base + 0xf80u;
constexpr Word sort_sp = top + 0x124u, caller = sort_sp + 16u;
constexpr Word gains = caller + 0x38u, indices = caller + 0x238u;
constexpr Word target = 0x18dc40u, hole = 0x75000000u;

// One COMISS per two-item sort. Check sticky status independently of
// parity between the two implementations, including the existing inexact bit.
struct Sticky { Word best, candidate, before, after; };
constexpr Sticky sticky[]{
    {0x7fc12345u, 0x3f800000u, 0x1f80u, 0x1f81u},
    {0x3f800000u, 0x7f800001u, 0x1f80u, 0x1f81u},
    {0x7f800001u, 0x7fc00001u, 0x1fa0u, 0x1fa1u},
    {0x00000001u, 0x3f800000u, 0x1f80u, 0x1f82u},
    {0x3f800000u, 0x80000001u, 0x1fa0u, 0x1fa2u},
    {0x7f800000u, 0xff800000u, 0x1f80u, 0x1f80u},
    {0x80000000u, 0x00000000u, 0x1f83u, 0x1f83u},
};

enum class Case {
    normal, watched, guard, deny_context, deny_best, deny_candidate, deny_return,
    observer, rewrite_context, rewrite_best, rewrite_candidate, rewrite_target, interrupt,
    bad_target, bad_caller, bad_context, bad_first, bad_second, wrong_owner, stale_cursor,
    unsealed, stale_policy, no_service, no_mixer, no_receipts, watched_slot, short_stack,
    high_stack, every_store, depth, nested, direction, x87, suspended, nested_scope, count
};

struct Result {
    Abi abi{};
    Word cursor{}, slow{};
    std::vector<Store> records;
    std::vector<Word> events;
    std::array<std::byte, size> bytes{};
    std::uint64_t writes{};
    std::string error;
};

struct World {
    Case test;
    Result result;
    Services services;
    SourceRuntimeMemory bank;
    std::optional<Serial> serial, extra;
    bool execution_depth{}, nested_caller_frame{}, loop_sound_request_observer{true};
    bool trace{}, second{};
    Word pc{};
    Observer observe;
    void put(Word at, Word value) { bank.write(at, std::as_bytes(std::span(&value, 1))); }
    struct Dispatch {
        World *world;
        static bool matches(const Services::RequiredOwner &callback, const void *context) noexcept {
            const auto *p = callback.target<Dispatch>();
            return p && p->world == context;
        }
        void operator()(SourcePhysicsContactMemory &memory, const SourcePhysicsContactRuntimeCall &c,
                        Abi &a, const Observer &o) const {
            if (c.tail || c.target != target) throw std::runtime_error("Changed sort comparator");
            if (c.instruction == 0x140bebu) {
                ++world->result.slow;
                require(a.gp[4] == top-16u && sound::u32(memory, top-16u) == 0x140befu,
                        "Unexpected comparator stack");
            }
            sound::LoopContext context{memory, *a.floating_point, o, world->services, nullptr};
            for (const auto &routine : sound::object_loop_update_routines()) {
                if (routine.address == target) return routine.run(context, a);
            }
            throw std::logic_error("Missing 18DC40 routine");
        }
    };

    static bool valid_frame_transfer(const void *context, const Owner &owner, const Services &services) {
        const auto &w = *static_cast<const World *>(context);
        return w.test != Case::wrong_owner && &w.services == &services && &owner.bank == &w.bank &&
               &owner.cursor == &w.pc && &owner.serial == &*w.serial && owner.receipts == &w;
    }
    Owner owner() {
        return {bank, *serial, test == Case::no_receipts ? nullptr : this, pc,
                test == Case::short_stack ? top - 12u : base, base + size,
                [](const void *ctx, Word address, std::size_t bytes) noexcept {
                    return static_cast<const World *>(ctx)->test != Case::watched_slot ||
                           address > top - 8u || address + bytes <= top - 8u;
                }};
    }
    World(Case c, Word seed, Word count, Word continuation, const Sticky *status = nullptr) : test(c) {
        std::mt19937 rng(seed);
        for (auto &v : result.bytes) v = std::byte(rng());
        bank.mount(base, result.bytes, Access::ReadWrite, "portal sort");
        std::array<Word,128> order{};
        for (Word i = 0; i < order.size(); ++i) order[i] = i;
        std::shuffle(order.begin(), order.end(), rng);
        constexpr Word special[]{0u, 0x80000000u, 0x7fc12345u, 0x7f800001u, 0xff800000u,
                                  0x7f800000u, 1u, 0x80000001u, 0x3f800000u, 0x3f800000u};
        for (Word i = 0; i < count; ++i) {
            put(indices + i*4u, order[i]);
            put(gains + order[i]*4u, seed % 3u ? special[(seed+i) % std::size(special)] : rng());
        }
        if (status) {
            put(gains + order[0]*4u, status->best);
            put(gains + order[1]*4u, status->candidate);
        }
        put(sort_sp, c == Case::bad_caller ? 0x110000u : continuation);
        put(sort_sp + 4u, caller + 0x2cu);
        put(sort_sp + 8u, c == Case::bad_target ? hole : target);
        put(sort_sp + 12u, c == Case::bad_context ? hole : gains);
        if (c == Case::bad_first || c == Case::bad_second)
            put(indices + (c == Case::bad_first ? 4u : 0u), (hole - gains) / 4u);
        auto &a = result.abi;
        for (auto &v : a.gp) v = rng();
        a.gp[0] = count;
        a.gp[1] = indices;
        a.gp[4] = sort_sp;
        for (auto &x : a.xmm) for (auto &lane : x) lane = rng();
        a.fs_base = rng();
        a.eflags = (rng() & 0x8d5u) | 2u | (test == Case::direction ? 0x400u : 0u);
        a.floating_point = SourcePhysicsFactoryFloatingPoint{0x27fu, 0x1f80u | (seed & 0x603fu)};
        if (status) a.floating_point->mxcsr = status->before;
        a.x87_status = (seed & 63u) | ((seed & 7u) << 11u);
        if (test == Case::x87) { a.x87_depth = 1; a.x87[0] = 2.5L; }
        services.instruction = [this](Word site) { pc = site; };
        services.instruction_cursor = {&pc, &trace, &second, literal_sites, std::this_thread::get_id(),
                                       &services.instruction.target_type(), true, true};
        services.required_owner = Dispatch{this};
        services.required_owner_policy = {&services.required_owner.target_type(), std::this_thread::get_id(),
                                          this, &Dispatch::matches};
        if (test == Case::stale_policy) services.required_owner_policy.executor = {};
        if (test == Case::no_service) services.required_owner = {};
        if (test != Case::unsealed) PhysicsLiveWorldTu15::seal(services);
        execution_depth = c == Case::depth;
        nested_caller_frame = c == Case::nested;
        loop_sound_request_observer = c != Case::no_mixer;
        if (test == Case::watched) {
            source_runtime_register_write_observer(bank, this, [this](Word at, std::size_t n) {
                result.events.insert(result.events.end(), {pc, at, Word(n)});
            });
        }
        if (test >= Case::guard && test <= Case::deny_return) {
            source_runtime_register_write_guard(bank, this, [this](Word at, std::size_t n) {
                result.events.insert(result.events.end(), {pc, at, Word(n)});
                if (test != Case::guard && at == top - 4u * (unsigned(test)-unsigned(Case::guard)))
                    throw std::runtime_error("Rejected comparator store");
            });
        }
        if (c >= Case::observer && c <= Case::interrupt) observe = [this](const Store &store) {
            result.records.push_back(store);
            if (store.instruction == 0x140beau && test == Case::rewrite_target) put(top + 0x18u, hole);
            if (store.instruction != 0x140bebu) return;
            if (test == Case::rewrite_context) put(top - 4u, hole);
            if (test == Case::rewrite_best) put(top - 8u, 2u);
            if (test == Case::rewrite_candidate) put(top - 12u, 3u);
            if (test == Case::interrupt) throw std::runtime_error("Interrupted comparator");
        };
        serial.emplace(bank, Serial::Visibility::CallBoundary);
        if (test == Case::every_store) extra.emplace(bank);
    }
    ~World() {
        if (test == Case::watched) source_runtime_unregister_write_observer(bank, this);
        if (test >= Case::guard && test <= Case::deny_return) source_runtime_unregister_write_guard(bank, this);
    }

    Result run(bool direct) {
        physics_step_detail::FpScope controls(*result.abi.floating_point);
        WorldState state(bank, observe, services, SourcePhysicsContactImage::TitleUpdate15);
        state.load(result.abi);
        if (test == Case::stale_cursor) services.instruction_cursor.executor = {};
        const audio::RequestProvider request{this, nullptr, nullptr};
        audio::RequestProvider::current = audio::audio_reference() ? nullptr : &request;
        std::optional<gain::Scope<World>> scope, nested;
        if (direct) scope.emplace(owner(), services, *this, test == Case::high_stack ? base+size+4u : base+size);
        if (direct && test == Case::nested_scope) nested.emplace(owner(), services, *this, base + size);
        if (test == Case::suspended) audio::RequestProvider::current = nullptr;
        const auto route = [](WorldState &s, Word child, Word at) { s.required(at, child, false); };
        const auto unused = [](WorldState &) { throw std::logic_error("Unexpected sort verification"); };
        const auto short_sort = [&](WorldState &s) {
            require(native_level_handles_selection_sort4_detail::bridge(s, unused, route), "Missing short sort");
        };
        try {
            require(native_level_handles_quicksort4_detail::bridge(state, unused, route, short_sort),
                    "Missing index sort");
        } catch (const std::runtime_error &e) { result.error = e.what(); }
        catch (const std::out_of_range &e) { result.error = e.what(); }
        audio::RequestProvider::current = nullptr;
        result.cursor = pc;
        result.abi = state.save();
        result.writes = serial->load();
        bank.read(base, result.bytes);
        return std::move(result);
    }
};

void check(Case test, Word seed, Word count, Word continuation, bool enabled, const Sticky *status = nullptr) {
    auto *stats = gain::metrics();
    require(stats, "Enable HALO2_NATIVE_FRAME_TICK_STATS to check transfer counts");
    const auto before = stats->direct;
    const auto ordinary = World(test, seed, count, continuation, status).run(false);
    const auto direct = World(test, seed, count, continuation, status).run(true);
    const auto used = stats->direct - before;
    if (ordinary.bytes != direct.bytes || !same(ordinary.abi, direct.abi) ||
        ordinary.cursor != direct.cursor || ordinary.writes != direct.writes ||
        ordinary.error != direct.error || ordinary.events != direct.events || ordinary.records != direct.records ||
        used + direct.slow != ordinary.slow || used != (test == Case::normal && enabled ? ordinary.slow : 0u)) {
        std::cerr << "Case " << unsigned(test) << " seed " << seed << " count " << count
                  << " ordinary " << ordinary.slow << " direct " << used << " error " << direct.error << '\n';
        differences(ordinary.abi, direct.abi);
        throw std::logic_error("Portal gain comparison mismatch");
    }
    if (test == Case::normal) {
        require(ordinary.error.empty(), "Unexpected normal sort failure");
        if (status) require(direct.abi.floating_point->mxcsr == status->after, "Incorrect COMISS sticky status");
        if (count <= 8u) require(ordinary.slow == count*(count-1u)/2u, "Incorrect short sort comparison count");
    }
    if ((test >= Case::deny_context && test <= Case::deny_return) || test == Case::interrupt ||
        test == Case::rewrite_target || test == Case::rewrite_context || test == Case::no_service ||
        test == Case::bad_target || test == Case::bad_context || test == Case::bad_first || test == Case::bad_second)
        require(!ordinary.error.empty(), "Expected an interrupted sort");
    require(!gain::Provider::current && !audio::RequestProvider::current, "Leaked comparator binding");
}
}

int main(int argc, char **) {
    const bool enabled = argc == 1;
    unsigned runs = 0;
    for (Word ret : {0x190784u, 0x190ce4u}) {
        for (const auto &status : sticky) {
            check(Case::normal, runs+19u, 2u, ret, enabled, &status);
            ++runs;
        }
        for (Word i = 0; i < 128u; ++i) {
            check(Case::normal, i * 7919u + 13u, i % 16u + 1u, ret, enabled);
            ++runs;
        }
        for (unsigned i = 1; i < unsigned(Case::count); ++i) {
            check(Case(i), i+3u, 5u, ret, enabled);
            ++runs;
        }
    }
    const auto &stats = *gain::metrics();
    require(stats.calls == stats.direct + stats.declined && stats.stores == 4u*stats.direct &&
            stats.inputs == 3u*stats.direct && stats.returns == stats.direct, "Invalid transfer counters");
    std::cout << runs << " portal sorts matched\n";
}
