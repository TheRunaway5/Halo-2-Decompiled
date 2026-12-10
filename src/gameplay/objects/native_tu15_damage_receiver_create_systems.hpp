#pragma once
// Native TU1.5 damage receiver actor creation (1E9290).
// Creates a damage-tracking AI actor for an object via 0x209120 / 0x1E8B00,
// inheriting parent squad/flag from the object's existing actor (+0x12C) if
// present, initializing unassigned actors via 0x1E9460, and attaching biped
// seat/vehicle tracking via 0xE7E30 / 0x10EEB0 / 0x299EF0 (RET 12).
#include <cstddef>
#include <cstdint>

namespace halo2::native_damage_receiver_create {

inline constexpr std::uint32_t stack_frame_bytes = 0x74u;
inline constexpr std::uint32_t object_header_array_global = 0x4ecbd0u;
inline constexpr std::uint32_t actors_array_global = 0x5020c8u;
inline constexpr std::uint32_t game_time_global = 0x51df54u;
inline constexpr std::uint32_t array_data_offset = 0x44u;
inline constexpr std::uint32_t header_ptr_offset = 0x8u;
inline constexpr std::uint32_t actor_entry_stride = 0x888u;
inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint32_t desc_type_value = 2u;
inline constexpr std::uint32_t default_team_value = 3u;

inline constexpr std::uint32_t desc_init_target = 0x209120u;
inline constexpr std::uint32_t actor_create_target = 0x1e8b00u;
inline constexpr std::uint32_t actor_activate_target = 0x1e9460u;
inline constexpr std::uint32_t biped_eligible_target = 0xe7e30u;
inline constexpr std::uint32_t seat_query_target = 0x10eeb0u;
inline constexpr std::uint32_t prop_attach_target = 0x299ef0u;

struct ObjectReceiverLinkLayout {
    std::byte pad_00[0xaa];
    std::uint8_t object_type;  // +0xaa
    std::byte pad_ab[0x81];
    std::uint32_t actor_datum; // +0x12c
};
static_assert(offsetof(ObjectReceiverLinkLayout, object_type) == 0xaau);
static_assert(offsetof(ObjectReceiverLinkLayout, actor_datum) == 0x12cu);

struct ActorRecordLayout {
    std::byte pad_00[0x7];
    std::uint8_t active_flag;  // +0x07
    std::byte pad_08[0x4];
    std::uint8_t parent_flag;  // +0x0c
    std::byte pad_0d[0xf];
    std::uint32_t prop_handle; // +0x1c
    std::byte pad_20[0xc];
    std::uint16_t init_tick;   // +0x2c
    std::byte pad_2e[0x2];
    std::uint32_t squad_datum; // +0x30
    std::byte pad_34[0x8];
    std::uint8_t ready_flag;   // +0x3c
};
static_assert(offsetof(ActorRecordLayout, active_flag) == 0x7u);
static_assert(offsetof(ActorRecordLayout, parent_flag) == 0xcu);
static_assert(offsetof(ActorRecordLayout, prop_handle) == 0x1cu);
static_assert(offsetof(ActorRecordLayout, init_tick) == 0x2cu);
static_assert(offsetof(ActorRecordLayout, squad_datum) == 0x30u);
static_assert(offsetof(ActorRecordLayout, ready_flag) == 0x3cu);

struct GameTimeShortLayout {
    std::byte pad_00[0x2];
    std::uint16_t tick_word; // +0x02
};
static_assert(offsetof(GameTimeShortLayout, tick_word) == 0x2u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct damage_receiver_create {
    enum class Access : unsigned {
        object_array_ptr,
        object_headers_ptr,
        team_param_arg,
        object_datum_arg,
        object_ptr_read,
        local_obj_ptr_spill,
        pos_x_read,
        pos_y_read,
        pos_z_read,
        desc_pos_x_write,
        desc_pos_y_write,
        desc_pos_z_write,
        desc_word30_write,
        desc_zero34_write,
        desc_zero38_write,
        desc_type3c_write,
        desc_team4e_write,
        desc_team4e_default,
        local_obj_ptr_reload0,
        object_actor_datum_read,
        actors_array_ptr0,
        actors_data_ptr0,
        owner_actor_squad_read,
        owner_actor_flag_read,
        receiver_tag_arg,
        actors_array_ptr1,
        actors_data_ptr1,
        new_actor_squad_read,
        game_time_ptr,
        game_tick_word_read,
        actor_tick_write,
        actor_ready_flag_write,
        actor_active_flag_read,
        actor_parent_flag_write,
        actor_prop_check_read,
        local_obj_ptr_reload1,
        object_type_byte_read,
        object_datum_reload,
        actor_prop_attach_read,
    };

    enum class Outcome : unsigned {
        create_failed,
        inactive_actor,
        invalid_prop,
        non_biped_object,
        biped_ineligible,
        seat_query_failed,
        attached_prop,
    };

    struct Kept {
        std::uint32_t parent_flag_reg;
        std::uint32_t team_or_neg1;
        std::uint32_t pos_or_actor;
        std::uint32_t squad_or_new_actor;
    };

    template<class Memory, class Frame>
    static Outcome create(Memory &memory, Frame &frame, std::uint32_t pos_ptr) {
        using enum Access;

        frame.open_frame();
        const std::uint32_t obj_arr = memory.load32(object_array_ptr, object_header_array_global);
        const std::uint32_t obj_hdrs = memory.load32(object_headers_ptr, at(obj_arr, array_data_offset));
        frame.push_ebx_ebp();
        const std::uint32_t team_word = memory.load16(team_param_arg, frame.esp_offset(0x88u));
        frame.push_esi_set_pos(pos_ptr);
        const std::uint32_t obj_datum = memory.load32(object_datum_arg, frame.esp_offset(0x84u));
        const std::uint32_t slot_words = frame.slot_triple_index(obj_datum);
        const std::uint32_t obj_ptr = memory.load32(object_ptr_read, obj_hdrs + slot_words * 4u + header_ptr_offset);
        frame.push_edi();
        memory.store32(local_obj_ptr_spill, frame.esp_offset(0x10u), obj_ptr);

        Kept kept{};
        frame.init_desc_defaults_and_call(kept);

        const bool team_positive = frame.test_team_positive(kept.team_or_neg1);
        const std::uint32_t px = memory.load32(pos_x_read, kept.pos_or_actor);
        const std::uint32_t py = memory.load32(pos_y_read, at(kept.pos_or_actor, 4u));
        const std::uint32_t pz = memory.load32(pos_z_read, at(kept.pos_or_actor, 8u));
        const std::uint32_t zero_f = frame.zero_xmm0();
        memory.store32(desc_pos_x_write, frame.esp_offset(0x24u), px);
        memory.store32(desc_pos_y_write, frame.esp_offset(0x28u), py);
        memory.store32(desc_pos_z_write, frame.esp_offset(0x2cu), pz);
        memory.store16(desc_word30_write, frame.esp_offset(0x30u), 0xffffu);
        memory.store32(desc_zero34_write, frame.esp_offset(0x34u), zero_f);
        memory.store32(desc_zero38_write, frame.esp_offset(0x38u), zero_f);
        memory.store32(desc_type3c_write, frame.esp_offset(0x3cu), desc_type_value);
        memory.store16(desc_team4e_write, frame.esp_offset(0x4eu), kept.team_or_neg1 & 0xffffu);
        if (team_positive) {
            frame.mark_team_kept();
        } else {
            frame.mark_team_defaulted();
            memory.store16(desc_team4e_default, frame.esp_offset(0x4eu), default_team_value);
        }

        const std::uint32_t obj_ptr2 = memory.load32(local_obj_ptr_reload0, frame.esp_offset(0x10u));
        const std::uint32_t owner_actor =
            memory.load32(object_actor_datum_read, at(obj_ptr2, offsetof(ObjectReceiverLinkLayout, actor_datum)));
        if (!frame.is_invalid_datum(owner_actor)) {
            frame.mark_has_owner_actor();
            const std::uint32_t arr0 = memory.load32(actors_array_ptr0, actors_array_global);
            const std::uint32_t data0 = memory.load32(actors_data_ptr0, at(arr0, array_data_offset));
            const std::uint32_t aoff = frame.actor_offset_eax(owner_actor);
            kept.squad_or_new_actor =
                memory.load32(owner_actor_squad_read, at(data0 + aoff, offsetof(ActorRecordLayout, squad_datum)));
            const std::uint32_t pflag =
                memory.load8(owner_actor_flag_read, at(data0 + aoff, offsetof(ActorRecordLayout, parent_flag)));
            kept.parent_flag_reg = (kept.parent_flag_reg & 0xffffff00u) | (pflag & 0xffu);
            frame.add_actor_eax_base(aoff, data0);
        } else {
            frame.mark_no_owner_actor();
        }

        const std::uint32_t recv_tag = memory.load32(receiver_tag_arg, frame.esp_offset(0x8cu));
        const std::uint32_t new_actor = frame.call_actor_create(recv_tag, kept);
        if (frame.is_invalid_datum(new_actor)) {
            frame.close_frame(new_actor);
            return Outcome::create_failed;
        }

        const std::uint32_t arr1 = memory.load32(actors_array_ptr1, actors_array_global);
        const std::uint32_t data1 = memory.load32(actors_data_ptr1, at(arr1, array_data_offset));
        const std::uint32_t new_off = frame.actor_offset_esi(new_actor);
        const std::uint32_t new_squad =
            memory.load32(new_actor_squad_read, at(data1 + new_off, offsetof(ActorRecordLayout, squad_datum)));
        kept.pos_or_actor = frame.add_actor_esi_base(new_off, data1);
        kept.team_or_neg1 = frame.set_ebp_invalid();

        if (frame.cmp_equal(new_squad, kept.team_or_neg1)) {
            frame.mark_actor_activated();
            const std::uint32_t gt = memory.load32(game_time_ptr, game_time_global);
            const std::uint32_t tick_w =
                memory.load16(game_tick_word_read, at(gt, offsetof(GameTimeShortLayout, tick_word)));
            memory.store16(actor_tick_write, at(kept.pos_or_actor, offsetof(ActorRecordLayout, init_tick)), tick_w);
            frame.prepare_activate_regs(kept.squad_or_new_actor);
            memory.store8(actor_ready_flag_write, at(kept.pos_or_actor, offsetof(ActorRecordLayout, ready_flag)), 1u);
            frame.call_actor_activate(kept);
        } else {
            frame.mark_actor_already_assigned();
        }

        const std::uint32_t active =
            memory.load8(actor_active_flag_read, at(kept.pos_or_actor, offsetof(ActorRecordLayout, active_flag)));
        const bool is_active = frame.test_byte_nonzero(active);
        memory.store8(actor_parent_flag_write, at(kept.pos_or_actor, offsetof(ActorRecordLayout, parent_flag)),
                      kept.parent_flag_reg & 0xffu);
        if (!is_active) {
            frame.close_frame(kept.squad_or_new_actor);
            return Outcome::inactive_actor;
        }

        const std::uint32_t prop0 =
            memory.load32(actor_prop_check_read, at(kept.pos_or_actor, offsetof(ActorRecordLayout, prop_handle)));
        if (frame.cmp_equal(prop0, kept.team_or_neg1)) {
            frame.close_frame(kept.squad_or_new_actor);
            return Outcome::invalid_prop;
        }

        const std::uint32_t obj_ptr3 = memory.load32(local_obj_ptr_reload1, frame.esp_offset(0x10u));
        const std::uint32_t obj_type =
            memory.load8(object_type_byte_read, at(obj_ptr3, offsetof(ObjectReceiverLinkLayout, object_type)));
        if (!frame.is_biped_object_type(obj_type)) {
            frame.close_frame(kept.squad_or_new_actor);
            return Outcome::non_biped_object;
        }

        const std::uint32_t obj_d2 = memory.load32(object_datum_reload, frame.esp_offset(0x88u));
        kept.parent_flag_reg = obj_d2;
        if (!frame.call_biped_eligible(obj_d2, kept)) {
            frame.close_frame(kept.squad_or_new_actor);
            return Outcome::biped_ineligible;
        }

        if (!frame.call_seat_query(kept)) {
            frame.close_frame(kept.squad_or_new_actor);
            return Outcome::seat_query_failed;
        }

        (void)memory.load32(actor_prop_attach_read, at(kept.pos_or_actor, offsetof(ActorRecordLayout, prop_handle)));
        frame.call_prop_attach(kept);
        frame.close_frame(kept.squad_or_new_actor);
        return Outcome::attached_prop;
    }
};

} // namespace halo2::native_damage_receiver_create
