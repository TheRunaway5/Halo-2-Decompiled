#pragma once
// Pure native domain logic for AI grenade/vehicle danger radius query (1B92D0).
#include <cstdint>

namespace halo2::native_ai_object_callbacks_query_grenade_danger_radius {

inline constexpr std::uint32_t kDefaultRadiusConstAddr = 0x4500b8u;
inline constexpr std::uint32_t kReducedRadiusConstAddr = 0x4500b4u;
inline constexpr std::uint32_t kScaledRadiusFactorAddr = 0x46a19cu;
inline constexpr std::uint32_t kObjectHeaderArrayPtrAddr = 0x4ecbd0u;
inline constexpr std::uint32_t kActorArrayPtrAddr = 0x5020c8u;
inline constexpr std::uint32_t kActorStride = 0x888u;

namespace ai_object_callbacks_query_grenade_danger_radius {

enum class Access : unsigned {
    default_rad_r,
    obj_hdr_ptr_r,
    obj_data_ptr_r,
    obj_datum_ptr_r,
    obj_vehicle_idx_r,
    actor_hdr_ptr_r,
    actor_data_ptr_r,
    actor_vehicle_r,
    reduced_rad_r,
    out_rad_w,
    scale_factor_r,
    out_scaled_w,
};

enum class Outcome : unsigned {
    default_radius,
    reduced_radius,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint32_t def_r = memory.load32(Access::default_rad_r, kDefaultRadiusConstAddr);
    adapter.init_default_and_push_edi(def_r);
    const std::uint32_t obj_hdr = memory.load32(Access::obj_hdr_ptr_r, kObjectHeaderArrayPtrAddr);
    const std::uint32_t obj_data = memory.load32(Access::obj_data_ptr_r, obj_hdr + 0x44u);
    const std::uint32_t obj_off = adapter.compute_obj_off();
    const std::uint32_t datum = memory.load32(Access::obj_datum_ptr_r, obj_data + obj_off + 8u);
    const std::uint16_t vidx = memory.load16(Access::obj_vehicle_idx_r, datum + 0x1fcu);
    bool reduced = false;
    if (adapter.set_eax_neg1_and_is_neg1_u16(vidx)) {
        const std::uint32_t act_hdr = memory.load32(Access::actor_hdr_ptr_r, kActorArrayPtrAddr);
        const std::uint32_t act_data = memory.load32(Access::actor_data_ptr_r, act_hdr + 0x44u);
        const std::uint32_t act_off = adapter.compute_actor_off();
        const std::uint32_t act_veh = memory.load32(Access::actor_vehicle_r, act_data + act_off + 0x26cu);
        if (adapter.is_neg1_u32(act_veh)) {
            const std::uint32_t red_r = memory.load32(Access::reduced_rad_r, kReducedRadiusConstAddr);
            adapter.set_xmm0(red_r);
            reduced = true;
        }
    }
    const std::uint32_t out_rad = adapter.out_rad_ptr_and_pop_edi();
    if (out_rad != 0u) {
        memory.store32(Access::out_rad_w, out_rad, adapter.xmm0_bits());
    }
    const std::uint32_t out_sc = adapter.out_scaled_ptr();
    if (out_sc != 0u) {
        const std::uint32_t fac = memory.load32(Access::scale_factor_r, kScaledRadiusFactorAddr);
        memory.store32(Access::out_scaled_w, out_sc, adapter.mul_xmm0(fac));
    }
    adapter.finish();
    return reduced ? Outcome::reduced_radius : Outcome::default_radius;
}

} // namespace ai_object_callbacks_query_grenade_danger_radius
} // namespace halo2::native_ai_object_callbacks_query_grenade_danger_radius
