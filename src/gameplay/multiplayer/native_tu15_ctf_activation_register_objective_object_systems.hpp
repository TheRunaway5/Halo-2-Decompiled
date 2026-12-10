#pragma once
// Pure native logic for CTF objective object registration (0x00160A90).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ctf_activation_register_objective_object {

inline constexpr std::uint32_t kGameEngineGlobalsAddr = 0x4f63b8u;
inline constexpr std::uint32_t kGameEngineVtableTable = 0x56dfa0u;
inline constexpr std::uint32_t kObjectsDataArrayAddr = 0x4ecbd0u;
inline constexpr std::uint32_t kNotifySoundTarget = 0xb7e50u;
inline constexpr std::uint32_t kAttachHolderTarget = 0x160c90u;
inline constexpr std::uint32_t kMaxTrackedObjects = 8u;
inline constexpr std::uint32_t kInvalidDatum = 0xffffffffu;

struct TrackedObjectiveEntry {
    std::uint32_t object_datum;
    std::uint16_t slot_type;
    std::uint16_t pad6;
    std::uint32_t holder_datum;
    std::uint32_t sync_time;
};
static_assert(offsetof(TrackedObjectiveEntry, object_datum) == 0x0u);
static_assert(offsetof(TrackedObjectiveEntry, slot_type) == 0x4u);
static_assert(offsetof(TrackedObjectiveEntry, holder_datum) == 0x8u);
static_assert(offsetof(TrackedObjectiveEntry, sync_time) == 0xcu);
static_assert(sizeof(TrackedObjectiveEntry) == 0x10u);

struct ObjectiveObjectFields {
    std::uint8_t pad0[0xd4];
    std::uint32_t sound_datum;
    std::uint8_t pad1[0x7c];
    std::uint32_t holder_datum;
    std::uint8_t pad2[0x14];
    std::uint8_t objective_flags;
    std::uint8_t pad3[0x11];
    std::uint16_t objective_slot_type;
};
static_assert(offsetof(ObjectiveObjectFields, sound_datum) == 0xd4u);
static_assert(offsetof(ObjectiveObjectFields, holder_datum) == 0x154u);
static_assert(offsetof(ObjectiveObjectFields, objective_flags) == 0x16cu);
static_assert(offsetof(ObjectiveObjectFields, objective_slot_type) == 0x17eu);

namespace ctf_activation_register_objective_object {

enum class Access : unsigned {
    globals_r,
    etype_r0,
    engine_r0,
    arg_datum_r,
    objects_array_r,
    objects_base_r0,
    object_ptr_r0,
    tracked_count_r,
    tracked_count_w,
    obj_flags_r,
    obj_flags_w,
    arg_type_r0,
    obj_type_w,
    objects_base_r1,
    object_ptr_r1,
    sound_datum_r,
    arg_type_r1,
    entry_type_w,
    entry_datum_w,
    entry_holder_w,
    entry_time_w,
    etype_r1,
    engine_r1,
    vtable_r,
    vtbl_fn_r,
    holder_datum_r,
};

enum class Outcome : unsigned {
    no_active_engine,
    table_full,
    registered,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    control.push_ebx();
    const std::uint32_t eg = memory.load32(Access::globals_r, kGameEngineGlobalsAddr);
    const std::uint32_t etype0 = memory.load32(Access::etype_r0, eg + 0xc14u);
    const std::uint32_t engine0 = memory.load32(Access::engine_r0, kGameEngineVtableTable + etype0 * 4u);
    const bool active = control.test_engine_and_push_ebp(engine0);
    const std::uint32_t obj_datum = memory.load32(Access::arg_datum_r, control.esp() + 0xcu);
    if (!active) {
        control.finish_no_esi();
        return Outcome::no_active_engine;
    }
    const std::uint32_t obj_arr = memory.load32(Access::objects_array_r, kObjectsDataArrayAddr);
    const std::uint32_t slot_off = control.scale_object_slot_step1(obj_datum);
    const std::uint32_t obj_base0 = memory.load32(Access::objects_base_r0, obj_arr + 0x44u);
    const std::uint32_t byte_off = control.scale_object_slot_step2_push_esi(slot_off);
    const std::uint32_t obj_ptr = memory.load32(Access::object_ptr_r0, obj_base0 + byte_off + 8u);
    const std::uint32_t count = memory.load32(Access::tracked_count_r, eg + 0xc18u);
    if (!control.below_eight(count)) {
        control.finish_pop_esi();
        return Outcome::table_full;
    }
    const std::uint32_t next_count = control.push_edi_and_inc_count(count);
    memory.store32(Access::tracked_count_w, eg + 0xc18u, next_count);
    const std::uint8_t oflags = std::uint8_t(memory.load8(Access::obj_flags_r, obj_ptr + 0x16cu));
    memory.store8(Access::obj_flags_w, obj_ptr + 0x16cu, control.or_flag40(oflags));
    const std::uint32_t entry_ptr = control.compute_entry_ptr(eg, count);
    const std::uint16_t slot_type0 = std::uint16_t(memory.load16(Access::arg_type_r0, control.esp() + 0x18u));
    memory.store16(Access::obj_type_w, obj_ptr + 0x17eu, slot_type0);
    const std::uint32_t obj_base1 = memory.load32(Access::objects_base_r1, obj_arr + 0x44u);
    const std::uint32_t obj_ptr1 = memory.load32(Access::object_ptr_r1, obj_base1 + byte_off + 8u);
    const std::uint32_t snd = memory.load32(Access::sound_datum_r, obj_ptr1 + 0xd4u);
    if (!control.is_invalid(snd)) {
        control.call_notify_sound(snd);
    }
    const std::uint16_t slot_type1 = std::uint16_t(memory.load16(Access::arg_type_r1, control.esp() + 0x18u));
    memory.store16(Access::entry_type_w, entry_ptr + 4u, slot_type1);
    control.set_eax_invalid();
    memory.store32(Access::entry_datum_w, entry_ptr + 0u, obj_datum);
    memory.store32(Access::entry_holder_w, entry_ptr + 8u, kInvalidDatum);
    memory.store32(Access::entry_time_w, entry_ptr + 0xcu, kInvalidDatum);
    const std::uint32_t etype1 = memory.load32(Access::etype_r1, eg + 0xc14u);
    const std::uint32_t engine1 = memory.load32(Access::engine_r1, kGameEngineVtableTable + etype1 * 4u);
    const std::uint32_t vt = memory.load32(Access::vtable_r, engine1);
    control.push_obj_datum(obj_datum);
    const std::uint32_t fn = memory.load32(Access::vtbl_fn_r, vt + 0x54u);
    control.call_vtable_register(fn);
    const std::uint32_t holder = memory.load32(Access::holder_datum_r, obj_ptr + 0x154u);
    if (!control.is_invalid_and_pop_edi(holder)) {
        control.call_attach_holder(obj_datum, holder);
    }
    control.finish_pop_esi();
    return Outcome::registered;
}

} // namespace ctf_activation_register_objective_object
} // namespace halo2::native_ctf_activation_register_objective_object
