#pragma once
// Native TU1.5 AI actor cluster visibility check (1E9560).
// Pure systems logic: checks eligibility via 1E96A0, then tests whether the
// actor's unit (or any member of its swarm, when actor+0x7 is nonzero) resides
// in a cluster (+0x2C on the outermost parent object) whose bit is set in the
// caller-supplied visibility bitmask.
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_actor_cluster_visible {

inline constexpr std::uint32_t ai_actors_array_ptr = 0x5020c8u;
inline constexpr std::uint32_t swarms_array_ptr = 0x510fa8u;
inline constexpr std::uint32_t object_headers_ptr = 0x4ecbd0u;

inline constexpr std::uint32_t actor_stride = 0x888u;
inline constexpr std::uint32_t swarm_stride = 0x34u;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;

struct DataArray {
    std::byte pad0[0x44];
    std::uint32_t data;
};
static_assert(offsetof(DataArray, data) == 0x44u);

struct ActorRecord {
    std::byte pad0[0x07];
    std::uint8_t is_swarm_actor;
    std::byte pad8[0x10];
    std::uint32_t unit_handle;
    std::uint32_t swarm_handle;
    std::byte pad20[0x868];
};
static_assert(offsetof(ActorRecord, is_swarm_actor) == 0x07u);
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
    std::byte pad0[0x14];
    std::uint32_t parent_handle;
    std::byte pad18[0x14];
    std::int16_t cluster_index;
    std::byte pad2e[0x106];
    std::uint32_t link_state;
    std::byte pad138[0x02];
    std::int16_t link_offset;
};
static_assert(offsetof(ObjectRecord, parent_handle) == 0x14u);
static_assert(offsetof(ObjectRecord, cluster_index) == 0x2cu);
static_assert(offsetof(ObjectRecord, link_state) == 0x134u);
static_assert(offsetof(ObjectRecord, link_offset) == 0x13au);

enum class Access : unsigned {
    actors_array_load,
    actors_data_load,
    vis_mask_arg_load,
    actor_is_swarm_load,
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
    swarm_root_cluster_load,
    swarm_vis_word_load,
    actor_unit_handle_load,
    unit_obj_headers_load,
    unit_obj_headers_data_load,
    unit_root_datum_load,
    unit_root_cluster_load,
    unit_vis_word_load,
    count,
};

template<class Memory, class Frame>
void check_actor_cluster_visible(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t actors_arr = memory.load32(actors_array_load, ai_actors_array_ptr);
    const std::uint32_t actors_data = memory.load32(actors_data_load, actors_arr + offsetof(DataArray, data));
    frame.save_ebx_ebp();
    const std::uint32_t vis_mask = memory.load32(vis_mask_arg_load, frame.local(0x0cu));
    const std::uint32_t actor = frame.save_esi_scale_actor_and_zero_bl(actors_data);

    if (!frame.call_can_activate()) {
        frame.finish_bl_no_edi();
        return;
    }

    const std::uint32_t is_swarm = memory.load8(actor_is_swarm_load, actor + offsetof(ActorRecord, is_swarm_actor));
    if (!frame.actor_is_swarm(is_swarm)) {
        (void)memory.load32(actor_unit_handle_load, actor + offsetof(ActorRecord, unit_handle));
        const std::uint32_t root_h = frame.call_unit_root_parent();
        const std::uint32_t hdrs = memory.load32(unit_obj_headers_load, object_headers_ptr);
        const std::uint32_t hdrs_data = memory.load32(
            unit_obj_headers_data_load, hdrs + offsetof(DataArray, data));
        const std::uint32_t r_off = frame.scale_unit_root_header(root_h);
        const std::uint32_t root_obj = memory.load32(
            unit_root_datum_load, hdrs_data + r_off + offsetof(ObjectHeader, datum));
        const std::uint32_t cl = frame.sextend_unit_cluster(
            memory.load16(unit_root_cluster_load, root_obj + offsetof(ObjectRecord, cluster_index)));
        if (!frame.unit_cluster_valid(cl)) {
            frame.finish_bl_no_edi();
            return;
        }
        const std::uint32_t w_addr = frame.unit_cluster_word_addr(vis_mask, cl);
        const std::uint32_t w_val = memory.load32(unit_vis_word_load, w_addr);
        frame.finish_unit_bit_result(w_val);
        return;
    }

    const std::uint32_t swarm_h = memory.load32(actor_swarm_handle_load, actor + offsetof(ActorRecord, swarm_handle));
    if (!frame.actor_has_swarm(swarm_h)) {
        frame.finish_bl_no_edi();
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
        if (!frame.swarm_has_member(member_h)) break;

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
        const std::uint32_t cl = frame.sextend_swarm_cluster(
            memory.load16(swarm_root_cluster_load, root_obj + offsetof(ObjectRecord, cluster_index)));
        if (!frame.swarm_cluster_valid(cl)) continue;

        const std::uint32_t w_addr = frame.swarm_cluster_word_addr(vis_mask, cl);
        const std::uint32_t w_val = memory.load32(swarm_vis_word_load, w_addr);
        if (frame.swarm_cluster_bit_is_set(w_val)) break;
    }

    frame.finish_bl_with_edi();
}

} // namespace halo2::native_ai_actor_cluster_visible
