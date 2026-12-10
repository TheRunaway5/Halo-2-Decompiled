#pragma once
// Boundary adapter for DirectSound voice mix-bin assignment, 385D69
// (native_tu15_sound_frontend_dpc_set_mix_bins_systems.hpp).
// ABI: thiscall (ECX = voice_settings, [ESP+4] = mix_bins_desc) -> void, RET 4.
#include "audio/native_tu15_sound_frontend_dpc_set_mix_bins_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_frontend_dpc_set_mix_bins_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_frontend_dpc_set_mix_bins;
using Access = logic::sound_frontend_dpc_set_mix_bins::Access;
using Outcome = logic::sound_frontend_dpc_set_mix_bins::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_FRONTEND_DPC_SET_MIX_BINS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_FRONTEND_DPC_SET_MIX_BINS"); return v; }
enum Branch : unsigned { explicit_bins, default_3d_bins, default_submix_bins, default_channel_bins, branch_count };
static_assert(unsigned(Outcome::default_channel_bins) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound frontend DPC set mix bins"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x385d69u, 0x385d76u, 0x385d86u, 0x385d95u, 0x385d9bu, 0x385da2u, 0x385da7u, 0x385daau, 0x385dadu,
    0x385db1u, 0x385db4u, 0x385dbcu, 0x385dc0u, 0x385dc5u, 0x385dc7u, 0x385dcau, 0x385dd4u, 0x385dd7u,
    0x385de0u, 0x385dedu, 0x385df3u, 0x385dfcu, 0x385e07u, 0x385e09u, 0x385e0eu, 0x385e0eu, 0x385e11u,
    0x385e13u, 0x385e13u, 0x385e1fu, 0x385e21u, 0x385e26u, 0x385e26u, 0x385e2au, 0x385e2cu, 0x385e2cu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::p3d_clr_dirty_rmw_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
            case Access::arg_bins_r:
            case Access::channels_default_r:
            case Access::channel_table_r:
            case Access::bin_count_final_r:
            case Access::submix_ptr_r:
            case Access::submix_settings_r:
            case Access::p3d_set_ptr_r:
            case Access::p3d_set_ptr2_r:
            case Access::p3d_clr_ptr_r:
                this->gp[eax] = v;
                break;
            case Access::entries_id_ptr_r:
                this->gp[edx] = v;
                break;
            case Access::entry_bin_id_r:
                set_low_byte(this->gp[edx], v);
                break;
            case Access::entries_vol_ptr_r:
            case Access::entry_volume_r:
                this->gp[edi] = v;
                break;
            case Access::p3d_clr_ptr2_r:
                this->gp[ecx] = v;
                break;
            default:
                break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t prolog() {
        this->push(0x385d6du, this->gp[esi]);
        this->gp[esi] = this->gp[ecx];
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        return this->gp[esi];
    }
    bool compare_zero(std::uint32_t v) {
        this->flags.minus(v, this->gp[ecx], 4);
        return this->flags.zf;
    }
    bool test_mask32(std::uint32_t v, std::uint32_t mask) {
        this->flags.logic(v & mask, 4);
        return this->flags.zf;
    }
    bool test_mask8(std::uint32_t v, std::uint32_t mask) {
        this->flags.logic((v & 0xffu) & (mask & 0xffu), 1);
        return this->flags.zf;
    }
    bool test_zero32(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return this->flags.zf;
    }
    std::uint32_t select_default_desc(std::uint32_t addr) {
        this->gp[eax] = addr;
        return addr;
    }
    std::uint32_t shift_right1(std::uint32_t v) {
        this->gp[eax] = this->flags.right(v, 1u, 4, false);
        return this->gp[eax];
    }
    bool has_bins(std::uint32_t count) {
        this->flags.minus(count, this->gp[ecx], 4);
        return !(this->flags.cf || this->flags.zf);
    }
    void push_edi() { this->push(0x385da6u, this->gp[edi]); }
    void pop_edi() { this->gp[edi] = this->pop(0x385dc4u); }
    std::uint32_t zero_ext_bin_and_inc(std::uint32_t bin_id) {
        this->gp[edx] = bin_id & 0xffu;
        this->gp[ecx] = this->flags.increment(this->gp[ecx], 4, false);
        return this->gp[ecx];
    }
    bool below_limit(std::uint32_t i, std::uint32_t limit) {
        this->flags.minus(i, limit, 4);
        return this->flags.cf;
    }
    void call_apply_headroom(std::uint32_t voice, std::uint32_t headroom) {
        this->push(0x385de0u, headroom);
        this->gp[ecx] = voice;
        this->call_routed(route, 0x385de8u, 0x385dedu, logic::kApplySubmixHeadroomTarget);
    }
    bool compare_five_and_load_bit2(std::uint32_t count) {
        this->flags.minus(count, 5u, 4);
        this->push(0x385df7u, 2u);
        this->gp[edx] = this->pop(0x385df9u);
        return !this->flags.cf;
    }
    bool equals_byte2(std::uint32_t v) {
        this->flags.minus(v & 0xffu, this->gp[edx] & 0xffu, 1);
        return this->flags.zf;
    }
    void set_p3d_slot_ecx(std::uint32_t slot) { this->gp[ecx] = slot; }
    std::uint32_t or32_bit2(std::uint32_t v) { return this->flags.logic(v | this->gp[edx], 4); }
    std::uint32_t and32_not_bit2(std::uint32_t v) { return this->flags.logic(v & 0xfffffffdu, 4); }
    std::uint32_t or8_bit4(std::uint32_t v) { return this->flags.logic((v & 0xffu) | 4u, 1); }
    void finish() {
        this->gp[esi] = this->pop(0x385e30u);
        this->ret(0x385e31u, 4u);
        this->publish(0x385e31u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_frontend_dpc_set_mix_bins::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x385d69u, 0x385e31u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_frontend_dpc_set_mix_bins_detail
