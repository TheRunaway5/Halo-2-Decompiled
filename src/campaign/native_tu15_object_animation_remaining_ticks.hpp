#pragma once
// Boundary adapter for object animation remaining ticks query, 10F510
// (native_tu15_object_animation_remaining_ticks_systems.hpp).
// ABI: ECX = object_handle -> EAX = clamped remaining ticks (RET 0).
// HALO2_REFERENCE_OBJECT_ANIMATION_REMAINING_TICKS=1 restores the translated body.
// HALO2_VERIFY_OBJECT_ANIMATION_REMAINING_TICKS=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/native_tu15_object_animation_remaining_ticks_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/physics_contact_runtime_internal.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_object_animation_remaining_ticks_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_object_animation_remaining_ticks;
using Access = logic::object_animation_remaining_ticks::Access;
using Outcome = logic::object_animation_remaining_ticks::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_OBJECT_ANIMATION_REMAINING_TICKS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_OBJECT_ANIMATION_REMAINING_TICKS"); return v; }
enum Branch : unsigned {
    invalid_handle_return,
    wrong_object_type,
    no_animation_manager,
    no_anim_graph,
    no_anim_state,
    no_anim_index,
    computed_no_post_state,
    computed_no_post_index,
    computed_with_elapsed,
    branch_count,
};
static_assert(unsigned(Outcome::computed_with_elapsed) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Object animation remaining ticks"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t scalar_bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }

inline constexpr std::uint32_t sites[]{
    0x10f521u, // table_ptr_read
    0x10f531u, // table_data_read
    0x10f537u, // header_type_read
    0x10f544u, // header_object_read
    0x10f548u, // anim_offset_check_read
    0x10f551u, // anim_offset_load_read
    0x10f55au, // anim_graph_check_read
    0x10f55fu, // anim_state_check_read
    0x10f563u, // anim_index_check_read
    0x10f570u, // post_state_check_read
    0x10f575u, // frame_period_read
    0x10f57fu, // post_index_check_read
    0x10f585u, // current_frame_read
    0x10f58eu, // def_frame_count_read
    0x10f59eu, // ticks_per_second_read
    0x10f5a6u, // local_float_spill_write
    0x10f5acu, // local_float_spill_read
    0x10f5b0u, // local_int_spill_write
    0x10f5b4u, // local_int_spill_read
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::local_int_spill_read) + 1u);

template<class State, class Route> struct Adapter : Port<State> {
    Route route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }
    std::uint32_t object_handle() const { return this->gp[ecx]; }
    std::uint32_t post_anim_manager() const { return this->gp[esi]; }
    std::uint32_t anim_definition() const { return this->gp[eax]; }

    void prologue() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->push(0x10f513u, this->gp[edi]);
        this->gp[edi] = this->flags.logic(this->gp[edi] | logic::invalid_handle, 4);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
    }

    bool is_invalid_handle(std::uint32_t handle) {
        this->flags.minus(handle, this->gp[edi], 4);
        return this->flags.zf;
    }

    std::uint32_t entry_offset(std::uint32_t handle) {
        std::uint32_t idx = this->flags.logic(handle & logic::handle_index_mask, 4);
        idx = idx + idx * 2u;
        this->gp[ecx] = idx;
        return idx;
    }

    void push_esi() {
        this->push(0x10f530u, this->gp[esi]);
    }

    std::uint32_t scale_entry_offset(std::uint32_t entry_off) {
        const std::uint32_t byte_off = this->flags.shift(entry_off, 2u, 4);
        this->gp[ecx] = byte_off;
        return byte_off;
    }

    bool is_scenery_type(std::uint8_t object_type) {
        this->flags.minus(object_type, logic::scenery_object_type, 1);
        if (!this->flags.zf) return false;
        this->gp[edx] = this->gp[esi];
        return true;
    }

    bool is_invalid16(std::uint16_t value) {
        this->flags.minus(value, this->gp[edi] & 0xffffu, 2);
        return this->flags.zf;
    }

    std::uint32_t resolve_anim_manager(std::uint32_t object_ptr, std::uint16_t raw_off) {
        const std::uint32_t sext = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(raw_off)));
        this->gp[esi] = this->flags.plus(sext, object_ptr, 4);
        return this->gp[esi];
    }

    bool is_invalid32(std::uint32_t value) {
        this->flags.minus(value, this->gp[edi], 4);
        return this->flags.zf;
    }

    void call_anim_definition_query(std::uint32_t anim_mgr, std::uint32_t target) {
        this->gp[ecx] = anim_mgr;
        this->call_routed(route, 0x10f56bu, 0x10f570u, target);
    }

    bool check_post_state_invalid(std::uint32_t post_state) {
        this->flags.minus(post_state, this->gp[edi], 4);
        return this->flags.zf;
    }

    void zero_elapsed_time() {
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
    }

    void set_frame_period(std::uint32_t bits) {
        this->s.xmm[1] = scalar(bits);
    }

    bool check_post_index_invalid(std::uint16_t post_index) {
        this->flags.minus(post_index, this->gp[edi] & 0xffffu, 2);
        return this->flags.zf;
    }

    void compute_elapsed_time(std::uint32_t cur_frame_bits) {
        this->s.xmm[0] = scalar(cur_frame_bits);
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], this->s.xmm[1]);
    }

    void begin_remaining_time(std::uint16_t frame_count_raw) {
        const std::int32_t signed_count = std::int32_t(std::bit_cast<std::int16_t>(frame_count_raw));
        this->gp[eax] = std::uint32_t(signed_count);
        this->s.xmm[2] = _mm_cvtsi32_ss(this->s.xmm[2], signed_count);
        this->s.xmm[2] = _mm_mul_ss(this->s.xmm[2], this->s.xmm[1]);
        this->s.xmm[2] = _mm_sub_ss(this->s.xmm[2], this->s.xmm[0]);
    }

    std::uint32_t finish_remaining_ticks_float(std::uint32_t tps_bits) {
        this->s.xmm[2] = _mm_mul_ss(this->s.xmm[2], scalar(tps_bits));
        return scalar_bits(this->s.xmm[2]);
    }

    std::uint32_t x87_round_to_int(std::uint32_t float_bits) {
        this->s.fp.push(physics_step_detail::ext(physics_step_detail::f(float_bits)));
        this->s.fp.status &= ~0x200u;
        return physics_contact_runtime_detail::integer_spill(this->s.fp.st(0), this->s.fp.status);
    }

    void apply_lead_and_clamp(std::uint16_t rounded_ticks_raw) {
        std::uint32_t ticks = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(rounded_ticks_raw)));
        ticks = this->flags.plus(ticks, logic::lead_tick_adjustment, 4);
        std::uint32_t mask = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        this->flags.logic(ticks & ticks, 4);
        mask = (this->flags.zf || (this->flags.sf != this->flags.of)) ? 1u : 0u;
        mask = this->flags.increment(mask, 4, true);
        this->gp[ecx] = mask;
        this->gp[eax] = this->flags.logic(ticks & mask, 4);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == table_ptr_read) this->gp[edx] = value;
        else if (a == table_data_read) this->gp[esi] = value;
        else if (a == header_object_read) this->gp[ecx] = value;
        else if (a == anim_offset_load_read)
            this->gp[esi] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(value))));
        else if (a == def_frame_count_read)
            this->gp[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(value))));
        else if (a == local_int_spill_read)
            this->gp[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(value))));
    }

    void stored(Access a, std::uint32_t, std::uint32_t) {
        if (a == Access::local_int_spill_write) this->s.fp.pop();
    }

    void finish(bool pop_esi_reg) {
        if (pop_esi_reg) this->gp[esi] = this->pop(0x10f5c6u);
        this->gp[edi] = this->pop(0x10f5c7u);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x10f5cbu, 0u);
        this->publish(0x10f5cbu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::object_animation_remaining_ticks::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x10f510u, 0x10f5cbu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route>(v, c, t, route);
        });
}
} // namespace halo2::native_object_animation_remaining_ticks_detail
