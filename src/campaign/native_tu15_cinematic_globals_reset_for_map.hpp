#pragma once
// Boundary adapter for cinematic globals map-reset helper, 13EA40
// (native_tu15_cinematic_globals_reset_for_map_systems.hpp).
// ABI: void -> void (RET 0).
// HALO2_REFERENCE_CINEMATIC_GLOBALS_RESET_FOR_MAP=1 restores the translated body.
// HALO2_VERIFY_CINEMATIC_GLOBALS_RESET_FOR_MAP=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/native_tu15_cinematic_globals_reset_for_map_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <xmmintrin.h>

namespace halo2::native_cinematic_globals_reset_for_map_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_cinematic_globals_reset_for_map;
using Access = logic::cinematic_globals_reset_for_map::Access;
using Outcome = logic::cinematic_globals_reset_for_map::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CINEMATIC_GLOBALS_RESET_FOR_MAP"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CINEMATIC_GLOBALS_RESET_FOR_MAP"); return v; }
enum Branch : unsigned { non_campaign_reset, campaign_letterbox_init, branch_count };
static_assert(unsigned(Outcome::campaign_letterbox_init) == Branch::campaign_letterbox_init);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Cinematic globals reset for map"}; return v; }

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const {
        switch (a) {
        case Access::globals_ptr_read: return 0x13ea40u;
        case Access::zero_00_write: return 0x13ea49u;
        case Access::zero_04_write: return 0x13ea4bu;
        case Access::zero_08_write: return 0x13ea4eu;
        case Access::zero_0c_write: return 0x13ea51u;
        case Access::zero_10_write: return 0x13ea54u;
        case Access::zero_14_write: return 0x13ea57u;
        case Access::zero_18_write: return 0x13ea5au;
        case Access::zero_1c_write: return 0x13ea5du;
        case Access::zero_20_write: return 0x13ea60u;
        case Access::inv_08_write: return 0x13ea69u;
        case Access::inv_0c_write: return 0x13ea6bu;
        case Access::inv_10_write: return 0x13ea6eu;
        case Access::inv_14_write: return 0x13ea71u;
        case Access::game_options_ptr_read: return 0x13ea74u;
        case Access::game_mode_read: return 0x13ea7bu;
        case Access::unit_one_read: return 0x13ea88u;
        case Access::show_letterbox_write: return 0x13ea90u;
        case Access::letterbox_amount_write: return 0x13ea93u;
        }
        return 0x13ea40u;
    }

    std::uint32_t zero_ecx_and_copy_edx(std::uint32_t cg) {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        this->gp[edx] = cg;
        return this->gp[ecx];
    }

    std::uint32_t set_neg1_and_titles_base(std::uint32_t base, std::uint32_t inv) {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] | inv, 4);
        this->gp[edx] = base;
        return this->gp[ecx];
    }

    void push_esi() { this->push(0x13ea7au, this->gp[esi]); }

    bool is_campaign_and_pop_esi(std::uint32_t mode, std::uint32_t campaign_val) {
        this->gp[ecx] = campaign_val;
        this->flags.minus(mode, campaign_val, 4);
        this->gp[esi] = this->pop(0x13ea85u);
        return this->flags.zf;
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        switch (a) {
        case Access::globals_ptr_read: this->gp[eax] = value; break;
        case Access::game_options_ptr_read: this->gp[edx] = value; break;
        case Access::game_mode_read: this->gp[esi] = value; break;
        case Access::unit_one_read:
            this->s.xmm[0] = _mm_set_ss(physics_step_detail::f(value));
            break;
        default: break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish() {
        this->ret(0x13ea97u, 0u);
        this->publish(0x13ea97u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::cinematic_globals_reset_for_map::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x13ea40u, 0x13ea97u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_cinematic_globals_reset_for_map_detail
