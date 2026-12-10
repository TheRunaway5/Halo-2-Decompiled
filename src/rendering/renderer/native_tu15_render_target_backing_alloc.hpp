#pragma once
// Boundary adapter for render target backing store allocator, 1DAF0
// (native_tu15_render_target_backing_alloc_systems.hpp).
// ABI: EBX = height, stdcall (slot, width, linear_flag, fmt_flag) -> AL = 1/0 (RET 16).
// Direct calls: run_2db4ca, run_1df00.
// HALO2_REFERENCE_RENDER_TARGET_BACKING_ALLOC=1 restores the translated body.
// HALO2_VERIFY_RENDER_TARGET_BACKING_ALLOC=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/renderer/native_tu15_render_target_backing_alloc_systems.hpp"

namespace halo2::native_render_target_backing_alloc_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_render_target_backing_alloc;
using Access = logic::render_target_backing_alloc::Access;
using Outcome = logic::render_target_backing_alloc::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RENDER_TARGET_BACKING_ALLOC"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RENDER_TARGET_BACKING_ALLOC"); return v; }
enum Branch : unsigned {
    heap_exhausted,
    allocated_zero_addr,
    allocated_and_protected,
    branch_count,
};
static_assert(unsigned(Outcome::allocated_and_protected) == Branch::allocated_and_protected);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Render target backing alloc"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1daf0u, 0x1daf6u, 0x1dafeu, 0x1db25u, 0x1db30u, 0x1db4bu, 0x1db55u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::slot_arg_read) + 1u);

template<class State, class ProtectChild, class ConfigChild>
struct Adapter : Port<State> {
    ProtectChild &protect_child;
    ConfigChild &config_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, ProtectChild &pc, ConfigChild &cc)
        : Port<State>(s, c, t, {}), protect_child(pc), config_child(cc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }

    void push_ebp() { this->push(0x1dafdu, this->gp[ebp]); }

    std::uint32_t compute_aligned_alloc(std::uint32_t heap_idx, std::uint32_t top, std::uint32_t width) {
        auto &gp = this->gp;
        gp[ecx] = logic::pitch_align_add + width;
        gp[ecx] = this->flags.logic(gp[ecx] & logic::pitch_align_mask, 4);
        gp[ecx] = this->flags.product(gp[ecx], gp[ebx]);
        this->push(0x1db0bu, gp[esi]);
        this->push(0x1db0cu, gp[edi]);
        gp[ecx] = logic::page_align_add + gp[ecx] * 4u;
        gp[edi] = logic::heap_top_array + heap_idx * 4u;
        gp[ecx] = this->flags.logic(gp[ecx] & logic::page_align_mask, 4);
        gp[eax] = this->flags.minus(top, gp[ecx], 4);
        gp[esi] = this->flags.logic(gp[esi] ^ gp[esi], 4);
        return gp[eax];
    }

    bool has_room(std::uint32_t new_top, std::uint32_t floor) {
        this->flags.minus(new_top, floor, 4);
        return this->flags.sf == this->flags.of;
    }

    bool test_nonzero(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }

    void set_esi_from_top(std::uint32_t v) { this->gp[esi] = v; }

    bool or_physical_high_bit(std::uint32_t v) {
        this->gp[eax] = this->flags.logic(v | logic::physical_high_bit, 4);
        this->gp[esi] = this->gp[eax];
        return !this->flags.zf;
    }

    void call_protect_guard() {
        this->push(0x1db3fu, logic::write_combine_protect);
        this->push(0x1db44u, this->gp[ecx]);
        this->push(0x1db45u, this->gp[esi]);
        this->call(0x1db46u, 0x1db4bu, logic::protect_guard_target, protect_child);
    }

    void push_slot_configure_head(std::uint32_t linear_flag) {
        this->push(0x1db4fu, this->gp[esi]);
        this->push(0x1db50u, 1u);
        this->push(0x1db52u, 1u);
        this->push(0x1db54u, linear_flag);
    }

    void call_slot_configure_and_finish(std::uint32_t) {
        auto &gp = this->gp;
        this->push(0x1db59u, gp[ebx]);
        this->push(0x1db5au, gp[ebp]);
        this->push(0x1db5bu, 1u);
        this->call(0x1db5du, 0x1db62u, logic::slot_configure_target, config_child);
        gp[edi] = this->pop(0x1db62u);
        gp[esi] = this->pop(0x1db63u);
        gp[ebp] = this->pop(0x1db64u);
        this->ret(0x1db65u, logic::stack_cleanup_bytes);
        this->publish(0x1db65u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        if (a == heap_index_read) this->gp[edx] = v;
        else if (a == heap_top_read || a == linear_arg_read || a == slot_arg_read) this->gp[eax] = v;
        else if (a == width_arg_read) this->gp[ebp] = v;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::render_target_backing_alloc::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class ProtectChild, class ConfigChild>
bool bridge(State &s, Reference reference, ProtectChild protect_child, ConfigChild config_child) {
    return run_owner(s, 0x1daf0u, 0x1db65u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, ProtectChild, ConfigChild>(v, c, t, protect_child, config_child);
        });
}
} // namespace halo2::native_render_target_backing_alloc_detail
