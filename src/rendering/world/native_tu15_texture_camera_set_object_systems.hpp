#pragma once
// Pure TU1.5 texture camera object/marker/FOV attachment (255E0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_texture_camera_set_object {

struct ObjectHeaderEntryLayout {
    std::uint32_t reserved_00[2];
    std::uint32_t data_ptr;
};
static_assert(offsetof(ObjectHeaderEntryLayout, data_ptr) == 0x8u);
static_assert(sizeof(ObjectHeaderEntryLayout) == 0xcu);

struct ObjectDataHeaderLayout {
    std::uint8_t pad_00[0xac];
    std::int16_t name_index;
    std::uint8_t pad_ae[2];
};
static_assert(offsetof(ObjectDataHeaderLayout, name_index) == 0xacu);

struct TextureCameraStateLayout {
    std::uint32_t object_index;
    char marker_name[0x1f];
    std::uint8_t marker_terminator;
    std::uint32_t marker_id;
    float fov_radians;
    std::uint32_t reserved_2c;
};
static_assert(offsetof(TextureCameraStateLayout, object_index) == 0x0u);
static_assert(offsetof(TextureCameraStateLayout, marker_name) == 0x4u);
static_assert(offsetof(TextureCameraStateLayout, marker_terminator) == 0x23u);
static_assert(offsetof(TextureCameraStateLayout, marker_id) == 0x24u);
static_assert(offsetof(TextureCameraStateLayout, fov_radians) == 0x28u);
static_assert(sizeof(TextureCameraStateLayout) == 0x30u);

inline constexpr std::uint32_t scenario_globals_ptr_addr = 0x4ecc20u;
inline constexpr std::uint32_t object_table_ptr_addr = 0x4ecbd0u;
inline constexpr std::uint32_t state_addr = 0x4c6190u;
inline constexpr std::uint32_t active_flag_addr = 0x515edcu;
inline constexpr std::uint32_t min_fov_addr = 0x46a110u;
inline constexpr std::uint32_t max_fov_addr = 0x46a360u;
inline constexpr std::uint32_t strncpy_target = 0x32a4e0u;
inline constexpr std::uint32_t state_dwords = 0xcu;
inline constexpr std::uint32_t invalid_datum = 0xffffffffu;

enum class Access : unsigned {
    scenario_ptr_read,
    initial_object_write,
    initial_flag_write,
    object_table_ptr_read,
    object_table_data_read,
    scenario_names_read,
    object_entry_read,
    object_name_index_read,
    fov_arg_read,
    marker_arg_read,
    terminator_write,
    marker_id_write,
    object_index_write,
    min_fov_read,
    max_fov_read,
    fov_clamped_write,
    fov_direct_write,
    clear_object_write,
};

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        const auto scenario = mem.template read<4>(Access::scenario_ptr_read, scenario_globals_ptr_addr);
        mem.begin_and_clear_state(scenario);
        mem.template write<4>(Access::initial_object_write, state_addr, invalid_datum);
        mem.template write<1>(Access::initial_flag_write, active_flag_addr, 0u);
        if (scenario == 0u) {
            mem.mark_globals_null();
            mem.return_exit_default();
            return;
        }
        if (mem.object_is_none()) {
            mem.mark_object_none();
            mem.clear_state_again();
            mem.template write<4>(Access::clear_object_write, state_addr, invalid_datum);
            mem.return_exit_default();
            return;
        }
        const auto obj_tbl = mem.template read<4>(Access::object_table_ptr_read, object_table_ptr_addr);
        const auto obj_data = mem.template read<4>(Access::object_table_data_read, obj_tbl + 0x44u);
        const auto names_base = mem.template read<4>(Access::scenario_names_read, scenario + 0x4cu);
        const auto slot_off = mem.compute_object_slot();
        const auto obj_ptr = mem.template read<4>(Access::object_entry_read, obj_data + slot_off * 4u + 8u);
        const auto name_idx_raw = mem.template read<2>(Access::object_name_index_read, obj_ptr + 0xacu);
        mem.copy_object_name(names_base, name_idx_raw);
        const auto fov_bits = mem.template read<4>(Access::fov_arg_read, mem.esp_off(0x18u));
        mem.load_fov_and_zero(fov_bits);
        const auto marker_id = mem.template read<4>(Access::marker_arg_read, mem.esp_off(0x14u));
        mem.finish_copy_and_test_fov();
        mem.template write<1>(Access::terminator_write, state_addr + offsetof(TextureCameraStateLayout, marker_terminator), 0u);
        mem.template write<4>(Access::marker_id_write, state_addr + offsetof(TextureCameraStateLayout, marker_id), marker_id);
        mem.template write<4>(Access::object_index_write, state_addr, mem.current_object());
        if (!mem.fov_nonzero_or_nan()) {
            mem.mark_fov_zero();
            mem.template write<4>(Access::fov_clamped_write, state_addr + offsetof(TextureCameraStateLayout, fov_radians), mem.xmm1_bits());
            mem.return_exit_clamped();
            return;
        }
        const auto min_bits = mem.template read<4>(Access::min_fov_read, min_fov_addr);
        if (mem.fov_below_min(min_bits)) {
            mem.mark_fov_min();
            mem.template write<4>(Access::fov_clamped_write, state_addr + offsetof(TextureCameraStateLayout, fov_radians), mem.xmm1_bits());
            mem.return_exit_clamped();
            return;
        }
        const auto max_bits = mem.template read<4>(Access::max_fov_read, max_fov_addr);
        if (mem.fov_le_max(max_bits)) {
            mem.mark_fov_in_range();
            mem.template write<4>(Access::fov_direct_write, state_addr + offsetof(TextureCameraStateLayout, fov_radians), mem.xmm0_bits());
            mem.return_exit_direct();
            return;
        }
        mem.mark_fov_max();
        mem.template write<4>(Access::fov_clamped_write, state_addr + offsetof(TextureCameraStateLayout, fov_radians), mem.xmm1_bits());
        mem.return_exit_clamped();
    }
};

} // namespace halo2::native_texture_camera_set_object
