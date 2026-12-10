#pragma once
// Native TU1.5 observer view state reset (246CF0).
// Initializes an ObserverStateLayout (EAX) for local user EDX and reset mode
// arg0: copies camera position from the user's camera slot (0x4F655C + user*0x358)
// or 0, draws 3 LCG random floats from [0x4F3CD8]+4 via x87, sets observer
// timers and player/unit handles (+0x28..+0x3D), and either assigns the player's
// live unit, dead unit, or invokes run_247090 to cycle to a spectator target.
#include <cstddef>
#include <cstdint>

namespace halo2::native_observer_view_reset {

inline constexpr std::uint32_t camera_valid_flag_global = 0x474c24u;
inline constexpr std::uint32_t camera_array_base = 0x4f655cu;
inline constexpr std::uint32_t camera_slot_stride = 0x358u;
inline constexpr std::uint32_t default_fov_global = 0x55d6e4u;
inline constexpr std::uint32_t rng_globals_ptr_global = 0x4f3cd8u;
inline constexpr std::uint32_t u32_fixup_global = 0x46a0c8u;
inline constexpr std::uint32_t inv_65536_global = 0x46a160u;
inline constexpr std::uint32_t param_a_scale_global = 0x46a120u;
inline constexpr std::uint32_t param_a_bias_global = 0x46a11cu;
inline constexpr std::uint32_t param_b_scale_global = 0x44923cu;
inline constexpr std::uint32_t sp_timer_default_global = 0x46a0e4u;
inline constexpr std::uint32_t param_c_scale_global = 0x46a6f8u;
inline constexpr std::uint32_t param_c_bias_global = 0x46a6f4u;
inline constexpr std::uint32_t far_timer_global = 0x45695cu;
inline constexpr std::uint32_t game_options_ptr_global = 0x4f3218u;
inline constexpr std::uint32_t mp_timer_default_global = 0x46a108u;
inline constexpr std::uint32_t players_globals_ptr_global = 0x4f54f0u;
inline constexpr std::uint32_t players_datum_array_global = 0x4f54f4u;

inline constexpr std::uint32_t cycle_target_fn = 0x247090u;

inline constexpr std::uint32_t lcg_multiplier = 0x19660du;
inline constexpr std::uint32_t lcg_increment = 0x3c6ef35fu;
inline constexpr std::uint32_t player_record_stride = 0x21cu;
inline constexpr std::uint32_t game_mode_multiplayer = 2u;
inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint32_t stack_cleanup_bytes = 4u;

struct ObserverResetLayout {
    float pos_x;                   // +0x00
    float pos_y;                   // +0x04
    float pos_z;                   // +0x08
    std::byte pad_0c[0x0cu];
    float rand_yaw;                // +0x18
    float rand_pitch;              // +0x1C
    float rand_dist;               // +0x20
    float fov_or_scale;            // +0x24
    float focus_timer;             // +0x28
    std::uint32_t owner_player;    // +0x2C
    std::uint32_t spectate_player; // +0x30
    std::uint32_t spectate_unit;   // +0x34
    float switch_timer;            // +0x38
    std::uint8_t settled_flag;     // +0x3C
    std::uint8_t local_user_byte;  // +0x3D
};
static_assert(offsetof(ObserverResetLayout, rand_yaw) == 0x18u);
static_assert(offsetof(ObserverResetLayout, rand_pitch) == 0x1cu);
static_assert(offsetof(ObserverResetLayout, rand_dist) == 0x20u);
static_assert(offsetof(ObserverResetLayout, fov_or_scale) == 0x24u);
static_assert(offsetof(ObserverResetLayout, focus_timer) == 0x28u);
static_assert(offsetof(ObserverResetLayout, owner_player) == 0x2cu);
static_assert(offsetof(ObserverResetLayout, spectate_player) == 0x30u);
static_assert(offsetof(ObserverResetLayout, spectate_unit) == 0x34u);
static_assert(offsetof(ObserverResetLayout, switch_timer) == 0x38u);
static_assert(offsetof(ObserverResetLayout, settled_flag) == 0x3cu);
static_assert(offsetof(ObserverResetLayout, local_user_byte) == 0x3du);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct observer_view_reset {
    enum class Access : unsigned {
        cam_valid_flag_read,
        cam_pos_x_read,
        default_fov_read,
        obs_pos_x_write,
        cam_pos_y_read,
        obs_pos_y_write,
        cam_pos_z_read,
        obs_pos_z_write,
        rng_globals_read,
        obs_fov_write,
        lcg1_seed_read,
        lcg1_seed_write,
        lcg1_local_write,
        lcg1_local_fild,
        lcg1_fixup_read,
        lcg1_inv65k_read,
        lcg1_scale_read,
        lcg1_bias_read,
        obs_rand_dist_write,
        lcg2_seed_read,
        lcg2_seed_write,
        lcg2_local_write,
        lcg2_local_fild,
        lcg2_fixup_read,
        lcg2_inv65k_read,
        lcg2_scale_read,
        obs_rand_yaw_write,
        lcg3_seed_read,
        lcg3_seed_write,
        lcg3_local_write,
        lcg3_local_fild,
        lcg3_fixup_read,
        lcg3_inv65k_read,
        arg_flag_read,
        sp_timer_read,
        lcg3_scale_read,
        obs_focus_timer_write,
        lcg3_bias_read,
        obs_rand_pitch_write,
        far_timer_read,
        game_options_read,
        game_mode_read,
        mp_timer_read,
        obs_switch_timer_write,
        players_globals_read,
        local_player_datum_read,
        obs_owner_player_write,
        obs_spectate_player_write,
        obs_spectate_unit_init_write,
        obs_settled_flag_write,
        obs_user_byte_write,
        players_array_read,
        players_data_read,
        player_live_unit_read,
        obs_live_unit_write,
        player_dead_unit_read,
        obs_dead_unit_write,
    };

    enum class Outcome : unsigned {
        no_player_assigned,
        live_unit_assigned,
        dead_unit_assigned,
        cycled_observer_target,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t obs, std::uint32_t user_idx) {
        using enum Access;

        frame.prologue_save_and_zero_eax(obs);
        std::uint32_t cam_ptr = 0u;
        if (frame.is_valid_datum(user_idx)) {
            const std::uint32_t cflag = memory.load16(cam_valid_flag_read, camera_valid_flag_global);
            if (frame.is_valid_flag16(cflag)) {
                cam_ptr = frame.compute_camera_ptr(user_idx);
            }
        }

        const std::uint32_t px = memory.load32(cam_pos_x_read, at(cam_ptr, 0u));
        (void)memory.load32(default_fov_read, default_fov_global);
        frame.set_ecx_obs(obs);
        memory.store32(obs_pos_x_write, at(obs, offsetof(ObserverResetLayout, pos_x)), px);
        const std::uint32_t py = memory.load32(cam_pos_y_read, at(cam_ptr, 4u));
        memory.store32(obs_pos_y_write, at(obs, offsetof(ObserverResetLayout, pos_y)), py);
        const std::uint32_t pz = memory.load32(cam_pos_z_read, at(cam_ptr, 8u));
        memory.store32(obs_pos_z_write, at(obs, offsetof(ObserverResetLayout, pos_z)), pz);

        const std::uint32_t rng = memory.load32(rng_globals_read, rng_globals_ptr_global);
        memory.store32(obs_fov_write, at(obs, offsetof(ObserverResetLayout, fov_or_scale)), frame.xmm0_bits());

        // Draw 1 -> rand_dist (+0x20)
        {
            const std::uint32_t s1 = memory.load32(lcg1_seed_read, at(rng, 4u));
            const std::uint32_t n1 = frame.step_lcg(s1);
            memory.store32(lcg1_seed_write, at(rng, 4u), n1);
            const std::uint32_t hi1 = frame.extract_lcg_hi16(n1);
            memory.store32(lcg1_local_write, frame.esp_off(8u), hi1);
            const std::uint32_t f1 = memory.load32(lcg1_local_fild, frame.esp_off(8u));
            if (frame.x87_fild_and_needs_fixup(f1)) {
                const std::uint32_t fix = memory.load32(lcg1_fixup_read, u32_fixup_global);
                frame.x87_add_float(fix);
            }
            frame.x87_mul_float(memory.load32(lcg1_inv65k_read, inv_65536_global));
            frame.x87_mul_float(memory.load32(lcg1_scale_read, param_a_scale_global));
            frame.x87_add_float(memory.load32(lcg1_bias_read, param_a_bias_global));
            memory.store32(obs_rand_dist_write, at(obs, offsetof(ObserverResetLayout, rand_dist)), frame.x87_spill_pop());
        }

        // Draw 2 -> rand_yaw (+0x18)
        {
            const std::uint32_t s2 = memory.load32(lcg2_seed_read, at(rng, 4u));
            const std::uint32_t n2 = frame.step_lcg(s2);
            memory.store32(lcg2_seed_write, at(rng, 4u), n2);
            const std::uint32_t hi2 = frame.extract_lcg_hi16(n2);
            memory.store32(lcg2_local_write, frame.esp_off(8u), hi2);
            const std::uint32_t f2 = memory.load32(lcg2_local_fild, frame.esp_off(8u));
            if (frame.x87_fild_and_needs_fixup(f2)) {
                const std::uint32_t fix = memory.load32(lcg2_fixup_read, u32_fixup_global);
                frame.x87_add_float(fix);
            }
            frame.x87_mul_float(memory.load32(lcg2_inv65k_read, inv_65536_global));
            frame.x87_mul_float(memory.load32(lcg2_scale_read, param_b_scale_global));
            memory.store32(obs_rand_yaw_write, at(obs, offsetof(ObserverResetLayout, rand_yaw)), frame.x87_spill_pop());
        }

        // Draw 3 -> rand_pitch (+0x1C), interleaved with arg_flag & focus_timer (+0x28)
        bool arg_is_neg1 = false;
        {
            const std::uint32_t s3 = memory.load32(lcg3_seed_read, at(rng, 4u));
            const std::uint32_t n3 = frame.step_lcg(s3);
            memory.store32(lcg3_seed_write, at(rng, 4u), n3);
            const std::uint32_t hi3 = frame.extract_lcg_hi16(n3);
            memory.store32(lcg3_local_write, frame.esp_off(8u), hi3);
            const std::uint32_t f3 = memory.load32(lcg3_local_fild, frame.esp_off(8u));
            if (frame.x87_fild_and_needs_fixup(f3)) {
                const std::uint32_t fix = memory.load32(lcg3_fixup_read, u32_fixup_global);
                frame.x87_add_float(fix);
            }
            frame.x87_mul_float(memory.load32(lcg3_inv65k_read, inv_65536_global));
            const std::uint32_t arg_flag = memory.load32(arg_flag_read, frame.esp_off(0x10u));
            arg_is_neg1 = !frame.is_valid_datum(arg_flag);
            (void)memory.load32(sp_timer_read, sp_timer_default_global);
            frame.x87_mul_float(memory.load32(lcg3_scale_read, param_c_scale_global));
            memory.store32(obs_focus_timer_write, at(obs, offsetof(ObserverResetLayout, focus_timer)), frame.xmm0_bits());
            frame.x87_add_float(memory.load32(lcg3_bias_read, param_c_bias_global));
            memory.store32(obs_rand_pitch_write, at(obs, offsetof(ObserverResetLayout, rand_pitch)), frame.x87_neg_spill_pop());
        }

        if (!arg_is_neg1) {
            (void)memory.load32(far_timer_read, far_timer_global);
        } else {
            const std::uint32_t opts = memory.load32(game_options_read, game_options_ptr_global);
            const std::uint32_t gmode = memory.load32(game_mode_read, at(opts, 8u));
            if (frame.is_mp_mode(gmode)) {
                (void)memory.load32(mp_timer_read, mp_timer_default_global);
            }
        }

        const bool user_valid = frame.set_eax_neg1_and_check_user(user_idx);
        memory.store32(obs_switch_timer_write, at(obs, offsetof(ObserverResetLayout, switch_timer)), frame.xmm0_bits());
        std::uint32_t p_datum = invalid_datum;
        if (user_valid) {
            const std::uint32_t pglob = memory.load32(players_globals_read, players_globals_ptr_global);
            p_datum = memory.load32(local_player_datum_read, at(pglob, 0x0cu + user_idx * 4u));
        }

        const bool has_player = frame.is_valid_datum(p_datum);
        memory.store32(obs_owner_player_write, at(obs, offsetof(ObserverResetLayout, owner_player)), p_datum);
        memory.store32(obs_spectate_player_write, at(obs, offsetof(ObserverResetLayout, spectate_player)), p_datum);
        memory.store32(obs_spectate_unit_init_write, at(obs, offsetof(ObserverResetLayout, spectate_unit)), invalid_datum);
        memory.store8(obs_settled_flag_write, at(obs, offsetof(ObserverResetLayout, settled_flag)), 0u);
        memory.store8(obs_user_byte_write, at(obs, offsetof(ObserverResetLayout, local_user_byte)), user_idx & 0xffu);

        if (!has_player) {
            frame.finish_tail();
            return Outcome::no_player_assigned;
        }

        const std::uint32_t parr = memory.load32(players_array_read, players_datum_array_global);
        const std::uint32_t pdata = memory.load32(players_data_read, at(parr, 0x44u));
        const std::uint32_t poff = frame.scale_player_datum(p_datum);
        const std::uint32_t live_unit = memory.load32(player_live_unit_read, at(poff + pdata, 0x2cu));
        const std::uint32_t prec = frame.add_player_rec(poff, pdata);
        if (frame.is_valid_datum(live_unit)) {
            memory.store32(obs_live_unit_write, at(obs, offsetof(ObserverResetLayout, spectate_unit)), live_unit);
            frame.finish_live();
            return Outcome::live_unit_assigned;
        }

        const std::uint32_t dead_unit = memory.load32(player_dead_unit_read, at(prec, 0x30u));
        if (frame.is_valid_datum(dead_unit)) {
            memory.store32(obs_dead_unit_write, at(obs, offsetof(ObserverResetLayout, spectate_unit)), dead_unit);
            frame.finish_dead();
            return Outcome::dead_unit_assigned;
        }

        frame.call_cycle_target();
        frame.finish_tail();
        return Outcome::cycled_observer_target;
    }
};

} // namespace halo2::native_observer_view_reset
