#pragma once
// Boundary adapter for startup sound storage initializer, 127EE0
// (native_tu15_startup_sound_initialize_storage_systems.hpp).
// ABI: void () -> void, RET 0.
// Direct children: 21EFE0, 11F5E0, 220550, 220AD0, 223EA0, 2247B0, 12DAD0.
// Routed children: 166A80, 16E600, 224EC0.
// HALO2_REFERENCE_STARTUP_SOUND_INITIALIZE_STORAGE=1 restores the translated body.
// HALO2_VERIFY_STARTUP_SOUND_INITIALIZE_STORAGE=1 records and replays against reference.
#include "audio/native_tu15_startup_sound_initialize_storage_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_startup_sound_initialize_storage_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_startup_sound_initialize_storage;
using Access = logic::startup_sound_initialize_storage::Access;
using Outcome = logic::startup_sound_initialize_storage::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_STARTUP_SOUND_INITIALIZE_STORAGE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_STARTUP_SOUND_INITIALIZE_STORAGE"); return v; }
enum Branch : unsigned {
    already_initialized,
    alloc_or_subinit_failed,
    initialized_fully,
    branch_count,
};
static_assert(unsigned(Outcome::initialized_fully) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Startup sound initialize storage"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x127ee1u, 0x127ef1u, 0x127ef7u, 0x127f13u, 0x127f25u,
    0x127f39u, 0x127f3bu, 0x127f41u, 0x127f45u, 0x127f4du,
    0x127f55u, 0x127f60u, 0x127f66u, 0x127f6eu, 0x127f7bu,
    0x127f81u, 0x127f89u, 0x127fa0u, 0x127fa6u, 0x127fc1u,
    0x127fd3u, 0x127fd9u, 0x127fe6u, 0x127ffau, 0x128003u,
    0x128010u, 0x12805du, 0x12808cu, 0x128092u, 0x128096u,
    0x128096u, 0x12809fu, 0x1280abu, 0x1280b7u, 0x1280b9u,
    0x1280bdu, 0x1280c0u, 0x1280c3u, 0x1280c7u, 0x1280cbu,
    0x1280ceu, 0x1280d1u, 0x1280d4u, 0x1280d7u, 0x1280e7u,
    0x1280ecu, 0x1280f5u, 0x1280fcu, 0x1280fcu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::refcount_inc_write) + 1u);

template<class State, class CacheChild, class AllocTableChild, class ChannelChild,
         class LoopingChild, class TrackerChild, class PlatformChild, class FillBitmapChild, class Route>
struct Adapter : Port<State> {
    CacheChild &cache_child;
    AllocTableChild &alloc_table_child;
    ChannelChild &channel_child;
    LoopingChild &looping_child;
    TrackerChild &tracker_child;
    PlatformChild &platform_child;
    FillBitmapChild &fill_bitmap_child;
    Route &route;

    Adapter(State &s, std::uint32_t *c, Trace<State> *t,
            CacheChild &cc, AllocTableChild &atc, ChannelChild &chc,
            LoopingChild &lc, TrackerChild &tc, PlatformChild &pc, FillBitmapChild &fbc, Route &rt)
        : Port<State>(s, c, t, {}), cache_child(cc), alloc_table_child(atc), channel_child(chc),
          looping_child(lc), tracker_child(tc), platform_child(pc), fill_bitmap_child(fbc), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_val() const { return this->gp[esp]; }
    bool df_set() const { return (this->s.other_flags & 0x400u) != 0u; }

    void push_ecx() { this->push(0x127ee0u, this->gp[ecx]); }
    bool push_ebx_zero_and_is_zero(std::uint32_t refcnt) {
        this->push(0x127ee6u, this->gp[ebx]);
        this->gp[ebx] = this->flags.logic(this->gp[ebx] ^ this->gp[ebx], 4);
        this->flags.minus(refcnt, this->gp[ebx], 4);
        return this->flags.zf;
    }
    std::uint32_t compute_state_alloc(
        std::uint32_t base, std::uint32_t off, std::uint32_t bytes,
        std::uint32_t &alloc_bytes, std::uint32_t &new_off) {
        this->gp[ecx] = base + off;
        this->push(0x127effu, this->gp[ebp]);
        this->push(0x127f00u, this->gp[esi]);
        this->gp[esi] = this->flags.logic((this->gp[ecx] + 3u) & 0xfffffffcu, 4);
        this->gp[eax] = this->flags.minus(this->gp[esi], this->gp[ecx], 4);
        this->gp[eax] = this->flags.plus(this->gp[eax], bytes, 4);
        this->push(0x127f10u, this->gp[edi]);
        this->gp[edx] = this->flags.plus(off, this->gp[eax], 4);
        alloc_bytes = this->gp[eax];
        new_off = this->gp[edx];
        return this->gp[esi];
    }
    void prepare_account1_call(std::uint32_t tag) {
        this->push(0x127f17u, tag);
        this->gp[edi] = 4u;
        this->gp[eax] = this->gp[esp] + 0x14u;
    }
    void call_account1(std::uint32_t target) {
        this->call_routed(route, 0x127f2bu, 0x127f30u, target);
    }
    std::uint32_t setup_stosd(std::uint32_t dst, std::uint32_t dwords) {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[ecx] = dwords;
        this->gp[edi] = dst;
        return this->gp[edi];
    }
    std::uint32_t step_stosd(std::uint32_t dst, std::uint32_t step) {
        this->gp[edi] = dst + step;
        --this->gp[ecx];
        return this->gp[edi];
    }
    void call_cache_init(std::uint32_t target) {
        this->call(0x127f48u, 0x127f4du, target, cache_child);
    }
    void zero_xmm0() { this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]); }
    void load_xmm1_and_neg1_ecx(std::uint32_t bits) {
        this->s.xmm[1] = _mm_set_ss(std::bit_cast<float>(bits));
        this->gp[ecx] = this->flags.logic(this->gp[ecx] | 0xffffffffu, 4);
    }
    void push_voice_stride(std::uint32_t stride) { this->push(0x127f76u, stride); }
    std::uint32_t call_alloc_voice_table(std::uint32_t name, std::uint32_t count, std::uint32_t target) {
        this->push(0x127f91u, name);
        this->gp[eax] = count;
        this->call(0x127f9bu, 0x127fa0u, target, alloc_table_child);
        return this->gp[eax];
    }
    std::uint32_t compute_pool_alloc(
        std::uint32_t vtable, std::uint32_t base, std::uint32_t off, std::uint32_t bytes,
        std::uint32_t &alloc_bytes, std::uint32_t &new_off) {
        this->gp[ecx] = this->flags.plus(base, off, 4);
        this->gp[esi] = vtable;
        this->gp[ebp] = this->flags.logic((this->gp[ecx] + 3u) & 0xfffffffcu, 4);
        this->gp[eax] = this->flags.minus(this->gp[ebp], this->gp[ecx], 4);
        this->gp[eax] = this->flags.plus(this->gp[eax], bytes, 4);
        this->gp[edx] = this->flags.plus(off, this->gp[eax], 4);
        alloc_bytes = this->gp[eax];
        new_off = this->gp[edx];
        return this->gp[ebp];
    }
    void prepare_account2_call(std::uint32_t tag) {
        this->push(0x127fc5u, tag);
        this->gp[edi] = 4u;
        this->gp[eax] = this->gp[esp] + 0x14u;
    }
    void call_account2(std::uint32_t target) {
        this->call_routed(route, 0x127fdfu, 0x127fe4u, target);
    }
    bool is_nonzero_cmp_ebx(std::uint32_t v) {
        this->flags.minus(v, this->gp[ebx], 4);
        return !this->flags.zf;
    }
    void call_reset_table(std::uint32_t target) {
        this->call_routed(route, 0x127ffeu, 0x128003u, target);
    }
    std::uint32_t setup_stosd_pool(std::uint32_t dst, std::uint32_t dwords) {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[ecx] = dwords;
        return dst;
    }
    bool call_subinit(unsigned idx, std::uint32_t target) {
        if (idx == 0u) this->call(0x128012u, 0x128017u, target, channel_child);
        else if (idx == 1u) this->call(0x12801fu, 0x128024u, target, looping_child);
        else this->call(0x12802cu, 0x128031u, target, tracker_child);
        this->flags.logic((this->gp[eax] & 0xffu) & (this->gp[eax] & 0xffu), 1);
        return !this->flags.zf;
    }
    bool call_platform_init(std::uint32_t cfg, std::uint32_t target) {
        this->gp[eax] = cfg;
        this->call(0x12803eu, 0x128043u, target, platform_child);
        this->flags.logic((this->gp[eax] & 0xffu) & (this->gp[eax] & 0xffu), 1);
        return !this->flags.zf;
    }
    bool call_hardware_init(std::uint32_t cfg, std::uint32_t target) {
        this->push(0x12804bu, cfg);
        this->call_routed(route, 0x128050u, 0x128055u, target);
        this->flags.logic((this->gp[eax] & 0xffu) & (this->gp[eax] & 0xffu), 1);
        return !this->flags.zf;
    }
    void call_fill_bitmap_a(std::uint32_t dst, std::uint32_t bits, std::uint32_t target) {
        this->gp[edx] = dst;
        const std::uint32_t al = this->flags.logic((this->gp[eax] ^ this->gp[eax]) & 0xffu, 1);
        this->gp[eax] = (this->gp[eax] & ~0xffu) | (al & 0xffu);
        this->gp[ecx] = bits;
        this->gp[edi] = this->flags.logic(this->gp[edi] ^ this->gp[edi], 4);
        this->call(0x12806fu, 0x128074u, target, fill_bitmap_child);
    }
    void call_fill_bitmap_b(std::uint32_t dst, std::uint32_t bits, std::uint32_t target) {
        this->gp[edx] = dst;
        const std::uint32_t al = this->flags.logic((this->gp[eax] ^ this->gp[eax]) & 0xffu, 1);
        this->gp[eax] = (this->gp[eax] & ~0xffu) | (al & 0xffu);
        this->gp[ecx] = bits;
        this->call(0x12807eu, 0x128083u, target, fill_bitmap_child);
    }
    std::uint32_t init_group_loop(std::uint32_t arr) {
        this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4);
        this->gp[ebp] = arr;
        return this->gp[ebp];
    }
    std::uint16_t add_u16_and_zero_esi(std::uint16_t cur, std::uint16_t add) {
        const std::uint16_t res = std::uint16_t(this->flags.plus(cur, add, 2));
        this->gp[esi] = this->flags.logic(this->gp[esi] ^ this->gp[esi], 4);
        return res;
    }
    bool is_positive_i16(std::uint16_t v) {
        this->flags.minus(v, this->gp[ebx] & 0xffffu, 2);
        return !(this->flags.zf || (this->flags.sf != this->flags.of));
    }
    std::uint32_t compute_slot_offset(std::uint32_t slot_idx) {
        this->gp[eax] = std::uint32_t(std::int32_t(std::int16_t(std::uint16_t(slot_idx))));
        this->gp[ecx] = this->gp[eax] + this->gp[eax] * 8u;
        return this->gp[ecx];
    }
    std::uint32_t compute_slot_ptr_and_inc_idx(std::uint32_t pool_base, std::uint32_t stride_off, std::uint32_t &slot_idx) {
        this->gp[eax] = pool_base + stride_off * 4u;
        this->gp[ecx] = this->flags.logic(this->gp[ecx] | 0xffffffffu, 4);
        this->gp[edi] = this->flags.increment(slot_idx, 4, false);
        slot_idx = this->gp[edi];
        return this->gp[eax];
    }
    std::uint32_t inc_esi() {
        this->gp[esi] = this->flags.increment(this->gp[esi], 4, false);
        return this->gp[esi];
    }
    bool is_signed_lt_i16(std::uint16_t a, std::uint16_t b) {
        this->flags.minus(a, b, 2);
        return this->flags.sf != this->flags.of;
    }
    bool advance_group_loop(std::uint32_t &group, std::uint32_t &group_ptr) {
        this->gp[edx] = this->flags.increment(group, 4, false);
        group = this->gp[edx];
        this->gp[ebp] = this->flags.plus(group_ptr, 2u, 4);
        group_ptr = this->gp[ebp];
        this->flags.minus(group & 0xffffu, 3u, 2);
        return this->flags.sf != this->flags.of;
    }
    void pop_full_regs() {
        this->gp[edi] = this->pop(0x1280f9u);
        this->gp[esi] = this->pop(0x1280fau);
        this->gp[ebp] = this->pop(0x1280fbu);
    }
    std::uint32_t inc32(std::uint32_t v) { return this->flags.increment(v, 4, false); }
    void finish_short() {
        this->gp[ebx] = this->pop(0x128102u);
        this->gp[ecx] = this->pop(0x128103u);
        this->ret(0x128104u, 0u);
        this->publish(0x128104u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case refcount_init_read:
        case arena1_base_read:
        case sound_state_reload_f:
        case channel_pool_slot_read:
        case sound_state_final_read: this->gp[eax] = v; break;
        case group_count_add_read: this->gp[eax] = (this->gp[eax] & ~0xffffu) | (v & 0xffffu); break;
        case arena1_offset_read:
        case arena2_offset_read: this->gp[edx] = v; break;
        case arena2_base_read: this->gp[ecx] = v; break;
        case channel_pool_reload: this->gp[edi] = v; break;
        case sound_state_bitmap_read:
        case sound_state_group_read: this->gp[esi] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::startup_sound_initialize_storage::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class CacheChild, class AllocTableChild, class ChannelChild,
         class LoopingChild, class TrackerChild, class PlatformChild, class FillBitmapChild, class Route>
bool bridge(State &s, Reference reference, CacheChild cache_child, AllocTableChild alloc_table_child,
            ChannelChild channel_child, LoopingChild looping_child, TrackerChild tracker_child,
            PlatformChild platform_child, FillBitmapChild fill_bitmap_child, Route route) {
    return run_owner(s, 0x127ee0u, 0x128104u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, CacheChild, AllocTableChild, ChannelChild,
                           LoopingChild, TrackerChild, PlatformChild, FillBitmapChild, Route>(
                v, c, t, cache_child, alloc_table_child, channel_child,
                looping_child, tracker_child, platform_child, fill_bitmap_child, route);
        });
}
} // namespace halo2::native_startup_sound_initialize_storage_detail
