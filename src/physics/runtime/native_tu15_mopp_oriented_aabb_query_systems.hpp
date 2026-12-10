#pragma once
// Native game logic for TU1.5 Havok MOPP oriented AABB query setup (30A020).
// Projects an oriented bounding box (transform + half_extents + tolerance) into
// a world-space AABB, quantizes all six bounds into the MOPP integer grid using
// the code header's origin and scale, stages the quantized interval traversal
// frame, and enters MOPP AABB traversal (309940).
#include "physics/runtime/native_tu15_packed_sse.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_mopp_oriented_aabb_query {

inline constexpr std::uint32_t abs_mask_address = 0x461950u;
inline constexpr std::uint32_t sign_mask_address = 0x461960u;
inline constexpr std::uint32_t mopp_code_data_offset = 0x30u;
inline constexpr std::uint32_t mopp_traverse_aabb = 0x309940u;

struct MoppCodeHeader {
    float origin[3];
    float scale;
};
static_assert(offsetof(MoppCodeHeader, origin) == 0x00u);
static_assert(offsetof(MoppCodeHeader, scale) == 0x0cu);

struct OrientedTransform {
    __m128 basis_x;
    __m128 basis_y;
    __m128 basis_z;
    __m128 translation;
};
static_assert(offsetof(OrientedTransform, basis_x) == 0x00u);
static_assert(offsetof(OrientedTransform, basis_y) == 0x10u);
static_assert(offsetof(OrientedTransform, basis_z) == 0x20u);
static_assert(offsetof(OrientedTransform, translation) == 0x30u);

struct MoppQueryCache {
    std::uint32_t key_array;      // +0x00
    std::uint32_t reserved_04[3]; // +0x04..+0x0c
    std::uint32_t max_q[3];       // +0x10, +0x14, +0x18
    std::uint32_t reserved_1c;    // +0x1c
    std::uint32_t min_q[3];       // +0x20, +0x24, +0x28
    std::uint32_t reserved_2c;    // +0x2c
    std::uint32_t code;           // +0x30
};
static_assert(offsetof(MoppQueryCache, key_array) == 0x00u);
static_assert(offsetof(MoppQueryCache, max_q) == 0x10u);
static_assert(offsetof(MoppQueryCache, min_q) == 0x20u);
static_assert(offsetof(MoppQueryCache, code) == 0x30u);

// Stack local offsets relative to the aligned frame base (ESP after PUSH ESI).
namespace local_slot {
inline constexpr std::uint32_t scratch_a = 0x08u;
inline constexpr std::uint32_t scratch_b = 0x0cu;
inline constexpr std::uint32_t min_world = 0x10u;
inline constexpr std::uint32_t max_world = 0x20u;
inline constexpr std::uint32_t vars_upper = 0x30u; // [0..2]: +30, +34, +38
inline constexpr std::uint32_t vars_lower = 0x40u; // [0..2]: +40, +44, +48
inline constexpr std::uint32_t vars_props = 0x50u; // 6 dwords: +50..+64
} // namespace local_slot

enum class Access : unsigned {
    arg_key_array,
    arg_code,
    cache_key_array_store,
    arg_half_extents,
    cache_code_store,
    half_extents_vec,
    arg_tolerance,
    abs_mask_vec,
    tolerance_spill,
    arg_transform,
    basis_z_vec,
    tolerance_reload,
    basis_y_vec,
    basis_x_vec,
    sign_mask_vec,
    translation_vec,
    min_world_store,
    min_x_load,
    code_origin_x0,
    max_world_store,
    code_scale_0,
    spill_float_0,
    reload_float_0,
    spill_int_0,
    load_int_0,
    max_x_load,
    cache_min_x_store,
    cache_code_1,
    code_origin_x1,
    code_scale_1,
    spill_float_1,
    reload_float_1,
    spill_int_1,
    load_int_1,
    min_y_load,
    cache_max_x_store,
    cache_code_2,
    code_origin_y0,
    code_scale_2,
    spill_float_2,
    reload_float_2,
    spill_int_2,
    load_int_2,
    max_y_load,
    cache_min_y_store,
    cache_code_3,
    code_origin_y1,
    code_scale_3,
    spill_float_3,
    reload_float_3,
    spill_int_3,
    load_int_3,
    min_z_load,
    cache_max_y_store,
    cache_code_4,
    code_origin_z0,
    code_scale_4,
    spill_float_4,
    reload_float_4,
    spill_int_4,
    load_int_4,
    max_z_load,
    cache_min_z_store,
    cache_code_5,
    code_origin_z1,
    code_scale_5,
    spill_float_5,
    reload_float_5,
    spill_int_5,
    high_min_x,
    load_int_5,
    vars_lower_x_store,
    high_max_x,
    vars_upper_x_store,
    high_min_y,
    vars_lower_y_store,
    high_max_y,
    cache_max_z_store,
    vars_upper_y_store,
    high_min_z,
    vars_upper_z_store,
    vars_lower_z_store,
    vars_prop_0_store,
    vars_prop_1_store,
    vars_prop_2_store,
    vars_prop_3_store,
    vars_prop_4_store,
    vars_prop_5_store,
    count,
};

struct QuantizeStep {
    Access cache_code;
    Access origin;
    Access scale;
    Access spill_float;
    Access reload_float;
    Access spill_int;
    Access load_int;
    Access next_coord;
    Access cache_store;
    std::uint32_t origin_offset;
    std::uint32_t next_local_offset;
    std::uint32_t cache_offset;
};

inline constexpr std::array<QuantizeStep, 4> middle_steps{{
    {Access::cache_code_1, Access::code_origin_x1, Access::code_scale_1,
     Access::spill_float_1, Access::reload_float_1, Access::spill_int_1,
     Access::load_int_1, Access::min_y_load, Access::cache_max_x_store,
     0x00u, local_slot::min_world + 0x04u, offsetof(MoppQueryCache, max_q) + 0x00u},
    {Access::cache_code_2, Access::code_origin_y0, Access::code_scale_2,
     Access::spill_float_2, Access::reload_float_2, Access::spill_int_2,
     Access::load_int_2, Access::max_y_load, Access::cache_min_y_store,
     0x04u, local_slot::max_world + 0x04u, offsetof(MoppQueryCache, min_q) + 0x04u},
    {Access::cache_code_3, Access::code_origin_y1, Access::code_scale_3,
     Access::spill_float_3, Access::reload_float_3, Access::spill_int_3,
     Access::load_int_3, Access::min_z_load, Access::cache_max_y_store,
     0x04u, local_slot::min_world + 0x08u, offsetof(MoppQueryCache, max_q) + 0x04u},
    {Access::cache_code_4, Access::code_origin_z0, Access::code_scale_4,
     Access::spill_float_4, Access::reload_float_4, Access::spill_int_4,
     Access::load_int_4, Access::max_z_load, Access::cache_min_z_store,
     0x08u, local_slot::max_world + 0x08u, offsetof(MoppQueryCache, min_q) + 0x08u},
}};

template<class Memory, class Frame>
void run(Memory &memory, Frame &frame) {
    namespace sse = halo2::native_packed_sse;
    using enum Access;

    frame.open_frame();

    const std::uint32_t cache = frame.cache_address();
    const std::uint32_t key_array = memory.load32(arg_key_array, frame.arg(0x18u));
    const std::uint32_t code = memory.load32(arg_code, frame.arg(0x08u));
    memory.store32(cache_key_array_store, cache + offsetof(MoppQueryCache, key_array), key_array);
    const std::uint32_t half_extents_ptr = memory.load32(arg_half_extents, frame.arg(0x10u));
    memory.store32(cache_code_store, cache + offsetof(MoppQueryCache, code), code);

    // Project oriented box half-extents along the world axes and expand by tolerance.
    const __m128 half_extents = memory.load128(half_extents_vec, half_extents_ptr);
    const std::uint32_t tolerance_bits = memory.load32(arg_tolerance, frame.arg(0x14u));
    const __m128 abs_mask = memory.load128(abs_mask_vec, abs_mask_address);
    memory.store32(tolerance_spill, frame.local(local_slot::scratch_a), tolerance_bits);
    const std::uint32_t transform = memory.load32(arg_transform, frame.arg(0x0cu));
    const __m128 basis_z = memory.load128(basis_z_vec, transform + offsetof(OrientedTransform, basis_z));
    __m128 tolerance_vec = frame.load_scalar_ss(tolerance_reload, frame.local(local_slot::scratch_a));

    __m128 extent_z = frame.set_xmm(4, sse::broadcast<2>(half_extents));
    __m128 extent_y = frame.set_xmm(5, sse::broadcast<1>(half_extents));
    extent_z = frame.set_xmm(4, sse::multiply(extent_z, basis_z));

    const __m128 basis_y = memory.load128(basis_y_vec, transform + offsetof(OrientedTransform, basis_y));
    __m128 extent_x = frame.set_xmm(6, sse::broadcast<0>(half_extents));
    extent_y = frame.set_xmm(5, sse::multiply(extent_y, basis_y));

    const __m128 basis_x = memory.load128(basis_x_vec, transform + offsetof(OrientedTransform, basis_x));
    extent_y = frame.set_xmm(5, _mm_and_ps(extent_y, abs_mask));
    extent_x = frame.set_xmm(6, sse::multiply(extent_x, basis_x));
    extent_x = frame.set_xmm(6, _mm_and_ps(extent_x, abs_mask));
    tolerance_vec = frame.set_xmm(1, sse::broadcast<0>(tolerance_vec));
    extent_z = frame.set_xmm(4, _mm_and_ps(extent_z, abs_mask));

    const __m128 sign_mask = memory.load128(sign_mask_vec, sign_mask_address);
    const __m128 xy_sum = frame.set_xmm(6, sse::add(extent_x, extent_y));
    __m128 expanded = frame.set_xmm(0, xy_sum);
    expanded = frame.set_xmm(0, sse::add(expanded, extent_z));
    expanded = frame.set_xmm(0, sse::add(expanded, tolerance_vec));

    __m128 neg_expanded = frame.set_xmm(1, _mm_xor_ps(expanded, sign_mask));
    const __m128 translation = memory.load128(translation_vec, transform + offsetof(OrientedTransform, translation));
    const __m128 min_world = frame.set_xmm(1, sse::add(neg_expanded, translation));
    memory.store128(min_world_store, frame.local(local_slot::min_world), min_world);

    // Begin quantizing min.x while finishing and storing max_world.
    frame.x87_push(memory.load32(min_x_load, frame.local(local_slot::min_world)));
    frame.x87_sub(memory.load32(code_origin_x0, code + offsetof(MoppCodeHeader, origin)));
    const __m128 max_world = frame.set_xmm(0, sse::add(expanded, translation));
    memory.store128(max_world_store, frame.local(local_slot::max_world), max_world);
    frame.x87_mul(memory.load32(code_scale_0, code + offsetof(MoppCodeHeader, scale)));
    frame.x87_spill_float(spill_float_0, frame.local(local_slot::scratch_a));
    frame.x87_push(memory.load32(reload_float_0, frame.local(local_slot::scratch_a)));
    frame.x87_spill_int(spill_int_0, frame.local(local_slot::scratch_b));
    std::uint32_t quantized = memory.load32(load_int_0, frame.local(local_slot::scratch_b));
    frame.x87_push(memory.load32(max_x_load, frame.local(local_slot::max_world)));
    quantized = frame.decrement_eax(quantized);
    memory.store32(cache_min_x_store, cache + offsetof(MoppQueryCache, min_q), quantized);

    // Quantize max.x, min.y, max.y, min.z (each preloads the next bound before storing).
    for (const auto &step : middle_steps) {
        const std::uint32_t current_code = memory.load32(step.cache_code, cache + offsetof(MoppQueryCache, code));
        frame.x87_sub(memory.load32(step.origin, current_code + step.origin_offset));
        frame.x87_mul(memory.load32(step.scale, current_code + offsetof(MoppCodeHeader, scale)));
        frame.x87_spill_float(step.spill_float, frame.local(local_slot::scratch_b));
        frame.x87_push(memory.load32(step.reload_float, frame.local(local_slot::scratch_b)));
        frame.x87_spill_int(step.spill_int, frame.local(local_slot::scratch_a));
        quantized = memory.load32(step.load_int, frame.local(local_slot::scratch_a));
        frame.x87_push(memory.load32(step.next_coord, frame.local(step.next_local_offset)));
        quantized = frame.decrement_eax(quantized);
        memory.store32(step.cache_store, cache + step.cache_offset, quantized);
    }

    // Quantize max.z.
    const std::uint32_t last_code = memory.load32(cache_code_5, cache + offsetof(MoppQueryCache, code));
    frame.x87_sub(memory.load32(code_origin_z1, last_code + 0x08u));
    frame.x87_mul(memory.load32(code_scale_5, last_code + offsetof(MoppCodeHeader, scale)));
    frame.x87_spill_float(spill_float_5, frame.local(local_slot::scratch_b));
    frame.x87_push(memory.load32(reload_float_5, frame.local(local_slot::scratch_b)));
    frame.x87_spill_int(spill_int_5, frame.local(local_slot::scratch_a));

    // Extract 16-bit signed high quantized intervals into the traversal variables frame.
    std::uint32_t lower_x = frame.sign_extend16_to_esi(memory.load16(high_min_x, cache + offsetof(MoppQueryCache, min_q) + 0x02u));
    std::uint32_t max_z = memory.load32(load_int_5, frame.local(local_slot::scratch_a));
    memory.store32(vars_lower_x_store, frame.local(local_slot::vars_lower + 0x00u), lower_x);

    std::uint32_t upper_x = frame.sign_extend16_to_esi(memory.load16(high_max_x, cache + offsetof(MoppQueryCache, max_q) + 0x02u));
    max_z = frame.decrement_eax(max_z);
    upper_x = frame.increment_esi(upper_x);
    memory.store32(vars_upper_x_store, frame.local(local_slot::vars_upper + 0x00u), upper_x);

    std::uint32_t lower_y = frame.sign_extend16_to_esi(memory.load16(high_min_y, cache + offsetof(MoppQueryCache, min_q) + 0x06u));
    memory.store32(vars_lower_y_store, frame.local(local_slot::vars_lower + 0x04u), lower_y);

    std::uint32_t upper_y = frame.sign_extend16_to_esi(memory.load16(high_max_y, cache + offsetof(MoppQueryCache, max_q) + 0x06u));
    memory.store32(cache_max_z_store, cache + offsetof(MoppQueryCache, max_q) + 0x08u, max_z);
    upper_y = frame.increment_esi(upper_y);
    std::uint32_t upper_z = frame.sar16_eax(max_z);
    const std::uint32_t code_data = frame.add_edx(code, mopp_code_data_offset);
    upper_z = frame.increment_eax(upper_z);
    memory.store32(vars_upper_y_store, frame.local(local_slot::vars_upper + 0x04u), upper_y);

    const std::uint32_t lower_z = frame.sign_extend16_to_esi(memory.load16(high_min_z, cache + offsetof(MoppQueryCache, min_q) + 0x0au));
    frame.push_code_data(code_data);
    memory.store32(vars_upper_z_store, frame.local(0x3cu), upper_z);
    const std::uint32_t zero = frame.zero_eax();
    frame.push_vars_pointer();
    memory.store32(vars_lower_z_store, frame.local(0x50u), lower_z);
    memory.store32(vars_prop_0_store, frame.local(0x58u), zero);
    memory.store32(vars_prop_1_store, frame.local(0x5cu), zero);
    memory.store32(vars_prop_2_store, frame.local(0x60u), zero);
    memory.store32(vars_prop_3_store, frame.local(0x64u), zero);
    memory.store32(vars_prop_4_store, frame.local(0x68u), zero);
    memory.store32(vars_prop_5_store, frame.local(0x6cu), zero);

    frame.traverse_mopp();
    frame.finish();
}

} // namespace halo2::native_mopp_oriented_aabb_query
