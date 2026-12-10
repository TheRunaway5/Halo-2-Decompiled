#pragma once
// Boundary adapter for startup sound channel storage allocator, 220550
// (native_tu15_startup_sound_alloc_channel_storage_systems.hpp).
// ABI: void () -> eax (0 or 1), RET 0. Direct child: 11F5E0.
// Routed children: 166A80, 16E600, 32BBAE, 32C075, 33B590.
// HALO2_REFERENCE_STARTUP_SOUND_ALLOC_CHANNEL_STORAGE=1 restores the translated body.
// HALO2_VERIFY_STARTUP_SOUND_ALLOC_CHANNEL_STORAGE=1 records and replays against reference.
#include "audio/native_tu15_startup_sound_alloc_channel_storage_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_startup_sound_alloc_channel_storage_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_startup_sound_alloc_channel_storage;
using Access = logic::startup_sound_alloc_channel_storage::Access;
using Outcome = logic::startup_sound_alloc_channel_storage::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_STARTUP_SOUND_ALLOC_CHANNEL_STORAGE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_STARTUP_SOUND_ALLOC_CHANNEL_STORAGE"); return v; }
enum Branch : unsigned { table_null, state_null, initialized_ok, branch_count };
static_assert(unsigned(Outcome::initialized_ok) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Startup sound alloc channel storage"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x220565u, 0x22056du, 0x220584u, 0x220596u, 0x22059cu,
    0x2205abu, 0x2205b6u, 0x2205bfu, 0x2205c5u, 0x2205e2u,
    0x2205e7u, 0x2205f6u, 0x2205f9u, 0x2205ffu, 0x220606u,
    0x220609u, 0x220612u, 0x220614u, 0x220617u, 0x22061au,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::state_counter3_write) + 1u);

template<class State, class AllocChild, class Route>
struct Adapter : Port<State> {
    AllocChild &alloc_child;
    Route &route;

    Adapter(State &s, std::uint32_t *c, Trace<State> *t, AllocChild &ac, Route &rt)
        : Port<State>(s, c, t, {}), alloc_child(ac), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_val() const { return this->gp[esp]; }

    void push_prolog() {
        this->push(0x220550u, this->gp[ecx]);
        this->push(0x220551u, this->gp[ebx]);
        this->push(0x220552u, this->gp[esi]);
        this->push(0x220553u, this->gp[edi]);
    }
    std::uint32_t call_alloc_table(std::uint32_t count, std::uint32_t name, std::uint32_t stride, std::uint32_t target) {
        this->push(0x220554u, stride);
        this->push(0x220556u, name);
        this->gp[eax] = count;
        this->call(0x220560u, 0x220565u, target, alloc_child);
        return this->gp[eax];
    }
    void save_table_esi(std::uint32_t table) { this->gp[esi] = table; }
    std::uint32_t compute_aligned_state(
        std::uint32_t base, std::uint32_t off, std::uint32_t bytes,
        std::uint32_t &alloc_bytes, std::uint32_t &new_off) {
        this->gp[ecx] = base + off;
        this->gp[ebx] = this->flags.logic((this->gp[ecx] + 3u) & 0xfffffffcu, 4);
        this->gp[eax] = this->flags.minus(this->gp[ebx], this->gp[ecx], 4);
        this->gp[eax] = this->flags.plus(this->gp[eax], bytes, 4);
        this->gp[edx] = this->flags.plus(off, this->gp[eax], 4);
        alloc_bytes = this->gp[eax];
        new_off = this->gp[edx];
        return this->gp[ebx];
    }
    void prepare_account_call(std::uint32_t tag) {
        this->push(0x220588u, tag);
        this->gp[edi] = 4u;
        this->gp[eax] = this->gp[esp] + 0x10u;
    }
    void call_account(std::uint32_t target) {
        this->call_routed(route, 0x2205a2u, 0x2205a7u, target);
    }
    bool test_table_and_move_state(std::uint32_t table, std::uint32_t state) {
        this->flags.logic(table & table, 4);
        this->gp[eax] = state;
        return !this->flags.zf;
    }
    bool is_nonzero32(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }
    void call_reset_table(std::uint32_t target) {
        this->call_routed(route, 0x2205bau, 0x2205bfu, target);
    }
    std::uint32_t call_time(std::uint32_t target) {
        this->push(0x2205c8u, 0u);
        this->call_routed(route, 0x2205cau, 0x2205cfu, target);
        this->gp[esp] = this->flags.plus(this->gp[esp], 4u, 4);
        this->gp[edi] = this->gp[eax];
        return this->gp[edi];
    }
    std::uint32_t call_clock(std::uint32_t target) {
        this->call_routed(route, 0x2205d4u, 0x2205d9u, target);
        this->gp[esi] = this->gp[eax];
        return this->gp[esi];
    }
    std::uint32_t call_tick(std::uint32_t target) {
        this->call_routed(route, 0x2205dbu, 0x2205e0u, target);
        return this->gp[eax];
    }
    std::uint32_t xor_seed_s1_s2(std::uint32_t s1, std::uint32_t s2) {
        this->gp[esi] = this->flags.logic(s1 ^ s2, 4);
        return this->gp[esi];
    }
    std::uint32_t combine_flags_and_seed(
        std::uint8_t cur_flags, std::uint8_t mode_flag, std::uint32_t xored12, std::uint32_t s0, std::uint8_t &new_flags) {
        const std::uint32_t dl = this->flags.logic(std::uint32_t(cur_flags) & 0x7fu, 1);
        this->gp[edx] = (this->gp[edx] & ~0xffu) | (dl & 0xffu);
        const std::uint32_t inv_bl = (~std::uint32_t(mode_flag)) & 0xffu;
        const std::uint32_t shl_bl = this->flags.shift(inv_bl, 7u, 1);
        const std::uint32_t bl = this->flags.logic(shl_bl | dl, 1);
        this->gp[ebx] = (this->gp[ebx] & ~0xffu) | (bl & 0xffu);
        new_flags = std::uint8_t(bl);
        this->gp[esi] = this->flags.logic(xored12 ^ s0, 4);
        return this->gp[esi];
    }
    std::uint32_t zero_ecx_and_counters_ptr(std::uint32_t addr) {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        this->gp[edx] = addr;
        return this->gp[edx];
    }
    void finish_one() {
        this->gp[edi] = this->pop(0x220625u);
        this->gp[esi] = this->pop(0x220626u);
        this->gp[eax] = 1u;
        this->gp[ebx] = this->pop(0x22062cu);
        this->gp[ecx] = this->pop(0x22062du);
        this->ret(0x22062eu, 0u);
        this->publish(0x22062eu);
    }
    void finish_zero() {
        this->gp[edi] = this->pop(0x22062fu);
        this->gp[esi] = this->pop(0x220630u);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[ebx] = this->pop(0x220633u);
        this->gp[ecx] = this->pop(0x220634u);
        this->ret(0x220635u, 0u);
        this->publish(0x220635u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case arena_offset_read: this->gp[edx] = v; break;
        case arena_base_read:
        case state_ptr_reload: this->gp[eax] = v; break;
        case sound_state_ptr_read: this->gp[ecx] = v; break;
        case sound_mode_flag_read: this->gp[ebx] = (this->gp[ebx] & ~0xffu) | (v & 0xffu); break;
        case state_flags_read: this->gp[edx] = (this->gp[edx] & ~0xffu) | (v & 0xffu); break;
        case table_ptr_reload: this->gp[esi] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::startup_sound_alloc_channel_storage::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class AllocChild, class Route>
bool bridge(State &s, Reference reference, AllocChild alloc_child, Route route) {
    return run_owner(s, 0x220550u, 0x22062eu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, AllocChild, Route>(v, c, t, alloc_child, route);
        });
}
} // namespace halo2::native_startup_sound_alloc_channel_storage_detail
