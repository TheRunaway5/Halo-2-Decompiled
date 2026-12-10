#pragma once
// Boundary adapter for rasterizer occlusion query parent linker, 20B20
// (native_tu15_rasterizer_occlusion_link_parent_systems.hpp).
// ABI: ECX = child_slot, EAX = parent_slot (or -1) -> RET 0.
// HALO2_REFERENCE_RASTERIZER_OCCLUSION_LINK_PARENT=1 restores the translated body.
// HALO2_VERIFY_RASTERIZER_OCCLUSION_LINK_PARENT=1 records the native run and replays
// the unmodified translated body against it.
#include "rendering/effects/native_tu15_rasterizer_occlusion_link_parent_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_rasterizer_occlusion_link_parent_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_rasterizer_occlusion_link_parent;
using Access = logic::rasterizer_occlusion_link_parent::Access;
using Outcome = logic::rasterizer_occlusion_link_parent::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RASTERIZER_OCCLUSION_LINK_PARENT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RASTERIZER_OCCLUSION_LINK_PARENT"); return v; }
enum Branch : unsigned {
    disabled,
    no_active_view,
    child_out_of_range,
    parent_out_of_range,
    linked_parent_slot,
    cleared_parent_slot,
    branch_count,
};
static_assert(unsigned(Outcome::cleared_parent_slot) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Rasterizer occlusion link parent"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x20b20u, // occlusion_enabled_read
    0x20b2au, // occlusion_view_read
    0x20b36u, // occlusion_count_read
    0x20b73u, // slot_flags_set_read
    0x20b82u, // slot_flags_set_write
    0x20b87u, // slot_flags_clear_read
    0x20b87u, // slot_flags_clear_write
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::slot_flags_clear_write) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t child_slot() const { return this->gp[ecx]; }
    std::uint32_t parent_slot() const { return this->gp[eax]; }

    bool is_enabled(std::uint8_t enabled) {
        this->flags.logic(enabled & enabled, 1);
        return !this->flags.zf;
    }

    bool is_invalid(std::uint32_t v) {
        this->flags.minus(v, logic::invalid_index, 4);
        return this->flags.zf;
    }

    bool begin_check_child_push_esi(std::uint32_t child) {
        this->flags.logic(child & child, 4);
        const bool is_neg = this->flags.sf != this->flags.of;
        this->push(0x20b35u, this->gp[esi]);
        return is_neg;
    }

    bool validate_child_slot(std::uint32_t child, bool child_neg, std::uint32_t count) {
        if (child_neg) {
            this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4);
            this->flags.minus(this->gp[edx], child, 4);
            return this->flags.zf;
        }
        this->gp[edx] = count + 0xffffffffu;
        this->flags.minus(child, this->gp[edx], 4);
        if (this->flags.zf || (this->flags.sf != this->flags.of)) return true;
        this->flags.minus(this->gp[edx], child, 4);
        return this->flags.zf;
    }

    bool validate_parent_slot(std::uint32_t parent, std::uint32_t count) {
        this->flags.logic(parent & parent, 4);
        if (this->flags.sf != this->flags.of) {
            this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4);
        } else {
            this->gp[edx] = count + 0xffffffffu;
            this->flags.minus(parent, this->gp[edx], 4);
            if (this->flags.zf || (this->flags.sf != this->flags.of)) return true;
        }
        this->flags.minus(this->gp[edx], parent, 4);
        if (this->flags.zf) return true;
        this->flags.minus(parent, logic::invalid_index, 4);
        return this->flags.zf;
    }

    std::uint32_t compute_slot_ptr(std::uint32_t child) {
        std::uint32_t off = this->flags.shift(child, logic::slot_shift, 4);
        this->gp[ecx] = this->flags.plus(off, logic::occlusion_slots_base, 4);
        return this->gp[ecx];
    }

    std::uint32_t pack_parent_bits(std::uint32_t cur, std::uint32_t parent) {
        std::uint32_t a = this->flags.shift(parent, logic::parent_field_shift, 4);
        a = this->flags.logic(a ^ cur, 4);
        a = this->flags.logic(a & logic::parent_field_mask, 4);
        this->gp[eax] = a;
        this->gp[edx] = this->flags.logic(cur ^ a, 4);
        return this->gp[edx];
    }

    std::uint32_t set_parent_bits_all_ones(std::uint32_t cur) {
        return this->flags.logic(cur | logic::parent_field_mask, 4);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == occlusion_enabled_read) this->gp[edx] = (this->gp[edx] & ~0xffu) | (value & 0xffu);
        else if (a == occlusion_count_read) this->gp[esi] = value;
        else if (a == slot_flags_set_read) this->gp[edx] = value;
    }

    void finish(bool pop_esi_reg) {
        if (pop_esi_reg) this->gp[esi] = this->pop(0x20b8eu);
        this->ret(0x20b8fu, 0u);
        this->publish(0x20b8fu);
    }

    void finish_linked() {
        this->gp[esi] = this->pop(0x20b85u);
        this->ret(0x20b86u, 0u);
        this->publish(0x20b86u);
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::rasterizer_occlusion_link_parent::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x20b20u, 0x20b8fu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_rasterizer_occlusion_link_parent_detail
