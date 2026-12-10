#pragma once
// Boundary adapter for sound startup mixbin stream allocator, 2275A0
// (native_tu15_sound_startup_alloc_mixbin_stream_systems.hpp).
// ABI: ECX = flags, stdcall [esp+4] = mixbin_id -> AX = slot index or -1, RET 4.
// HALO2_REFERENCE_SOUND_STARTUP_ALLOC_MIXBIN_STREAM=1 restores the translated body.
// HALO2_VERIFY_SOUND_STARTUP_ALLOC_MIXBIN_STREAM=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_startup_alloc_mixbin_stream_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_sound_startup_alloc_mixbin_stream_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_startup_alloc_mixbin_stream;
using Access = logic::sound_startup_alloc_mixbin_stream::Access;
using Outcome = logic::sound_startup_alloc_mixbin_stream::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_STARTUP_ALLOC_MIXBIN_STREAM"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_STARTUP_ALLOC_MIXBIN_STREAM"); return v; }
enum Branch : unsigned {
    slots_full,
    primary_only,
    secondary_failed,
    secondary_unplayed,
    secondary_played,
    branch_count,
};
static_assert(unsigned(Outcome::secondary_played) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound startup alloc mixbin stream"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x2275a6u, 0x2275afu, 0x2275bau, 0x2275ccu, 0x2275d9u,
    0x2275dfu, 0x2275e3u, 0x2275e9u, 0x2275f4u, 0x2275fau,
    0x227601u, 0x227605u, 0x22760cu, 0x22761du, 0x227625u, 0x22762du,
    0x22763eu, 0x227647u,
    0x227653u, 0x227657u, 0x22765bu, 0x227663u, 0x227667u, 0x22766fu,
    0x227673u, 0x22767eu, 0x227685u, 0x227690u, 0x227697u, 0x2276a2u,
    0x2276a9u, 0x2276adu, 0x2276bau,
    0x2276cdu, 0x2276d1u,
    0x2276deu, 0x2276e2u, 0x2276e6u, 0x2276eau, 0x2276eeu, 0x227704u,
    0x227708u, 0x22770du, 0x227713u, 0x227721u, 0x227729u,
    0x22773au,
    0x227746u, 0x22774eu, 0x227752u, 0x22775au, 0x22775eu, 0x227766u,
    0x22776au, 0x227772u, 0x227776u, 0x22777eu, 0x227782u, 0x227786u,
    0x227793u, 0x227795u, 0x2277a4u, 0x2277abu, 0x2277beu, 0x2277c9u,
    0x2277dbu, 0x2277e7u, 0x2277e7u, 0x2277f5u, 0x2277f8u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::return_slot_pri_read) + 1u);

template<class State, class Route> struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_val() const { return this->gp[esp]; }

    void sub_frame(std::uint32_t frame) {
        this->gp[esp] = this->flags.minus(this->gp[esp], frame, 4);
    }
    void push_esi_and_clear() {
        this->push(0x2275acu, this->gp[esi]);
        this->gp[esi] = this->flags.logic(this->gp[esi] ^ this->gp[esi], 4);
    }
    bool check_slot_capacity(std::uint16_t slot_idx, std::uint16_t limit) {
        this->gp[eax] = this->flags.logic(this->gp[eax] | 0xffffffffu, 4);
        this->flags.minus(slot_idx, limit, 2);
        return this->flags.sf != this->flags.of;
    }
    std::uint8_t push_ebx_and_extract_play_bit() {
        this->push(0x2275c4u, this->gp[ebx]);
        this->gp[ebx] = (this->gp[ebx] & ~0xffu) | (this->gp[ecx] & 0xffu);
        this->gp[ecx] = this->flags.right(this->gp[ecx], 1u, 4, false);
        const std::uint8_t bit = std::uint8_t(this->flags.logic(std::uint8_t(this->gp[ecx] & 0xffu) & 1u, 1) & 0xffu);
        this->gp[ecx] = (this->gp[ecx] & ~0xffu) | bit;
        return bit;
    }
    std::uint32_t compute_slot_offset(std::uint16_t slot_idx, std::uint32_t stride) {
        this->gp[ecx] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(slot_idx)));
        this->gp[eax] = this->gp[esi] + 1u;
        this->gp[ecx] = this->flags.product(this->gp[ecx], stride);
        return this->gp[ecx];
    }
    void clear_eax() {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
    }
    void push_ebp_edi() {
        this->push(0x2275e7u, this->gp[ebp]);
        this->push(0x2275e8u, this->gp[edi]);
    }
    std::uint32_t set_slot_ptr(std::uint32_t hw, std::uint32_t byte_off, std::uint32_t array_off) {
        this->gp[edi] = hw + byte_off + array_off;
        return this->gp[edi];
    }
    void zero_ebp_and_push0_pri() {
        this->gp[ebp] = this->flags.logic(this->gp[ebp] ^ this->gp[ebp], 4);
        this->push(0x22760bu, this->gp[ebp]);
    }
    std::uint32_t push_create_pri_args(std::uint32_t slot_ptr, std::uint32_t pri_off, std::uint32_t ds) {
        this->gp[esi] = slot_ptr + pri_off;
        this->push(0x227613u, this->gp[esi]);
        this->gp[eax] = this->gp[esp] + 0x28u;
        this->push(0x227618u, this->gp[eax]);
        this->push(0x227619u, ds);
        const std::uint8_t bl = std::uint8_t(this->flags.logic(std::uint8_t(this->gp[ebx] & 0xffu) & 1u, 1) & 0xffu);
        this->gp[ebx] = (this->gp[ebx] & ~0xffu) | bl;
        return this->gp[esi];
    }
    bool call_create_primary(std::uint32_t target) {
        this->call_routed(route, 0x227631u, 0x227636u, target);
        this->flags.logic(this->gp[eax] & this->gp[eax], 4);
        return this->flags.sf == this->flags.of;
    }
    void call_set_volume_zero(std::uint32_t buf, std::uint32_t target) {
        this->push(0x227640u, this->gp[ebp]);
        this->push(0x227641u, buf);
        this->call_routed(route, 0x227642u, 0x227647u, target);
    }
    std::uint32_t push_pri_mixbins_args(std::uint32_t buf) {
        this->gp[eax] = this->gp[esp] + 0x18u;
        this->push(0x22764du, this->gp[eax]);
        this->gp[edx] = this->gp[esp] + 0x64u;
        this->push(0x227652u, buf);
        return this->gp[edx];
    }
    void call_set_pri_mixbins(std::uint32_t target) {
        this->call_routed(route, 0x2276b5u, 0x2276bau, target);
    }
    void call_play_primary(std::uint32_t buf, std::uint32_t target) {
        this->push(0x2276bcu, this->gp[ebp]);
        this->push(0x2276bdu, this->gp[ebp]);
        this->push(0x2276beu, this->gp[ebp]);
        this->push(0x2276bfu, buf);
        this->call_routed(route, 0x2276c0u, 0x2276c5u, target);
    }
    bool wants_secondary() {
        const std::uint8_t bl = std::uint8_t(this->gp[ebx] & 0xffu);
        this->flags.logic(bl & bl, 1);
        return !this->flags.zf;
    }
    void prep_sec_neg_cl(std::uint8_t play_bit) {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[ecx] = (this->gp[ecx] & ~0xffu) | play_bit;
        const std::uint8_t neg = std::uint8_t(this->flags.minus(0u, play_bit, 1) & 0xffu);
        this->gp[ecx] = (this->gp[ecx] & ~0xffu) | neg;
    }
    std::uint32_t push0_and_compute_sec_flags() {
        this->push(0x2276f2u, this->gp[ebp]);
        this->gp[ecx] = this->flags.borrow(this->gp[ecx], this->gp[ecx], 4);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] & 0x80000u, 4);
        this->gp[ecx] = this->flags.plus(this->gp[ecx], 0x80000u, 4);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] | 0x10u, 4);
        return this->gp[ecx];
    }
    std::uint32_t push_create_sec_args(std::uint32_t slot_ptr, std::uint32_t sec_off, std::uint32_t ds) {
        this->gp[esi] = slot_ptr + sec_off;
        this->push(0x22771au, this->gp[esi]);
        this->gp[ecx] = this->gp[esp] + 0x50u;
        this->push(0x22771fu, this->gp[ecx]);
        this->push(0x227720u, ds);
        return this->gp[esi];
    }
    bool call_create_secondary(std::uint32_t target) {
        this->call_routed(route, 0x22772du, 0x227732u, target);
        this->flags.logic(this->gp[eax] & this->gp[eax], 4);
        return this->flags.sf == this->flags.of;
    }
    std::uint32_t push_sec_mixbins_args(std::uint32_t buf) {
        this->gp[eax] = this->gp[esp] + 0x18u;
        this->push(0x227740u, this->gp[eax]);
        this->gp[edx] = this->gp[esp] + 0x24u;
        this->push(0x227745u, buf);
        return this->gp[edx];
    }
    void call_set_sec_mixbins(std::uint32_t target) {
        this->call_routed(route, 0x22778eu, 0x227793u, target);
    }
    void push_min_dist_args(std::uint32_t buf, std::uint32_t max_f) {
        this->push(0x22779cu, 1u);
        this->push(0x22779eu, max_f);
        this->push(0x2277a3u, buf);
    }
    void call_set_min_dist(std::uint32_t target) {
        this->call_routed(route, 0x2277a6u, 0x2277abu, target);
    }
    void call_set_max_dist(std::uint32_t buf, std::uint32_t max_f, std::uint32_t target) {
        this->push(0x2277adu, 1u);
        this->push(0x2277afu, max_f);
        this->push(0x2277b4u, buf);
        this->call_routed(route, 0x2277b5u, 0x2277bau, target);
    }
    bool wants_secondary_play(std::uint8_t play_bit) {
        this->flags.logic(play_bit & play_bit, 1);
        return !this->flags.zf;
    }
    void call_play_secondary(std::uint32_t buf, std::uint32_t target) {
        this->push(0x2277c0u, this->gp[ebp]);
        this->push(0x2277c1u, this->gp[ebp]);
        this->push(0x2277c2u, this->gp[ebp]);
        this->push(0x2277c3u, buf);
        this->call_routed(route, 0x2277c4u, 0x2277c9u, target);
    }
    void finish_normal_sec(std::uint16_t, std::uint32_t frame, std::uint32_t pop_bytes) {
        this->gp[edi] = this->pop(0x2277ceu);
        this->gp[ebp] = this->pop(0x2277cfu);
        this->gp[ebx] = this->pop(0x2277d0u);
        this->gp[esi] = this->pop(0x2277d1u);
        this->gp[esp] = this->flags.plus(this->gp[esp], frame, 4);
        this->ret(0x2277d8u, pop_bytes);
        this->publish(0x2277d8u);
    }
    void rollback_pop_and_neg1() {
        this->gp[edi] = this->pop(0x2277e1u);
        this->gp[ebp] = this->pop(0x2277e2u);
        this->gp[ebx] = this->pop(0x2277e3u);
        this->gp[eax] = this->flags.logic(this->gp[eax] | 0xffffffffu, 4);
    }
    std::uint16_t dec16(std::uint16_t v) {
        return std::uint16_t(this->flags.increment(v, 2, true));
    }
    void finish_rollback(std::uint32_t frame, std::uint32_t pop_bytes) {
        this->gp[esi] = this->pop(0x2277ebu);
        this->gp[esp] = this->flags.plus(this->gp[esp], frame, 4);
        this->ret(0x2277f2u, pop_bytes);
        this->publish(0x2277f2u);
    }
    void finish_normal_alt(std::uint16_t, std::uint32_t frame, std::uint32_t pop_bytes) {
        this->gp[edi] = this->pop(0x2277fdu);
        this->gp[ebp] = this->pop(0x2277feu);
        this->gp[ebx] = this->pop(0x2277ffu);
        finish_full(frame, pop_bytes);
    }
    void finish_full(std::uint32_t frame, std::uint32_t pop_bytes) {
        this->gp[esi] = this->pop(0x227800u);
        this->gp[esp] = this->flags.plus(this->gp[esp], frame, 4);
        this->ret(0x227807u, pop_bytes);
        this->publish(0x227807u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case hw_state_ptr_read:
        case dsound_ptr_pri_read:
        case pri_buf_play_read:
        case arg_mixbin_id_sec_read:
        case arg_mixbin_id_store_read:
        case sec_buf_play_read: this->gp[edx] = v; break;
        case mixbin_count_read: this->gp[esi] = (this->gp[esi] & ~0xffffu) | (v & 0xffffu); break;
        case arg_mixbin_id_pri_read:
        case pri_buf_vol_read:
        case pri_buf_mix_read:
        case sec_buf_mix_read:
        case sec_buf_maxdist_read:
        case hw_state_rollback_read: this->gp[ecx] = v; break;
        case saved_play_bit_read: this->gp[ebx] = (this->gp[ebx] & ~0xffu) | (v & 0xffu); break;
        case hw_state_sec_read:
        case dsound_ptr_sec_read:
        case sec_buf_mindist_read: this->gp[eax] = v; break;
        case return_slot_sec_read:
        case return_slot_pri_read: this->gp[eax] = (this->gp[eax] & ~0xffffu) | (v & 0xffffu); break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_startup_alloc_mixbin_stream::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x2275a0u, 0x227807u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_startup_alloc_mixbin_stream_detail
