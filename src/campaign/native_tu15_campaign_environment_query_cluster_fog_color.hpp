#pragma once
// Boundary adapter for querying cluster planar fog color and presence, 14DE90.
#include "campaign/native_tu15_campaign_environment_query_cluster_fog_color_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_campaign_environment_query_cluster_fog_color_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_environment_query_cluster_fog_color;
using Access = logic::campaign_environment_query_cluster_fog_color::Access;
using Outcome = logic::campaign_environment_query_cluster_fog_color::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_ENVIRONMENT_QUERY_CLUSTER_FOG_COLOR"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CAMPAIGN_ENVIRONMENT_QUERY_CLUSTER_FOG_COLOR"); return v; }
enum Branch : unsigned { invalid_cluster, no_valid_tag, fog_inactive_or_unflagged, fog_color_copied, branch_count };
static_assert(unsigned(Outcome::fog_color_copied) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign environment query cluster fog color"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x14de96u, 0x14de9cu, 0x14de9eu, 0x14deb1u, 0x14deb7u, 0x14debdu, 0x14dec5u, 0x14dec9u,
    0x14decfu, 0x14ded6u, 0x14dedcu, 0x14dee7u, 0x14def1u, 0x14def4u, 0x14defeu, 0x14df0du,
    0x14df15u, 0x14df1bu, 0x14df29u, 0x14df2bu, 0x14df2du, 0x14df30u, 0x14df33u, 0x14df36u, 0x14df39u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::out_has_fog_set_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::scenario_ptr_r: this->gp[esi] = v; break;
        case Access::bsp_ptr_r: case Access::bsp_clusters_r: case Access::scen_fog_count_chk_r: this->gp[ebp] = v; break;
        case Access::scen_fog_count_fb_r: case Access::scen_fog_entries_r: case Access::fog_tag_handle_r:
        case Access::tag_def_ptr_r: case Access::fog_b_r: this->gp[ecx] = v; break;
        case Access::out_fog_idx_reload_r: this->gp[edx] = (this->gp[edx] & ~0xffffu) | (v & 0xffffu); break;
        case Access::tag_table_ptr_r: case Access::fog_r_r: case Access::fog_g_r: this->gp[edx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t out_has_ptr() const { return this->gp[ebx]; }
    std::uint32_t out_idx_ptr() const { return this->gp[edx]; }
    std::uint32_t out_rgb_ptr() const { return this->gp[edi]; }
    std::uint32_t fidx_sext() const { return this->gp[edx]; }

    bool enter_and_check_cluster() {
        const std::uint32_t al = this->gp[eax] & 0xffu;
        this->gp[eax] = (this->gp[eax] & ~0xffu) | (this->flags.logic(al ^ al, 1) & 0xffu);
        this->flags.minus(this->gp[ecx], 0xffffffffu, 4);
        this->push(0x14de95u, this->gp[esi]);
        return this->flags.zf;
    }
    std::uint32_t mul_cluster_and_push_ebp() {
        this->gp[ecx] = this->flags.product(this->gp[ecx], logic::kClusterStride);
        this->push(0x14deb0u, this->gp[ebp]);
        return this->gp[ecx];
    }
    std::uint32_t sext_cluster_fog(std::uint8_t raw) {
        this->gp[ecx] = std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(raw)));
        return this->gp[ecx];
    }
    bool is_neg_one32(std::uint32_t v) { this->flags.minus(v, 0xffffffffu, 4); return this->flags.zf; }
    bool test_bit1(std::uint8_t v) { this->flags.logic(std::uint32_t(v) & 2u, 1); return !this->flags.zf; }
    bool is_gt_zero32(std::uint32_t v) { this->flags.logic(v & v, 4); return !(this->flags.zf || (this->flags.sf != this->flags.of)); }
    std::uint32_t init_invalid_tag_and_test_nonneg(std::uint16_t fidx16) {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] | 0xffffffffu, 4);
        this->flags.logic(std::uint32_t(fidx16) & std::uint32_t(fidx16), 2);
        return this->gp[ecx];
    }
    bool fidx_nonneg() const { return this->flags.sf == this->flags.of; }
    bool fidx_lt_count(std::uint16_t fidx16, std::uint32_t cnt) {
        this->gp[edx] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(fidx16)));
        this->flags.minus(this->gp[edx], cnt, 4);
        return this->flags.sf != this->flags.of;
    }
    bool check_tag_and_pop_ebp(std::uint32_t tag_h) {
        this->flags.minus(tag_h, 0xffffffffu, 4);
        this->gp[ebp] = this->pop(0x14defbu);
        return this->flags.zf;
    }
    std::uint32_t tag_slot_off(std::uint32_t tag_h) {
        this->gp[ecx] = this->flags.logic(tag_h & 0xffffu, 4);
        this->gp[ecx] = this->flags.shift(this->gp[ecx], 4u, 4);
        return this->gp[ecx];
    }
    bool is_zero32(std::uint32_t v) { this->flags.logic(v & v, 4); return this->flags.zf; }
    bool test_fog_flag_and_set_al1(std::uint8_t fl) {
        this->flags.logic(std::uint32_t(fl) & 0x20u, 1);
        this->gp[eax] = (this->gp[eax] & ~0xffu) | 1u;
        return !this->flags.zf;
    }
    std::uint32_t advance_to_rgb(std::uint32_t tdef) {
        this->gp[ecx] = this->flags.plus(tdef, 0xa0u, 4);
        return this->gp[ecx];
    }
    void finish() {
        this->gp[esi] = this->pop(0x14df3bu);
        this->ret(0x14df3cu, 0u);
        this->publish(0x14df3cu);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::campaign_environment_query_cluster_fog_color::run(memory, *this)));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x14de90u, 0x14df3cu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_campaign_environment_query_cluster_fog_color_detail
