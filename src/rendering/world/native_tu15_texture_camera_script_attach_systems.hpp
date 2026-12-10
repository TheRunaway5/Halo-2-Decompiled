#pragma once
// Pure TU1.5 HaloScript texture_camera_set_object wrapper (2ACC20).
#include <cstddef>
#include <cstdint>

namespace halo2::native_texture_camera_script_attach {

struct HsFunctionDescriptorLayout {
    std::uint8_t pad_00[0xc];
    std::int16_t arg_count;
    std::uint16_t arg_types_base;
};
static_assert(offsetof(HsFunctionDescriptorLayout, arg_count) == 0xcu);
static_assert(offsetof(HsFunctionDescriptorLayout, arg_types_base) == 0xeu);

struct EvaluatedCameraArgsLayout {
    std::uint32_t object_index;
    std::uint32_t marker_id;
    float fov_radians;
};
static_assert(offsetof(EvaluatedCameraArgsLayout, object_index) == 0x0u);
static_assert(offsetof(EvaluatedCameraArgsLayout, marker_id) == 0x4u);
static_assert(offsetof(EvaluatedCameraArgsLayout, fov_radians) == 0x8u);

inline constexpr std::uint32_t hs_function_table_addr = 0x480c00u;
inline constexpr std::uint32_t hs_eval_args_target = 0x212010u;
inline constexpr std::uint32_t set_object_target = 0x255e0u;
inline constexpr std::uint32_t hs_return_target = 0x211da0u;

enum class Access : unsigned {
    func_index_read,
    func_desc_ptr_read,
    arg2_read,
    thread_id_read,
    arg_count_read,
    eval_fov_read,
    eval_marker_read,
    eval_object_read,
};

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        const auto func_idx = mem.template read<2>(Access::func_index_read, mem.esp_off(4u));
        const auto ext_idx = mem.sign_extend_eax(func_idx);
        const auto desc = mem.template read<4>(Access::func_desc_ptr_read, hs_function_table_addr + ext_idx * 4u);
        const auto arg2 = mem.template read<4>(Access::arg2_read, mem.esp_off(0xcu));
        mem.push_edi();
        const auto thread_id = mem.template read<4>(Access::thread_id_read, mem.esp_off(0xcu));
        mem.push_arg2_and_types(arg2, desc);
        const auto argc = mem.template read<2>(Access::arg_count_read, desc + 0xcu);
        const auto eval = mem.call_eval_args(argc, thread_id);
        if (eval != 0u) {
            mem.mark_args_attached();
            const auto fov = mem.template read<4>(Access::eval_fov_read, eval + 8u);
            const auto marker = mem.template read<4>(Access::eval_marker_read, eval + 4u);
            mem.push_esi();
            (void)mem.template read<4>(Access::eval_object_read, eval);
            mem.call_attach_and_return(fov, marker, thread_id);
            mem.pop_esi();
        } else {
            mem.mark_args_missing();
        }
        mem.epilogue_and_return();
    }
};

} // namespace halo2::native_texture_camera_script_attach
