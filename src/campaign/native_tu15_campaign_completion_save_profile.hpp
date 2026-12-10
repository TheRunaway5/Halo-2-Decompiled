#pragma once
// Boundary adapter for campaign completion profile saver, 192AC1
// (native_tu15_campaign_completion_save_profile_systems.hpp).
// ABI: stdcall(slot, buf, handle) -> void, tail dispatch 192B1D or RET 12.
// HALO2_REFERENCE_CAMPAIGN_COMPLETION_SAVE_PROFILE=1 restores translated body.
// HALO2_VERIFY_CAMPAIGN_COMPLETION_SAVE_PROFILE=1 verifies against reference.
#include "campaign/native_tu15_campaign_completion_save_profile_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_campaign_completion_save_profile_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_completion_save_profile;
using Access = logic::campaign_completion_save_profile::Access;
using Outcome = logic::campaign_completion_save_profile::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_COMPLETION_SAVE_PROFILE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CAMPAIGN_COMPLETION_SAVE_PROFILE"); return v; }
enum Branch : unsigned { tail_fallback, slot_unbound_or_unchanged, profile_committed_dirty, branch_count };
static_assert(unsigned(Outcome::profile_committed_dirty) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign completion save profile"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x192aceu, 0x192ad3u, 0x192ad9u, 0x192ae8u, 0x192aefu,
    0x192afau, 0x192afau, 0x192b00u, 0x192b03u, 0x192b06u, 0x192b0eu, 0x192b0eu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::slot_flags_dirty_write) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t ebp() const { return this->gp[Register::ebp]; }
    bool df_set() const { return (this->s.other_flags & 0x400u) != 0u; }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::game_globals_read: this->gp[eax] = v; break;
        case Access::arg_slot_read: this->gp[ebx] = v; break;
        case Access::arg_buf_read: this->gp[edi] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void prolog() {
        this->push(0x192ac1u, this->gp[Register::ebp]);
        this->gp[Register::ebp] = this->gp[esp];
        this->push(0x192ac4u, this->gp[ebx]);
    }
    bool call_check_active() {
        this->push(0x192ac5u, 0x192acau);
        this->enter(logic::kCheckActiveTarget, [&](State &v) { route(v, logic::kCheckActiveTarget, 0x192ac5u, false); });
        this->flags.logic((this->gp[eax] & 0xffu) & (this->gp[eax] & 0xffu), 1);
        return !this->flags.zf;
    }
    bool is_ui_mode(std::uint32_t mode) { this->flags.minus(mode, 3u, 4); return this->flags.zf; }
    std::uint32_t compute_slot_addr(std::uint32_t slot_idx) {
        this->gp[ebx] = this->flags.product(slot_idx, logic::kProfileSlotStride);
        this->gp[ebx] = this->flags.plus(this->gp[ebx], logic::kProfileTableBase, 4);
        return this->gp[ebx];
    }
    bool test_slot_bound(std::uint8_t flags) { this->flags.logic(flags & 0x10u, 1); return !this->flags.zf; }
    void save_esi_edi() {
        this->push(0x192aedu, this->gp[esi]);
        this->push(0x192aeeu, this->gp[edi]);
    }
    void begin_cmpsd(std::uint32_t slot_addr, std::uint32_t &src) {
        this->push(0x192af2u, 0x78u);
        this->gp[ecx] = this->pop(0x192af4u);
        this->gp[esi] = slot_addr + 0x18u;
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        src = this->gp[esi];
    }
    bool step_cmpsd(std::uint32_t sw, std::uint32_t dw, std::uint32_t &src, std::uint32_t &dst, std::uint32_t step4) {
        this->flags.minus(sw, dw, 4);
        this->gp[esi] = src + step4;
        this->gp[edi] = dst + step4;
        --this->gp[ecx];
        src = this->gp[esi];
        dst = this->gp[edi];
        return this->flags.zf;
    }
    bool end_cmpsd_equal() {
        this->gp[edi] = this->pop(0x192afcu);
        this->gp[esi] = this->pop(0x192afdu);
        return this->flags.zf;
    }
    void push_arg(std::uint32_t pc, std::uint32_t val) { this->push(pc, val); }
    void call_commit_profile() {
        this->push(0x192b09u, 0x192b0eu);
        this->enter(logic::kCommitProfileTarget, [&](State &v) { route(v, logic::kCommitProfileTarget, 0x192b09u, false); });
    }
    std::uint32_t or_dirty(std::uint32_t cur) { return this->flags.logic(cur | 0x40u, 4); }
    void finish_ret() {
        this->gp[ebx] = this->pop(0x192b11u);
        this->gp[Register::ebp] = this->pop(0x192b12u);
        this->ret(0x192b13u, 12u);
        this->publish(0x192b13u);
    }
    void tail_fallback() {
        this->gp[ebx] = this->pop(0x192b16u);
        this->gp[Register::ebp] = this->pop(0x192b17u);
        this->at(0x192b18u);
        this->enter(logic::kFallbackTailTarget, [&](State &v) { route(v, logic::kFallbackTailTarget, 0x192b18u, true); });
        this->publish(0x192b18u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::campaign_completion_save_profile::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x192ac1u, 0x192b18u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route>(v, c, t, route);
        });
}
} // namespace halo2::native_campaign_completion_save_profile_detail
