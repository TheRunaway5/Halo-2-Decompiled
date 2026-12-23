#pragma once
// Boundary adapter for unlinking an event node from a doubly-linked handle list, 177FA0.
#include "rendering/effects/native_tu15_effect_particle_frame_unlink_event_list_node_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_effect_particle_frame_unlink_event_list_node_detail {
using native_object_tick_detail::Trace;
using native_object_tick_detail::sx16;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_effect_particle_frame_unlink_event_list_node;
using Access = logic::effect_particle_frame_unlink_event_list_node::Access;
using Outcome = logic::effect_particle_frame_unlink_event_list_node::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_EFFECT_PARTICLE_FRAME_UNLINK_EVENT_LIST_NODE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_EFFECT_PARTICLE_FRAME_UNLINK_EVENT_LIST_NODE"); return v; }
enum Branch : unsigned { sole_node, head_only, tail_only, middle_node, branch_count };
static_assert(unsigned(Outcome::middle_node) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Effect particle frame unlink_event_list_node"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x177fa3u, 0x177fa9u, 0x177fc1u, 0x177fc9u, 0x177fd3u, 0x177fdeu,
    0x177fe5u, 0x177fecu, 0x177fefu, 0x177ffau,
    0x177ffeu, 0x178002u, 0x178005u,
    0x178007u, 0x17800bu, 0x17800fu, 0x178012u,
    0x178016u, 0x178019u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::clear_prev_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::table_ptr_r:
        case Access::node_next_for_prev_r: this->gp[edi] = v; break;
        case Access::data_ptr_r:
        case Access::data_ptr_again_r: this->gp[esi] = v; break;
        case Access::node_salt_r: this->gp[eax] = sx16(v); break;
        case Access::node_next_r:
        case Access::node_prev_r:
        case Access::head_next_r:
        case Access::tail_ptr_arg_r: this->gp[eax] = v; break;
        case Access::node_prev_for_next_r: this->gp[ebp] = v; break;
        case Access::tail_prev_r: this->gp[edx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}
    void enter() {
        this->push(0x177fa0u, this->gp[ebp]);
        this->push(0x177fa1u, this->gp[esi]);
        this->push(0x177fa2u, this->gp[edi]);
    }
    std::uint32_t node_ptr() const { return this->gp[ecx]; }
    std::uint32_t head_ptr() const { return this->gp[ebx]; }
    std::uint32_t tail_ptr_arg_addr() const { return this->gp[esp] + 0x10u; }
    std::uint32_t compute_node_index(std::uint32_t node, std::uint32_t data) {
        this->gp[edx] = node;
        this->gp[edx] = this->flags.minus(this->gp[edx], data, 4);
        this->gp[eax] = logic::kStrideDivisorMagic;
        const std::int64_t x = std::int64_t(static_cast<std::int32_t>(this->gp[eax]))
                             * static_cast<std::int32_t>(this->gp[edx]);
        this->gp[eax] = std::uint32_t(x);
        this->gp[edx] = std::uint32_t(std::uint64_t(x) >> 32u);
        this->flags.cf = this->flags.of = (x != std::int64_t(static_cast<std::int32_t>(this->gp[eax])));
        this->gp[edx] = this->flags.right(this->gp[edx], 4u, 4, true);
        this->gp[eax] = this->gp[edx];
        this->gp[eax] = this->flags.right(this->gp[eax], 0x1fu, 4, false);
        this->gp[edx] = this->flags.plus(this->gp[edx], this->gp[eax], 4);
        return this->gp[edx];
    }
    std::uint32_t pack_handle(std::uint32_t slot_idx, std::uint16_t salt) {
        this->gp[eax] = this->flags.shift(sx16(salt), 16u, 4);
        this->gp[edx] = this->flags.logic(slot_idx | this->gp[eax], 4);
        return this->gp[edx];
    }
    bool has_valid_next(std::uint32_t next_h) {
        this->gp[ebp] = this->flags.logic(this->gp[ebp] | logic::kInvalidHandle, 4);
        this->flags.minus(next_h, this->gp[ebp], 4);
        return !this->flags.zf;
    }
    std::uint32_t scale_handle_index(std::uint32_t handle) {
        this->gp[eax] = this->flags.logic(handle & 0xffffu, 4);
        this->gp[eax] = this->flags.product(this->gp[eax], logic::kEventDatumStride);
        return this->gp[eax];
    }
    void restore_sentinel() {
        this->gp[ebp] = this->flags.logic(this->gp[ebp] | logic::kInvalidHandle, 4);
    }
    bool has_valid_prev(std::uint32_t prev_h) {
        this->flags.minus(prev_h, this->gp[ebp], 4);
        return !this->flags.zf;
    }
    bool matches_handle(std::uint32_t cur, std::uint32_t handle) {
        this->flags.minus(cur, handle, 4);
        return this->flags.zf;
    }
    void pop_edi_esi() {
        this->gp[edi] = this->pop(0x178014u);
        this->gp[esi] = this->pop(0x178015u);
    }
    void finish() {
        this->gp[ebp] = this->pop(0x17801cu);
        this->ret(0x17801du, 4u);
        this->publish(0x17801du);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::effect_particle_frame_unlink_event_list_node::run(memory, *this)));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x177fa0u, 0x17801du, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_effect_particle_frame_unlink_event_list_node_detail
