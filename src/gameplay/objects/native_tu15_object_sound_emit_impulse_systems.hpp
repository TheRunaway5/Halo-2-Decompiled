#pragma once
// Pure game logic for object sound impulse emitter, 18C000.
// Queries object transform via 0xBAD60, prepares spatial parameters via
// 0x18BBC0, loads global velocity default from [0x474D04], resolves object
// velocity via 0xBC330, and invokes spatial sound dispatch 18C1F0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_object_sound_emit_impulse {

inline constexpr std::uint32_t stack_frame_bytes = 0x94u;
inline constexpr std::uint32_t default_vec3_ptr_global = 0x474d04u;
inline constexpr std::uint32_t object_transform_target = 0xbad60u;
inline constexpr std::uint32_t sound_origin_prepare_target = 0x18bbc0u;
inline constexpr std::uint32_t object_velocity_target = 0xbc330u;
inline constexpr std::uint32_t spatial_sound_dispatch_target = 0x18c1f0u;

struct Vec3Bits {
    std::uint32_t x;
    std::uint32_t y;
    std::uint32_t z;
};
static_assert(offsetof(Vec3Bits, x) == 0x0u);
static_assert(offsetof(Vec3Bits, y) == 0x4u);
static_assert(offsetof(Vec3Bits, z) == 0x8u);

struct ImpulseDescriptor {
    std::uint32_t reserved_00;
    std::uint32_t sound_tag;
    std::uint32_t scale_bits;
};
static_assert(offsetof(ImpulseDescriptor, sound_tag) == 0x4u);
static_assert(offsetof(ImpulseDescriptor, scale_bits) == 0x8u);

namespace object_sound_emit_impulse {

enum class Access : unsigned {
    pos_z_read,
    pos_x_read,
    pos_y_read,
    pos_z_write,
    pos_x_write,
    pos_y_write,
    default_vec3_ptr_read,
    default_vec3_x_read,
    origin_result_write,
    default_vec3_y_read,
    default_vec3_z_read,
    default_vec3_y_write,
    default_vec3_z_write,
    default_vec3_x_write,
    desc_scale_read,
    desc_tag_read,
};

enum class Outcome : unsigned {
    emitted,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    frame.prologue_and_call_transform(object_transform_target);

    const std::uint32_t pos_z = memory.load32(pos_z_read, frame.esp_off(0x90u));
    const std::uint32_t pos_x = memory.load32(pos_x_read, frame.esp_off(0x88u));
    const std::uint32_t pos_y = memory.load32(pos_y_read, frame.esp_off(0x8cu));
    memory.store32(pos_z_write, frame.esp_off(0xcu), pos_z);
    frame.set_eax_esp_off(0x64u);
    memory.store32(pos_x_write, frame.esp_off(0x4u), pos_x);
    memory.store32(pos_y_write, frame.esp_off(0x8u), pos_y);
    frame.call_origin_prepare(sound_origin_prepare_target);

    const std::uint32_t origin_eax = frame.eax_reg();
    const std::uint32_t vec_ptr = memory.load32(default_vec3_ptr_read, default_vec3_ptr_global);
    const std::uint32_t vec_x = memory.load32(default_vec3_x_read, vec_ptr + offsetof(Vec3Bits, x));
    memory.store32(origin_result_write, frame.esp_off(0x10u), origin_eax);
    const std::uint32_t vec_y = memory.load32(default_vec3_y_read, vec_ptr + offsetof(Vec3Bits, y));
    const std::uint32_t vec_z = memory.load32(default_vec3_z_read, vec_ptr + offsetof(Vec3Bits, z));
    memory.store32(default_vec3_y_write, frame.esp_off(0x18u), vec_y);
    memory.store32(default_vec3_z_write, frame.esp_off(0x1cu), vec_z);
    frame.prepare_velocity_args();
    memory.store32(default_vec3_x_write, frame.esp_off(0x14u), vec_x);
    frame.call_object_velocity(object_velocity_target);

    const std::uint32_t desc = frame.descriptor_ptr();
    const std::uint32_t scale = memory.load32(desc_scale_read, desc + offsetof(ImpulseDescriptor, scale_bits));
    const std::uint32_t tag = memory.load32(desc_tag_read, desc + offsetof(ImpulseDescriptor, sound_tag));
    frame.call_spatial_dispatch(scale, tag, spatial_sound_dispatch_target);
    frame.finish();
    return Outcome::emitted;
}

} // namespace object_sound_emit_impulse
} // namespace halo2::native_object_sound_emit_impulse
