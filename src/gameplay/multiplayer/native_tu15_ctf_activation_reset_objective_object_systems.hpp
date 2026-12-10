#pragma once
// Pure native logic for CTF objective object placement reset (0x00160DA0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ctf_activation_reset_objective_object {

inline constexpr std::uint32_t kGameEngineGlobalsAddr = 0x4f63b8u;
inline constexpr std::uint32_t kGameEngineVtableTable = 0x56dfa0u;
inline constexpr std::uint32_t kObjectsDataArrayAddr = 0x4ecbd0u;
inline constexpr std::uint32_t kDefaultUpVecAddr = 0x474d10u;
inline constexpr std::uint32_t kDefaultFwdVecAddr = 0x474d08u;
inline constexpr std::uint32_t kWeaponAuxArrayAddr = 0x515f14u;
inline constexpr std::uint32_t kDropFromUnitTarget = 0xd0a00u;
inline constexpr std::uint32_t kSetObjectTransformTarget = 0xb95d0u;
inline constexpr std::uint32_t kWakeObjectPhysicsTarget = 0xb93e0u;
inline constexpr std::uint32_t kFindWeaponAuxTarget = 0x3ddc0u;
inline constexpr std::uint32_t kInvalidDatum = 0xffffffffu;

struct ResettableObjectiveObject {
    std::uint8_t pad0[0x14c];
    std::uint32_t last_holder_datum;
    std::uint32_t last_team_datum;
    std::uint32_t current_holder_datum;
    std::uint8_t pad1[0x14];
    std::uint8_t objective_flags;
};
static_assert(offsetof(ResettableObjectiveObject, last_holder_datum) == 0x14cu);
static_assert(offsetof(ResettableObjectiveObject, last_team_datum) == 0x150u);
static_assert(offsetof(ResettableObjectiveObject, current_holder_datum) == 0x154u);
static_assert(offsetof(ResettableObjectiveObject, objective_flags) == 0x16cu);

namespace ctf_activation_reset_objective_object {

enum class Access : unsigned {
    globals_r,
    etype_r,
    engine_r,
    objects_array_r,
    objects_base_r,
    object_ptr_r,
    obj_flags_r,
    holder_datum_r,
    up_vec_r,
    fwd_vec_r,
    pos_arg_r,
    aux_array_r,
    aux_base_r,
    aux_flag_w,
    obj_team_w,
    obj_holder_w,
};

enum class Outcome : unsigned {
    no_active_engine,
    reset_complete,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control, std::uint32_t obj_datum) {
    const std::uint32_t eg = memory.load32(Access::globals_r, kGameEngineGlobalsAddr);
    const std::uint32_t etype = memory.load32(Access::etype_r, eg + 0xc14u);
    const std::uint32_t engine = memory.load32(Access::engine_r, kGameEngineVtableTable + etype * 4u);
    if (!control.test_nonnull(engine)) {
        control.finish_early();
        return Outcome::no_active_engine;
    }
    const std::uint32_t slot3 = control.scale_object_slot(obj_datum);
    const std::uint32_t obj_arr = memory.load32(Access::objects_array_r, kObjectsDataArrayAddr);
    const std::uint32_t obj_base = memory.load32(Access::objects_base_r, obj_arr + 0x44u);
    control.push_edi();
    const std::uint32_t obj_ptr = memory.load32(Access::object_ptr_r, obj_base + slot3 * 4u + 8u);
    const std::uint8_t oflags = std::uint8_t(memory.load8(Access::obj_flags_r, obj_ptr + 0x16cu));
    if (control.test_held_bit(oflags)) {
        const std::uint32_t holder = memory.load32(Access::holder_datum_r, obj_ptr + 0x154u);
        control.call_drop_from_unit(holder, obj_datum);
    }
    (void)memory.load32(Access::up_vec_r, kDefaultUpVecAddr);
    (void)memory.load32(Access::fwd_vec_r, kDefaultFwdVecAddr);
    (void)memory.load32(Access::pos_arg_r, control.esp() + 8u);
    control.call_set_transform(obj_datum);
    control.call_wake_physics(obj_datum);
    const std::uint32_t aux_datum = control.call_find_aux(obj_datum);
    if (!control.is_invalid_aux(aux_datum)) {
        const std::uint32_t aux_arr = memory.load32(Access::aux_array_r, kWeaponAuxArrayAddr);
        const std::uint32_t aux_base = memory.load32(Access::aux_base_r, aux_arr + 0x44u);
        const std::uint32_t aux_off = control.scale_aux_slot(aux_datum);
        memory.store8(Access::aux_flag_w, aux_base + aux_off + 2u, 0u);
    }
    memory.store32(Access::obj_team_w, obj_ptr + 0x150u, kInvalidDatum);
    memory.store32(Access::obj_holder_w, obj_ptr + 0x14cu, kInvalidDatum);
    control.finish_pop_edi();
    return Outcome::reset_complete;
}

} // namespace ctf_activation_reset_objective_object
} // namespace halo2::native_ctf_activation_reset_objective_object
