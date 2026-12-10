#pragma once
// Native game logic for TU1.5 unit falling-damage update (E5C50).
// Evaluates immunity flags, computes relative vertical velocity (BC200 minus
// optional surface velocity DFE30 and platform velocity 10EEB0), checks parent
// vehicle protection, compares against the map terminal velocity threshold,
// applies lethal falling damage (158690 / D8BB0 / D8C20 / DA0D0), and deletes
// non-player units falling out of bounds when eligible (B1870 / BA570).
#include <cstdint>

namespace halo2::native_unit_falling_damage_update {

namespace globals {
inline constexpr std::uint32_t game_globals = 0x4ecc1cu;
inline constexpr std::uint32_t object_headers = 0x4ecbd0u;
inline constexpr std::uint32_t tag_instances = 0x4f0414u;
inline constexpr std::uint32_t game_options = 0x4f3218u;
} // namespace globals

inline constexpr std::uint32_t frame_size = 0x9cu;
inline constexpr std::uint32_t game_mode_skip = 2u;
inline constexpr std::uint32_t none_handle = 0xffffffffu;

enum class Access : unsigned {
    game_globals_ptr,
    object_headers_ptr,
    object_data_init,
    unit_ptr_init,
    unit_flags_134,
    falling_globals_ptr,
    falling_globals_save,
    unit_def_datum,
    tag_instances_unit,
    unit_def_ptr,
    unit_def_flags,
    obj_flags_10a_immune,
    game_options_early,
    game_mode_early,
    vel_z_init,
    unit_flags_348,
    surface_vel_z,
    platform_vel_z,
    parent_handle,
    object_data_parent,
    parent_ptr,
    parent_type_byte,
    parent_def_datum,
    tag_instances_parent,
    parent_def_ptr,
    parent_def_flags,
    vel_z_vehicle,
    unit_airborne_flag,
    falling_globals_reload,
    terminal_velocity,
    obj_flags_10a_lethal,
    unit_flag_349_read,
    unit_flag_349_write,
    player_handle_lethal,
    falling_damage_tag,
    damage_init_sentinel_store,
    damage_flags_read,
    damage_flag_b0_store,
    damage_flags_write,
    game_options_post,
    game_mode_post,
    object_flags_4,
    player_handle_post,
    count,
};

template<class Memory, class Frame>
void run(Memory &memory, Frame &frame) {
    using enum Access;

    frame.open_frame();
    const std::uint32_t gg = memory.load32(game_globals_ptr, globals::game_globals);
    frame.save_ebx_ebp();
    const std::uint32_t headers = memory.load32(object_headers_ptr, globals::object_headers);
    const std::uint32_t data0 = memory.load32(object_data_init, headers + 0x44u);
    const std::uint32_t unit_slot = frame.save_esi_edi_and_slot();
    const std::uint32_t unit = memory.load32(unit_ptr_init, data0 + unit_slot * 4u + 0x08u);

    const std::uint32_t uflags = memory.load32(unit_flags_134, unit + 0x134u);
    const std::uint32_t falling_globals = memory.load32(falling_globals_ptr, gg + 0x144u);
    const bool unit_immune = frame.test_unit_immune_flag(uflags);
    memory.store32(falling_globals_save, frame.local(0x10u), falling_globals);

    bool immune = false;
    if (unit_immune) {
        immune = true;
    } else {
        const std::uint32_t def_datum = memory.load32(unit_def_datum, unit + 0x00u);
        const std::uint32_t tags = memory.load32(tag_instances_unit, globals::tag_instances);
        const std::uint32_t tag_off = frame.tag_offset_edx(def_datum);
        const std::uint32_t def = memory.load32(unit_def_ptr, tag_off + tags + 0x08u);
        const std::uint32_t dflags = memory.load32(unit_def_flags, def + 0x1f0u);
        if (frame.test_def_immune_flag(dflags)) {
            immune = true;
        } else {
            const std::uint32_t oflags = memory.load8(obj_flags_10a_immune, unit + 0x10au);
            if (frame.test_obj_immune_flag(oflags))
                immune = true;
        }
    }
    frame.set_immune_flag(immune);

    const std::uint32_t opts0 = memory.load32(game_options_early, globals::game_options);
    const std::uint32_t mode0 = memory.load32(game_mode_early, opts0 + 0x08u);
    if (frame.early_mode_skips(mode0)) {
        frame.finish();
        return;
    }

    frame.query_velocity_init();
    frame.load_vz(memory.load32(vel_z_init, frame.local(0x1cu)));

    frame.clear_edx();
    const std::uint32_t f348 = memory.load16(unit_flags_348, unit + 0x348u);
    if (frame.has_surface_velocity_flag(f348)) {
        if (frame.query_surface_velocity())
            frame.sub_vz(memory.load32(surface_vel_z, frame.local(0x20u)));
    }

    if (frame.query_platform_velocity())
        frame.sub_vz(memory.load32(platform_vel_z, frame.local(0x1cu)));

    if (!frame.skip_parent_because_immune()) {
        const std::uint32_t parent_h = memory.load32(parent_handle, unit + 0x14u);
        if (frame.has_parent_handle(parent_h)) {
            const std::uint32_t pslot = frame.parent_slot_index(parent_h);
            const std::uint32_t pdata = memory.load32(object_data_parent, headers + 0x44u);
            const std::uint32_t parent = memory.load32(parent_ptr, pdata + pslot * 4u + 0x08u);
            const std::uint32_t ptype = memory.load8(parent_type_byte, parent + 0xaau);
            if (frame.parent_is_vehicle(ptype)) {
                const std::uint32_t pdatum = memory.load32(parent_def_datum, parent + 0x00u);
                const std::uint32_t ptags = memory.load32(tag_instances_parent, globals::tag_instances);
                const std::uint32_t poff = frame.tag_offset_eax(pdatum);
                const std::uint32_t pdef = memory.load32(parent_def_ptr, poff + ptags + 0x08u);
                const std::uint32_t pvflags = memory.load32(parent_def_flags, pdef + 0x1ecu);
                if (frame.vehicle_protects_occupants(pvflags)) {
                    frame.finish();
                    return;
                }
                frame.query_velocity_vehicle();
                frame.load_vz(memory.load32(vel_z_vehicle, frame.local(0x1cu)));
            }
        }
    }

    const std::uint32_t airborne = memory.load8(unit_airborne_flag, unit + 0x3dcu);
    if (!frame.is_airborne(airborne)) {
        frame.finish();
        return;
    }

    const std::uint32_t fg = memory.load32(falling_globals_reload, frame.local(0x10u));
    const std::uint32_t term_vel = memory.load32(terminal_velocity, fg + 0x5cu);
    if (!frame.exceeds_terminal_velocity(term_vel)) {
        frame.finish();
        return;
    }

    if (frame.should_check_lethal_damage()) {
        const std::uint32_t oflags = memory.load8(obj_flags_10a_lethal, unit + 0x10au);
        if (frame.can_apply_lethal_damage(oflags)) {
            const std::uint32_t f349 = memory.load8(unit_flag_349_read, unit + 0x349u);
            memory.store8(unit_flag_349_write, unit + 0x349u, frame.or_flag_349(f349));

            const std::uint32_t ph = memory.load32(player_handle_lethal, unit + 0x13cu);
            if (frame.has_player_for_view_reset(ph))
                frame.reset_player_view();

            const std::uint32_t dmg_tag = memory.load32(falling_damage_tag, fg + 0x28u);
            frame.prepare_damage_init(dmg_tag);
            memory.store16(damage_init_sentinel_store, frame.local(0xa4u), 0xffffu);
            frame.init_damage_data();

            const std::uint32_t dmg_flags = memory.load32(damage_flags_read, frame.local(0x28u));
            const std::uint32_t updated_flags = frame.stage_damage_apply(dmg_flags);
            memory.store8(damage_flag_b0_store, frame.local(0xb0u), 1u);
            memory.store32(damage_flags_write, frame.local(0x30u), updated_flags);
            frame.apply_falling_damage();
        }
    }

    const std::uint32_t opts1 = memory.load32(game_options_post, globals::game_options);
    const std::uint32_t mode1 = memory.load32(game_mode_post, opts1 + 0x08u);
    if (!frame.post_mode_skips(mode1)) {
        const std::uint32_t of4 = memory.load32(object_flags_4, unit + 0x04u);
        if (frame.has_post_delete_flag(of4)) {
            const std::uint32_t ph = memory.load32(player_handle_post, unit + 0x13cu);
            if (frame.post_has_no_player(ph)) {
                if (frame.can_delete_falling_unit())
                    frame.delete_falling_unit();
            }
        }
    }

    frame.finish();
}

} // namespace halo2::native_unit_falling_damage_update
