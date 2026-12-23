#pragma once
// Boundary adapter for resetting profile slot payload buffers, 193BC3
// (native_tu15_ui_script_startup_reset_profile_slot_payload_systems.hpp).
// ABI: __stdcall (slot_index), RET 4.
#include "ui/native_tu15_ui_script_startup_reset_profile_slot_payload_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ui_script_startup_reset_profile_slot_payload_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_reset_profile_slot_payload;
using Access = logic::ui_script_startup_reset_profile_slot_payload::Access;
using Outcome = logic::ui_script_startup_reset_profile_slot_payload::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_RESET_PROFILE_SLOT_PAYLOAD"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_RESET_PROFILE_SLOT_PAYLOAD"); return v; }
enum Branch : unsigned { reset_forward, reset_backward, branch_count };
static_assert(unsigned(Outcome::reset_backward) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup reset profile slot payload"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x193bc5u, 0x193bd7u, 0x193bd7u, 0x193be1u, 0x193be7u, 0x193bedu, 0x193bfau,
    0x193c07u, 0x193c09u, 0x193c16u, 0x193c18u, 0x193c1au, 0x193c23u, 0x193c31u,
    0x193c32u, 0x193c3eu, 0x193c42u, 0x193c4cu, 0x193c4cu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::copy_dst_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : Port<State>(s, c, t, {}), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::slot_arg_r) this->gp[ebp] = v;
        else if (a == Access::slot_arg2_r) this->gp[eax] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void enter() {
        this->push(0x193bc3u, this->gp[ebx]);
        this->push(0x193bc4u, this->gp[ebp]);
    }

    std::uint32_t stack_ptr() const { return this->gp[esp]; }

    std::uint32_t resolve_slot(std::uint32_t idx) {
        this->at(0x193bc9u);
        this->gp[ebp] = this->flags.product(idx, logic::kProfileStrideBytes);
        this->push(0x193bcfu, this->gp[esi]);
        this->push(0x193bd0u, this->gp[edi]);
        this->at(0x193bd1u);
        this->gp[ebp] = this->flags.plus(this->gp[ebp], logic::kProfileTableBaseAddr, 4);
        return this->gp[ebp];
    }

    std::uint32_t clear_payload_flag(std::uint32_t old_flags) {
        return this->flags.logic(old_flags & logic::kPayloadFlagClearMask, 4);
    }

    void prepare_zero_regs() {
        this->push(0x193bdbu, 0x1cu);
        this->at(0x193bddu);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->at(0x193bdfu);
        this->gp[ebx] = this->flags.logic(this->gp[ebx] ^ this->gp[ebx], 4);
    }

    bool direction_backward() const { return (this->s.other_flags & 1024u) != 0u; }

    std::uint32_t begin_470_clear(std::uint32_t dst) {
        this->gp[ecx] = this->pop(0x193bf3u);
        this->at(0x193bf4u);
        this->gp[edi] = dst;
        return dst;
    }

    std::uint32_t begin_4e0_clear(std::uint32_t dst) {
        this->at(0x193bfcu);
        this->gp[ecx] = 0x1a8u;
        this->at(0x193c01u);
        this->gp[edi] = dst;
        return dst;
    }

    std::uint32_t begin_b82_clear(std::uint32_t dst) {
        this->push(0x193c0bu, 0x24u);
        this->at(0x193c0du);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[ecx] = this->pop(0x193c0fu);
        this->at(0x193c10u);
        this->gp[edi] = dst;
        return dst;
    }

    void call_release_bitmaps() {
        this->call(0x193c1eu, 0x193c23u, logic::kReleaseCustomBitmapsTarget,
                   [&](State &v) { route(v, logic::kReleaseCustomBitmapsTarget, 0x193c1eu, false); });
    }

    std::uint32_t begin_c5c(std::uint32_t dst) {
        this->at(0x193c29u);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->at(0x193c2bu);
        this->gp[edi] = dst;
        return dst;
    }

    std::uint32_t set_c66(std::uint32_t dst) {
        this->at(0x193c38u);
        this->gp[edi] = dst;
        return dst;
    }

    void push_copy_count() {
        this->push(0x193c3fu, 0x10u);
        this->gp[ecx] = this->pop(0x193c41u);
    }

    void prepare_copy(std::uint32_t src, std::uint32_t dst) {
        this->at(0x193c43u);
        this->gp[esi] = src;
        this->at(0x193c46u);
        this->gp[edi] = dst;
    }

    void step_rep_stosd(std::uint32_t next_edi, std::uint32_t next_ecx) {
        this->gp[edi] = next_edi;
        this->gp[ecx] = next_ecx;
    }

    void step_rep_movsd(std::uint32_t next_esi, std::uint32_t next_edi, std::uint32_t next_ecx) {
        this->gp[esi] = next_esi;
        this->gp[edi] = next_edi;
        this->gp[ecx] = next_ecx;
    }

    void set_edi(std::uint32_t addr) { this->gp[edi] = addr; }

    void finish() {
        this->gp[edi] = this->pop(0x193c4eu);
        this->gp[esi] = this->pop(0x193c4fu);
        this->gp[ebp] = this->pop(0x193c50u);
        this->gp[ebx] = this->pop(0x193c51u);
        this->ret(0x193c52u, logic::kStackCleanupBytes);
        this->publish(0x193c52u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_reset_profile_slot_payload::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x193bc3u, 0x193c52u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ui_script_startup_reset_profile_slot_payload_detail
