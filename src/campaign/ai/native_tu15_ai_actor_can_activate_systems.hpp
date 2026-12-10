#pragma once
// Native TU1.5 AI actor activation eligibility check (1E96A0).
// Pure systems logic: checks if an AI actor has a unit (+0x18) or swarm
// (+0x1C) whose outermost parent object (via BCFB0 for units or parent-chain
// walk for swarm members) has neither flag bit 18 nor flag bit 7 set.
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_actor_can_activate {

inline constexpr std::uint32_t ai_actors_array_ptr = 0x5020c8u;
inline constexpr std::uint32_t object_headers_ptr = 0x4ecbd0u;
inline constexpr std::uint32_t swarms_array_ptr = 0x510fa8u;

inline constexpr std::uint32_t actor_stride = 0x888u;
inline constexpr std::uint32_t swarm_stride = 0x34u;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;
inline constexpr std::uint32_t obj_flag_bit18_shift = 0x12u;
inline constexpr std::uint32_t obj_flag_bit7_shift = 0x07u;

struct DataArray {
    std::byte pad0[0x44];
    std::uint32_t data;
};
static_assert(offsetof(DataArray, data) == 0x44u);

struct ActorRecord {
    std::byte pad0[0x18];
    std::uint32_t unit_handle;
    std::uint32_t swarm_handle;
    std::byte pad20[0x868];
};
static_assert(offsetof(ActorRecord, unit_handle) == 0x18u);
static_assert(offsetof(ActorRecord, swarm_handle) == 0x1cu);
static_assert(sizeof(ActorRecord) == actor_stride);

struct SwarmRecord {
    std::byte pad0[0x18];
    std::uint32_t first_member_obj;
    std::byte pad1c[0x18];
};
static_assert(offsetof(SwarmRecord, first_member_obj) == 0x18u);
static_assert(sizeof(SwarmRecord) == swarm_stride);

struct ObjectHeader {
    std::byte pad0[0x08];
    std::uint32_t datum;
};
static_assert(offsetof(ObjectHeader, datum) == 0x08u);

struct ObjectRecord {
    std::byte pad0[0x04];
    std::uint32_t flags;
    std::byte pad8[0x0c];
    std::uint32_t parent_handle;
    std::byte pad18[0x11c];
    std::uint32_t link_state;
    std::byte pad138[0x02];
    std::int16_t link_offset;
};
static_assert(offsetof(ObjectRecord, flags) == 0x04u);
static_assert(offsetof(ObjectRecord, parent_handle) == 0x14u);
static_assert(offsetof(ObjectRecord, link_state) == 0x134u);
static_assert(offsetof(ObjectRecord, link_offset) == 0x13au);

enum class Access : unsigned {
    actors_array_load,
    actors_data_load,
    actor_unit_handle_load,
    unit_obj_headers_load,
    unit_obj_headers_data_load,
    unit_root_datum_load,
    unit_root_flags_load,
    actor_swarm_handle_load,
    swarms_array_load,
    swarms_data_load,
    swarm_first_member_load,
    swarm_obj_headers_load,
    swarm_obj_headers_data_load,
    swarm_member_datum_load,
    swarm_member_link_state_load,
    swarm_member_link_off_load,
    swarm_member_next_load,
    swarm_parent_datum_load,
    swarm_parent_handle_load,
    swarm_root_datum_load,
    swarm_root_flags_load,
    count,
};

template<class Memory, class Frame>
void check_actor_can_activate(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t actors_arr = memory.load32(actors_array_load, ai_actors_array_ptr);
    const std::uint32_t actor_off = frame.scale_actor_and_save();
    const std::uint32_t actors_data = memory.load32(actors_data_load, actors_arr + offsetof(DataArray, data));
    const std::uint32_t unit_h = memory.load32(
        actor_unit_handle_load, actor_off + actors_data + offsetof(ActorRecord, unit_handle));
    const std::uint32_t actor = frame.add_actor_base_zero_bl_and_cmp_unit(actor_off, actors_data, unit_h);

    if (frame.actor_has_unit()) {
        const std::uint32_t root_h = frame.call_root_parent();
        const std::uint32_t hdr_off = frame.scale_unit_header(root_h);
        const std::uint32_t hdrs = memory.load32(unit_obj_headers_load, object_headers_ptr);
        const std::uint32_t hdrs_data = memory.load32(
            unit_obj_headers_data_load, hdrs + offsetof(DataArray, data));
        const std::uint32_t root_obj = memory.load32(
            unit_root_datum_load, hdrs_data + hdr_off + offsetof(ObjectHeader, datum));
        const std::uint32_t flags = memory.load32(unit_root_flags_load, root_obj + offsetof(ObjectRecord, flags));
        if (frame.unit_root_flags_allow(flags)) {
            frame.finish_unit_true();
            return;
        }
        frame.finish_false_no_edi();
        return;
    }

    const std::uint32_t swarm_h = memory.load32(actor_swarm_handle_load, actor + offsetof(ActorRecord, swarm_handle));
    if (!frame.actor_has_swarm(swarm_h)) {
        frame.finish_false_no_edi();
        return;
    }

    const std::uint32_t swarms_arr = memory.load32(swarms_array_load, swarms_array_ptr);
    const std::uint32_t swarms_data = memory.load32(swarms_data_load, swarms_arr + offsetof(DataArray, data));
    const std::uint32_t swarm_off = frame.scale_swarm_handle(swarm_h);
    std::uint32_t member_h = memory.load32(
        swarm_first_member_load, swarm_off + swarms_data + offsetof(SwarmRecord, first_member_obj));
    frame.save_edi();
    const std::uint32_t obj_hdrs = memory.load32(swarm_obj_headers_load, object_headers_ptr);

    for (;;) {
        if (!frame.swarm_has_member(member_h)) {
            frame.finish_false_with_edi();
            return;
        }

        const std::uint32_t hdrs_data = memory.load32(
            swarm_obj_headers_data_load, obj_hdrs + offsetof(DataArray, data));
        const std::uint32_t m_off = frame.scale_member_header(member_h);
        const std::uint32_t member_obj = memory.load32(
            swarm_member_datum_load, hdrs_data + m_off + offsetof(ObjectHeader, datum));
        std::uint32_t walk_h = frame.copy_member_to_eax(member_h);

        const std::uint32_t link_state = memory.load32(
            swarm_member_link_state_load, member_obj + offsetof(ObjectRecord, link_state));
        if (frame.member_link_state_is_zero(link_state)) {
            const std::uint32_t link_off = frame.sextend_link_off(
                memory.load16(swarm_member_link_off_load, member_obj + offsetof(ObjectRecord, link_offset)));
            const std::uint32_t link_ptr = frame.add_link_base(link_off, member_obj);
            if (frame.link_ptr_nonnull()) {
                member_h = memory.load32(swarm_member_next_load, link_ptr + 0x0cu);
            } else {
                member_h = frame.set_member_end();
            }
        } else {
            member_h = frame.set_member_end();
        }

        std::uint32_t root_h = frame.init_root_walk(walk_h);
        if (frame.walk_handle_valid()) {
            for (;;) {
                root_h = frame.set_root_candidate(walk_h);
                const std::uint32_t p_off = frame.scale_parent_header(walk_h);
                const std::uint32_t cur_obj = memory.load32(
                    swarm_parent_datum_load, hdrs_data + p_off + offsetof(ObjectHeader, datum));
                walk_h = memory.load32(swarm_parent_handle_load, cur_obj + offsetof(ObjectRecord, parent_handle));
                if (!frame.parent_walk_continue(walk_h)) break;
            }
        }

        const std::uint32_t r_off = frame.scale_root_header(root_h);
        const std::uint32_t root_obj = memory.load32(
            swarm_root_datum_load, hdrs_data + r_off + offsetof(ObjectHeader, datum));
        const std::uint32_t flags = memory.load32(swarm_root_flags_load, root_obj + offsetof(ObjectRecord, flags));
        if (frame.swarm_root_flags_allow(flags)) {
            frame.finish_swarm_true();
            return;
        }
    }
}

} // namespace halo2::native_ai_actor_can_activate
