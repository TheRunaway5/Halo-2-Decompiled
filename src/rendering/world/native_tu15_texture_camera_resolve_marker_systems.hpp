#pragma once
// Pure TU1.5 texture camera marker transform resolution (256D0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_texture_camera_resolve_marker {

struct CameraTransformLayout {
    std::uint32_t words[0x0d];
};
static_assert(sizeof(CameraTransformLayout) == 0x34u);

struct ObjectInstanceHeaderLayout {
    std::uint8_t pad_00[0xac];
    std::uint16_t model_variant_or_name;
    std::uint8_t pad_ae[2];
};
static_assert(offsetof(ObjectInstanceHeaderLayout, model_variant_or_name) == 0xacu);

inline constexpr std::uint32_t scenario_globals_ptr_addr = 0x4ecc20u;
inline constexpr std::uint32_t identity_transform_ptr_addr = 0x474d30u;
inline constexpr std::uint32_t camera_object_addr = 0x4c6190u;
inline constexpr std::uint32_t camera_marker_id_addr = 0x4c61b4u;
inline constexpr std::uint32_t warn_missing_marker_addr = 0x4c61bcu;
inline constexpr std::uint32_t warn_multi_marker_addr = 0x4c61bdu;
inline constexpr std::uint32_t frame_bytes = 0x11cu;
inline constexpr std::uint32_t transform_dwords = 0xdu;
inline constexpr std::uint32_t object_try_get_target = 0xbcdf0u;
inline constexpr std::uint32_t object_get_markers_target = 0xbad60u;
inline constexpr std::uint32_t object_get_node_matrices_target = 0xbac30u;
inline constexpr std::uint32_t reset_camera_target = 0x255c0u;

enum class Access : unsigned {
    scenario_ptr_read,
    out_ptr_read,
    identity_ptr_read,
    ok_init_write,
    camera_object_read,
    object_model_read,
    marker_id_read,
    ok_marker_write,
    warn_multi_read,
    warn_multi_write,
    marker_id_reload,
    node_count_zero_write,
    warn_missing_read,
    warn_missing_write,
    node_count_read,
    ok_fallback_write,
    ok_final_read,
};

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        mem.alloc_frame(frame_bytes);
        const auto scen = mem.template read<4>(Access::scenario_ptr_read, scenario_globals_ptr_addr);
        mem.test_scenario(scen);
        mem.push_ebp();
        const auto out_ptr = mem.template read<4>(Access::out_ptr_read, mem.esp_off(0x124u));
        mem.push_esi();
        const auto ident_ptr = mem.template read<4>(Access::identity_ptr_read, identity_transform_ptr_addr);
        mem.push_edi_and_copy_identity(ident_ptr);
        mem.template write<1>(Access::ok_init_write, mem.esp_off(0xfu), 0u);
        bool done = false;
        if (scen == 0u) {
            mem.mark_globals_null();
            done = true;
        }
        std::uint32_t obj_idx = 0xffffffffu;
        if (!done) {
            obj_idx = mem.template read<4>(Access::camera_object_read, camera_object_addr);
            if (mem.is_invalid_datum(obj_idx)) {
                mem.mark_camera_none();
                done = true;
            }
        }
        std::uint32_t obj_ptr = 0u;
        if (!done) {
            obj_ptr = mem.call_object_try_get(obj_idx);
            if (obj_ptr == 0u) {
                mem.mark_object_missing();
                done = true;
            }
        }
        if (!done) {
            const auto word = mem.template read<2>(Access::object_model_read, obj_ptr + 0xacu);
            if (mem.is_invalid_word(word)) {
                mem.mark_model_missing();
                done = true;
            }
        }
        if (!done) {
            auto marker_id = mem.template read<4>(Access::marker_id_read, camera_marker_id_addr);
            bool need_fallback = true;
            if (mem.test_marker_id(marker_id)) {
                const auto marker_count = mem.call_get_markers(obj_idx, marker_id);
                if (mem.count_positive()) {
                    mem.compare_marker_count_one(marker_count);
                    mem.copy_marker_transform();
                    mem.template write<1>(Access::ok_marker_write, mem.esp_off(0xfu), 1u);
                    if (mem.count_gt_one()) {
                        const auto warned = mem.template read<1>(Access::warn_multi_read, warn_multi_marker_addr);
                        if (mem.byte_is_zero(warned)) {
                            mem.mark_marker_multi_warn();
                            mem.template write<1>(Access::warn_multi_write, warn_multi_marker_addr, 1u);
                        } else {
                            mem.mark_marker_multi_seen();
                        }
                    } else {
                        mem.mark_marker_single();
                    }
                    need_fallback = false;
                } else {
                    marker_id = mem.template read<4>(Access::marker_id_reload, camera_marker_id_addr);
                }
            }
            if (need_fallback) {
                mem.prepare_node_matrices(obj_idx);
                mem.template write<4>(Access::node_count_zero_write, mem.esp_off(0x14u), 0u);
                const auto matrices = mem.call_get_node_matrices();
                const auto warned = mem.template read<1>(Access::warn_missing_read, warn_missing_marker_addr);
                mem.set_edx_one();
                if (mem.byte_is_zero(warned) && mem.test_marker_id(marker_id)) {
                    mem.mark_fallback_warn();
                    mem.template write<1>(Access::warn_missing_write, warn_missing_marker_addr, 1u);
                }
                const auto count = mem.template read<4>(Access::node_count_read, mem.esp_off(0x10u));
                if (mem.test_count_positive(count)) {
                    mem.mark_fallback_ok();
                    mem.copy_fallback_transform(matrices);
                    mem.template write<1>(Access::ok_fallback_write, mem.esp_off(0xfu), 1u);
                } else {
                    mem.mark_fallback_reset();
                    mem.call_reset_camera();
                }
            }
        }
        mem.test_out_ptr(out_ptr);
        const auto ok_byte = mem.template read<1>(Access::ok_final_read, mem.esp_off(0xfu));
        mem.set_return_al(ok_byte);
        if (out_ptr != 0u) {
            mem.mark_out_copied();
            mem.copy_to_output(out_ptr);
        } else {
            mem.mark_out_null();
        }
        mem.epilogue_and_return();
    }
};

} // namespace halo2::native_texture_camera_resolve_marker
