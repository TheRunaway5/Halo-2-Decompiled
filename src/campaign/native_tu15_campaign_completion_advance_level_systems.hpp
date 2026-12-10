#pragma once
// Native TU1.5 campaign completion next-level advancer (191750).
// Snapshots current game options, resolves next campaign level id and scenario
// path, packs players/weapons, checks session level gate, and commits the next
// map or returns to the main UI.
#include <cstddef>
#include <cstdint>

namespace halo2::native_campaign_completion_advance_level {

struct StackOptionsLayout {
    std::uint8_t pad0[0x10];
    std::uint32_t random_seed;
    std::uint32_t campaign_id;
    std::uint32_t map_id;
    std::uint8_t pad1[0x20 - 0x1c];
    std::uint8_t scenario_path[0x104];
};
static_assert(offsetof(StackOptionsLayout, random_seed) == 0x10u);
static_assert(offsetof(StackOptionsLayout, campaign_id) == 0x14u);
static_assert(offsetof(StackOptionsLayout, map_id) == 0x18u);
static_assert(offsetof(StackOptionsLayout, scenario_path) == 0x20u);

inline constexpr std::uint32_t kDemoFlagGlobal = 0x4736a0u;
inline constexpr std::uint32_t kGameGlobalsPtr = 0x4f3218u;

struct campaign_completion_advance_level {
    enum class Access : unsigned {
        demo_flag_read,
        game_globals_read,
        options_copy_read,
        options_copy_write,
        campaign_id_read,
        map_id_read,
        next_map_id_write,
        path_nul1_write,
        path_nul2_write,
        seed_write,
        campaign_id_reload_read,
    };

    enum class Outcome : unsigned {
        fallback_to_ui,
        session_blocked_advance,
        committed_next_level,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        port.prolog_alloca();
        const std::uint32_t demo_flag = memory.load32(demo_flag_read, kDemoFlagGlobal);
        port.save_rbx_rbp_rsi();
        const std::uint32_t globals = memory.load32(game_globals_read, kGameGlobalsPtr);
        std::uint32_t src = 0u, dst = 0u;
        const bool has_demo = port.prepare_options_copy(globals, demo_flag, src, dst);
        const std::uint32_t step4 = port.df_set() ? 0xfffffffcu : 4u;
        for (std::uint32_t i = 0u; i < 0x446u; ++i) {
            const std::uint32_t w = memory.load32(options_copy_read, src);
            memory.store32(options_copy_write, dst, w);
            port.step_movsd(src, dst, step4);
        }
        if (has_demo) {
            port.maybe_run_demo_hooks();
        }
        const std::uint32_t camp_id = memory.load32(campaign_id_read, port.esp() + 0x364u);
        if (!port.check_valid_id(camp_id)) {
            port.call_return_to_ui();
            port.epilog();
            return Outcome::fallback_to_ui;
        }
        const std::uint32_t map_id = memory.load32(map_id_read, port.esp() + 0x368u);
        const std::uint32_t next_map = port.call_find_next_map(camp_id, map_id);
        if (!port.check_valid_id(next_map)) {
            port.call_return_to_ui();
            port.epilog();
            return Outcome::fallback_to_ui;
        }
        const std::uint32_t level_info = port.call_get_level_info(camp_id, next_map);
        if (!port.check_level_info(level_info)) {
            port.call_return_to_ui();
            port.epilog();
            return Outcome::fallback_to_ui;
        }
        port.push_path_copy_args(level_info);
        memory.store32(next_map_id_write, port.esp() + 0x374u, next_map);
        port.call_strncpy();
        port.push_time_arg();
        memory.store8(path_nul1_write, port.esp() + 0x47fu, 0u);
        memory.store8(path_nul2_write, port.esp() + 0x48du, 0u);
        const std::uint32_t seed = port.compute_seed();
        memory.store32(seed_write, port.esp() + 0x360u, seed);
        port.call_pack_and_snapshot();
        const std::uint32_t camp_id2 = memory.load32(campaign_id_reload_read, port.esp() + 0x364u);
        if (!port.call_check_session_allows(camp_id2, next_map, level_info + 8u)) {
            port.epilog_blocked();
            return Outcome::session_blocked_advance;
        }
        port.call_commit_next_map();
        port.epilog_committed();
        return Outcome::committed_next_level;
    }
};

} // namespace halo2::native_campaign_completion_advance_level
