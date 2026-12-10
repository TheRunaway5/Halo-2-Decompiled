#pragma once
// Native TU1.5 unit observer view reset entrypoint (158690).
// Looks up unit datum EAX via run_bcdf0(mask=3) to obtain its controlling
// player ([unit+0x13C]), resolves the local user index from players array
// (0x4F54F4, [player+0x28]), resets the user's observer block at
// (0x4F5524 + user*0x140) via run_246cf0(-1), installs callback 0x247140 and
// default timers, and applies the scenario observer speed override when active.
#include <cstddef>
#include <cstdint>

namespace halo2::native_unit_view_reset {

inline constexpr std::uint32_t players_datum_array_global = 0x4f54f4u;
inline constexpr std::uint32_t observer_table_base = 0x4f5524u;
inline constexpr std::uint32_t observer_callback_table = 0x4f5520u;
inline constexpr std::uint32_t observer_speed_table = 0x4f5518u;
inline constexpr std::uint32_t observer_flag_table = 0x4f561cu;
inline constexpr std::uint32_t observer_scale_table = 0x4f5620u;
inline constexpr std::uint32_t default_switch_timer_global = 0x46a11cu;
inline constexpr std::uint32_t scenario_active_global = 0x4ecc20u;
inline constexpr std::uint32_t unit_one_global = 0x46a0d0u;
inline constexpr std::uint32_t scenario_globals_global = 0x4ecc1cu;
inline constexpr std::uint32_t zero_float_global = 0x46a0e8u;

inline constexpr std::uint32_t object_lookup_target = 0xbcdf0u;
inline constexpr std::uint32_t observer_reset_target = 0x246cf0u;
inline constexpr std::uint32_t observer_callback_fn = 0x247140u;
inline constexpr std::uint32_t unit_type_mask = 3u;
inline constexpr std::uint32_t player_record_stride = 0x21cu;
inline constexpr std::uint32_t invalid_datum = 0xffffffffu;

struct UnitPlayerFieldLayout {
    std::byte pad_00[0x13cu];
    std::uint32_t controlling_player; // +0x13C
};
static_assert(offsetof(UnitPlayerFieldLayout, controlling_player) == 0x13cu);

struct PlayerLocalUserLayout {
    std::byte pad_00[0x28u];
    std::int16_t local_user_index; // +0x28
};
static_assert(offsetof(PlayerLocalUserLayout, local_user_index) == 0x28u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct unit_view_reset {
    enum class Access : unsigned {
        unit_player_check_read,
        unit_player_fetch_read,
        players_array_read,
        players_data_read,
        local_user_index_read,
        switch_timer_read,
        scenario_active_read,
        obs_switch_timer_write,
        unit_one_read,
        obs_callback_write,
        obs_scale_write,
        obs_flag_write,
        scenario_globals_read,
        scenario_observer_ptr_read,
        scenario_speed_read,
        zero_float_cmp_read,
        obs_speed_write,
    };

    enum class Outcome : unsigned {
        unit_not_found,
        unit_no_player,
        player_not_local,
        reset_no_scenario,
        reset_default_speed,
        reset_with_speed_override,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t unit_datum) {
        using enum Access;

        const std::uint32_t unit_ptr1 = frame.prologue_and_lookup_unit_1(unit_datum);
        if (!frame.test_nonnull(unit_ptr1)) {
            frame.finish();
            return Outcome::unit_not_found;
        }
        const std::uint32_t p1 = memory.load32(
            unit_player_check_read, at(unit_ptr1, offsetof(UnitPlayerFieldLayout, controlling_player)));
        if (!frame.is_valid_datum(p1)) {
            frame.finish();
            return Outcome::unit_no_player;
        }

        const std::uint32_t unit_ptr2 = frame.lookup_unit_2(unit_datum);
        std::uint32_t p2 = invalid_datum;
        if (frame.set_ecx_neg1_and_test_nonnull(unit_ptr2)) {
            p2 = memory.load32(
                unit_player_fetch_read, at(unit_ptr2, offsetof(UnitPlayerFieldLayout, controlling_player)));
        }

        const std::uint32_t parr = memory.load32(players_array_read, players_datum_array_global);
        const std::uint32_t pdata = memory.load32(players_data_read, at(parr, 0x44u));
        const std::uint32_t poff = frame.scale_player_datum(p2);
        const std::uint32_t u_raw = memory.load16(
            local_user_index_read, at(poff + pdata, offsetof(PlayerLocalUserLayout, local_user_index)));
        const std::uint32_t user_idx = frame.sign_extend_user_idx(u_raw);
        if (!frame.is_valid_datum(user_idx)) {
            frame.finish();
            return Outcome::player_not_local;
        }

        const std::uint32_t slot_off = frame.compute_observer_slot_and_call_reset(user_idx);
        (void)memory.load32(switch_timer_read, default_switch_timer_global);
        const std::uint32_t scen_act = memory.load32(scenario_active_read, scenario_active_global);
        const bool has_scenario = frame.test_nonnull(scen_act);
        memory.store32(obs_switch_timer_write, observer_table_base + slot_off + 0x38u, frame.xmm0_bits());
        (void)memory.load32(unit_one_read, unit_one_global);
        memory.store32(obs_callback_write, observer_callback_table + slot_off, observer_callback_fn);
        memory.store32(obs_scale_write, observer_scale_table + slot_off, frame.xmm0_bits());
        memory.store8(obs_flag_write, observer_flag_table + slot_off, 0u);
        frame.pop_edi();

        if (!has_scenario) {
            frame.finish();
            return Outcome::reset_no_scenario;
        }

        const std::uint32_t sglob = memory.load32(scenario_globals_read, scenario_globals_global);
        const std::uint32_t sobs = memory.load32(scenario_observer_ptr_read, at(sglob, 0xecu));
        frame.eval_callback_constant_checks();
        (void)memory.load32(scenario_speed_read, at(sobs, 8u));
        const std::uint32_t z_bits = memory.load32(zero_float_cmp_read, zero_float_global);
        if (frame.speed_differs_from_zero(z_bits)) {
            memory.store32(obs_speed_write, observer_speed_table + slot_off, frame.xmm0_bits());
            frame.finish();
            return Outcome::reset_with_speed_override;
        }

        frame.finish();
        return Outcome::reset_default_speed;
    }
};

} // namespace halo2::native_unit_view_reset
