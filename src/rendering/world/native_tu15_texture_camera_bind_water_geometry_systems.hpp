#pragma once
// Pure TU1.5 texture camera water geometry binding (3EA50).
#include <cstddef>
#include <cstdint>

namespace halo2::native_texture_camera_bind_water_geometry {

struct ScenarioBspTableLayout {
    std::uint32_t reserved_00[2];
    std::int32_t bsp_count;
    std::uint32_t bsp_entries_ptr;
};
static_assert(offsetof(ScenarioBspTableLayout, bsp_count) == 0x8u);
static_assert(offsetof(ScenarioBspTableLayout, bsp_entries_ptr) == 0xcu);

struct TagInstanceEntryLayout {
    std::uint32_t reserved_00[2];
    std::uint32_t data_ptr;
    std::uint32_t reserved_0c;
};
static_assert(offsetof(TagInstanceEntryLayout, data_ptr) == 0x8u);
static_assert(sizeof(TagInstanceEntryLayout) == 0x10u);

struct WaterGeometryTagLayout {
    std::uint8_t pad_00[0x48];
    std::uint32_t node_count;
};
static_assert(offsetof(WaterGeometryTagLayout, node_count) == 0x48u);

inline constexpr std::uint32_t stack_probe_bytes = 0x1fe4u;
inline constexpr std::uint32_t water_enabled_addr = 0x4c6709u;
inline constexpr std::uint32_t bsp_index_addr = 0x4c670cu;
inline constexpr std::uint32_t scenario_ptr_addr = 0x4ecc20u;
inline constexpr std::uint32_t tag_instances_ptr_addr = 0x4f0414u;
inline constexpr std::uint32_t up_vec_ptr_addr = 0x474d10u;
inline constexpr std::uint32_t zero_vec_ptr_addr = 0x474ce8u;
inline constexpr std::uint32_t forward_vec_ptr_addr = 0x474d08u;
inline constexpr std::uint32_t water_active_addr = 0x4d1858u;
inline constexpr std::uint32_t water_count_addr = 0x4d185cu;
inline constexpr std::uint32_t water_matrix_buf_addr = 0x4d1860u;
inline constexpr std::uint32_t alloca_probe_target = 0x32a660u;
inline constexpr std::uint32_t build_orientations_target = 0x1707a0u;
inline constexpr std::uint32_t compute_matrices_target = 0x170820u;

enum class Access : unsigned {
    water_enabled_read,
    bsp_index_read,
    scenario_ptr_read,
    bsp_count_read,
    bsp_entries_read,
    bsp_tag_datum_read,
    tag_table_read,
    bsp_tag_data_read,
    water_tag_datum_read,
    water_tag_data_read,
    node_count_read,
    local_node_count_write,
    up_vec_read,
    zero_vec_read,
    water_active_write,
    node_count_reload,
    water_count_write,
    forward_vec_read,
};

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        mem.probe_stack_frame(stack_probe_bytes);
        const auto enabled = mem.template read<1>(Access::water_enabled_read, water_enabled_addr);
        if (mem.byte_is_zero(enabled)) {
            mem.mark_disabled();
            mem.free_frame_and_return();
            return;
        }
        const auto bsp_idx = mem.template read<4>(Access::bsp_index_read, bsp_index_addr);
        if (mem.is_invalid_datum(bsp_idx)) {
            mem.mark_bsp_none();
            mem.free_frame_and_return();
            return;
        }
        mem.test_bsp_word(bsp_idx);
        const auto scen = mem.template read<4>(Access::scenario_ptr_read, scenario_ptr_addr);
        mem.push_esi_init_datum();
        std::uint32_t bsp_datum = 0xffffffffu;
        if (mem.bsp_nonnegative()) {
            const auto bsp_cnt = mem.template read<4>(Access::bsp_count_read, scen + 8u);
            if (mem.bsp_in_bounds(bsp_idx, bsp_cnt)) {
                mem.mark_bsp_resolved();
                const auto entries = mem.template read<4>(Access::bsp_entries_read, scen + 0xcu);
                bsp_datum = mem.template read<4>(Access::bsp_tag_datum_read, entries + mem.signed_bsp_idx() * 8u + 4u);
            } else {
                mem.mark_bsp_oob();
            }
        } else {
            mem.mark_bsp_negative();
        }
        const auto tag_tbl = mem.template read<4>(Access::tag_table_read, tag_instances_ptr_addr);
        std::uint32_t bsp_data = 0u;
        if (!mem.zero_ecx_and_check_datum_none(bsp_datum)) {
            mem.mark_bsp_tag_loaded();
            const auto off = mem.tag_offset_eax(bsp_datum);
            bsp_data = mem.template read<4>(Access::bsp_tag_data_read, tag_tbl + off + 8u);
        } else {
            mem.mark_bsp_tag_null();
        }
        const auto water_datum = mem.template read<4>(Access::water_tag_datum_read, bsp_data + 4u);
        const auto w_off = mem.tag_offset_ecx(water_datum);
        const auto water_data = mem.template read<4>(Access::water_tag_data_read, tag_tbl + w_off + 8u);
        const auto ncount = mem.template read<4>(Access::node_count_read, water_data + 0x48u);
        mem.push_orient_args(water_data);
        mem.template write<4>(Access::local_node_count_write, mem.esp_off(0xcu), ncount);
        mem.call_build_orientations();
        (void)mem.template read<4>(Access::up_vec_read, up_vec_ptr_addr);
        mem.push_orient_out_ptr();
        (void)mem.template read<4>(Access::zero_vec_read, zero_vec_ptr_addr);
        mem.template write<1>(Access::water_active_write, water_active_addr, 1u);
        const auto ncount2 = mem.template read<4>(Access::node_count_reload, water_data + 0x48u);
        mem.push_matrix_buf();
        mem.template write<4>(Access::water_count_write, water_count_addr, ncount2);
        (void)mem.template read<4>(Access::forward_vec_read, forward_vec_ptr_addr);
        mem.push_water_and_call_matrices(water_data);
        mem.pop_esi();
        mem.free_frame_and_return();
    }
};

} // namespace halo2::native_texture_camera_bind_water_geometry
