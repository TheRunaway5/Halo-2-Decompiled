#pragma once
// Boundary adapter for campaign screen state buffer clear, 1FCB0
// (native_tu15_campaign_screen_clear_systems.hpp).
// ABI: void (RET 0).
// HALO2_REFERENCE_CAMPAIGN_SCREEN_CLEAR=1 restores the translated body.
// HALO2_VERIFY_CAMPAIGN_SCREEN_CLEAR=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/native_tu15_campaign_screen_clear_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_campaign_screen_clear_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_screen_clear;
using Access = logic::campaign_screen_clear::Access;
using Outcome = logic::campaign_screen_clear::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_SCREEN_CLEAR"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CAMPAIGN_SCREEN_CLEAR"); return v; }
enum Branch : unsigned {
    null_screen_state,
    cleared_target18_unallocated,
    cleared_target18_already_disabled,
    cleared_and_disabled_target18,
    cleared_backward_direction,
    branch_count,
};
static_assert(unsigned(Outcome::cleared_backward_direction) == Branch::cleared_backward_direction);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign screen clear"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1fcb1u, 0x1fcc2u, 0x1fcc4u, 0x1fccdu, 0x1fcd6u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::target18_disabled_write) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    bool direction_backward() const { return (this->s.other_flags & 1024u) != 0u; }

    void push_edi() { this->push(0x1fcb0u, this->gp[edi]); }

    bool test_dword_nonzero(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }

    bool test_byte_zero(std::uint32_t v) {
        const std::uint32_t lo = v & 0xffu;
        this->flags.logic(lo & lo, 1);
        return this->flags.zf;
    }

    std::uint32_t begin_zero(std::uint32_t ptr) {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[ecx] = logic::screen_state_dwords;
        return ptr;
    }

    void step_stosd(std::uint32_t next_edi, std::uint32_t remaining) {
        this->gp[edi] = next_edi;
        this->gp[ecx] = remaining;
    }

    void finish() {
        this->gp[edi] = this->pop(0x1fcddu);
        this->ret(0x1fcdeu, 0u);
        this->publish(0x1fcdeu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        if (a == screen_state_ptr_read) this->gp[edi] = v;
        else if (a == target18_handle_read) this->gp[eax] = v;
        else if (a == target18_disabled_read) set_low_byte(this->gp[eax], v);
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::campaign_screen_clear::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x1fcb0u, 0x1fcdeu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_campaign_screen_clear_detail
