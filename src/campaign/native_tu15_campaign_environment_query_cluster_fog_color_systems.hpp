#pragma once
// Pure native domain logic for querying cluster planar fog color and presence (14DE90).
#include <cstdint>

namespace halo2::native_campaign_environment_query_cluster_fog_color {

inline constexpr std::uint32_t kScenarioPtrAddr = 0x4ecc20u;
inline constexpr std::uint32_t kStructureBspPtrAddr = 0x4ecc18u;
inline constexpr std::uint32_t kTagInstancesPtrAddr = 0x4f0414u;
inline constexpr std::uint32_t kClusterStride = 0xb0u;

namespace campaign_environment_query_cluster_fog_color {

enum class Access : unsigned {
    scenario_ptr_r,
    out_has_fog_init_w,
    out_fog_idx_init_w,
    bsp_ptr_r,
    bsp_clusters_r,
    cluster_fog_idx_r,
    out_fog_idx_w,
    scen_flags_r,
    scen_fog_count_fb_r,
    out_fog_idx_zero_w,
    out_fog_idx_reload_r,
    scen_fog_count_chk_r,
    scen_fog_entries_r,
    fog_tag_handle_r,
    tag_table_ptr_r,
    tag_def_ptr_r,
    fog_shader_tag_r,
    fog_flags_r,
    fog_r_r,
    out_r_w,
    fog_g_r,
    out_g_w,
    fog_b_r,
    out_b_w,
    out_has_fog_set_w,
};

enum class Outcome : unsigned {
    invalid_cluster,
    no_valid_tag,
    fog_inactive_or_unflagged,
    fog_color_copied,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const bool bad_cluster = adapter.enter_and_check_cluster();
    const std::uint32_t scen = memory.load32(Access::scenario_ptr_r, kScenarioPtrAddr);
    memory.store8(Access::out_has_fog_init_w, adapter.out_has_ptr(), 0u);
    memory.store32(Access::out_fog_idx_init_w, adapter.out_idx_ptr(), 0xffffffffu);
    if (bad_cluster) {
        adapter.finish();
        return Outcome::invalid_cluster;
    }
    const std::uint32_t cl_off = adapter.mul_cluster_and_push_ebp();
    const std::uint32_t bsp = memory.load32(Access::bsp_ptr_r, kStructureBspPtrAddr);
    const std::uint32_t clusters = memory.load32(Access::bsp_clusters_r, bsp + 0xa0u);
    const std::uint8_t raw_idx = memory.load8(Access::cluster_fog_idx_r, clusters + cl_off + 0x6eu);
    const std::uint32_t se_idx = adapter.sext_cluster_fog(raw_idx);
    const bool is_none = adapter.is_neg_one32(se_idx);
    memory.store32(Access::out_fog_idx_w, adapter.out_idx_ptr(), se_idx);
    if (is_none) {
        const std::uint8_t sfl = memory.load8(Access::scen_flags_r, scen + 0x12u);
        if (adapter.test_bit1(sfl)) {
            const std::uint32_t cnt = memory.load32(Access::scen_fog_count_fb_r, scen + 8u);
            if (adapter.is_gt_zero32(cnt)) {
                memory.store32(Access::out_fog_idx_zero_w, adapter.out_idx_ptr(), 0u);
            }
        }
    }
    const std::uint16_t fidx16 = static_cast<std::uint16_t>(memory.load16(Access::out_fog_idx_reload_r, adapter.out_idx_ptr()));
    std::uint32_t tag_h = adapter.init_invalid_tag_and_test_nonneg(fidx16);
    if (adapter.fidx_nonneg()) {
        const std::uint32_t cnt = memory.load32(Access::scen_fog_count_chk_r, scen + 8u);
        if (adapter.fidx_lt_count(fidx16, cnt)) {
            const std::uint32_t entries = memory.load32(Access::scen_fog_entries_r, scen + 0xcu);
            tag_h = memory.load32(Access::fog_tag_handle_r, entries + adapter.fidx_sext() * 8u + 4u);
        }
    }
    if (adapter.check_tag_and_pop_ebp(tag_h)) {
        adapter.finish();
        return Outcome::no_valid_tag;
    }
    const std::uint32_t tags = memory.load32(Access::tag_table_ptr_r, kTagInstancesPtrAddr);
    const std::uint32_t tdef = memory.load32(Access::tag_def_ptr_r, tags + adapter.tag_slot_off(tag_h) + 8u);
    if (adapter.is_zero32(tdef)) {
        adapter.finish();
        return Outcome::no_valid_tag;
    }
    const std::uint32_t sh_tag = memory.load32(Access::fog_shader_tag_r, tdef + 4u);
    if (adapter.is_neg_one32(sh_tag)) {
        adapter.finish();
        return Outcome::no_valid_tag;
    }
    const std::uint8_t ffl = memory.load8(Access::fog_flags_r, tdef + 0x10u);
    if (!adapter.test_fog_flag_and_set_al1(ffl)) {
        adapter.finish();
        return Outcome::fog_inactive_or_unflagged;
    }
    const std::uint32_t rgb = adapter.advance_to_rgb(tdef);
    const std::uint32_t cr = memory.load32(Access::fog_r_r, rgb + 0u);
    memory.store32(Access::out_r_w, adapter.out_rgb_ptr() + 0u, cr);
    const std::uint32_t cg = memory.load32(Access::fog_g_r, rgb + 4u);
    memory.store32(Access::out_g_w, adapter.out_rgb_ptr() + 4u, cg);
    const std::uint32_t cb = memory.load32(Access::fog_b_r, rgb + 8u);
    memory.store32(Access::out_b_w, adapter.out_rgb_ptr() + 8u, cb);
    memory.store8(Access::out_has_fog_set_w, adapter.out_has_ptr(), 1u);
    adapter.finish();
    return Outcome::fog_color_copied;
}

} // namespace campaign_environment_query_cluster_fog_color
} // namespace halo2::native_campaign_environment_query_cluster_fog_color
