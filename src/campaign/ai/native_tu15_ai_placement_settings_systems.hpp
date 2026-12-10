#pragma once
// Native TU1.5 campaign AI placement settings resolver, entered at 20B980
// (source_campaign_ai_placement_settings_tu15_generated.cpp): looks up a
// character's placement settings block via direct 1ECC80(ECX), reads campaign
// difficulty from [0x4F3218]+0x132 (or defaults to 1 if [0x4F3218]+8 != 1),
// dispatches setting kind ([ESP+4] - 1) through jump table 0x20BA30 to write
// outputs to [ESI] (bool), [EDI] (float/dword), and [[ESP+8]] (bool), and
// applies the campaign skull override byte at 0x5020B7 (RET 8).
//
//   ai_placement_settings::resolve   20B980(ECX, ESI, EDI, [ESP+4], [ESP+8], RET 8) -> void
#include "physics/runtime/native_tu15_object_tick_systems.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_placement_settings {
using native_object_update::at;
using native_object_update::widen16;

inline constexpr std::uint32_t game_options_global = 0x4f3218u;
inline constexpr std::uint32_t skull_override_global = 0x5020b7u;
inline constexpr std::uint32_t kind_jump_table_addr = 0x20ba30u;
inline constexpr std::uint32_t placement_lookup_target = 0x1ecc80u;
inline constexpr std::uint32_t campaign_game_mode = 0x1u;
inline constexpr std::uint32_t default_difficulty = 0x1u;
inline constexpr std::uint32_t jump_table_max_case = 0x3u;

inline constexpr std::uint32_t case_threshold_pc = 0x20b9bau;
inline constexpr std::uint32_t case_table_a_pc = 0x20b9ddu;
inline constexpr std::uint32_t case_table_c_pc = 0x20b9ebu;
inline constexpr std::uint32_t case_clear_pc = 0x20ba07u;

struct GameOptionsLayout {
    std::uint8_t pad0[0x8u];
    std::uint32_t game_mode;
    std::uint8_t pad1[0x126u];
    std::uint16_t difficulty;
};
static_assert(offsetof(GameOptionsLayout, game_mode) == 0x8u);
static_assert(offsetof(GameOptionsLayout, difficulty) == 0x132u);

namespace ai_placement_settings {
enum class Access {
    out_flag_b_arg,
    options_ptr_init,
    options_mode_init,
    options_difficulty,
    kind_arg,
    jump_table_entry,
    case0_value_load,
    case0_pos_flag_a,
    case0_pos_flag_b,
    case0_nonpos_flag_a,
    case0_nonpos_out_zero,
    case1_flag_a,
    case1_value_load,
    case1_out_store,
    case2_flag_a,
    case2_value_load,
    case2_out_store,
    default_flag_a,
    default_value_load,
    default_out_store,
    clear_flag_a,
    clear_flag_b,
    options_ptr_skull,
    options_mode_skull,
    skull_override_byte,
    skull_flag_a,
    skull_flag_b,
};

template<class Memory, class Frame>
void resolve(Memory &memory, Frame &frame, std::uint32_t out_flag_a, std::uint32_t out_val) {
    using enum Access;
    frame.push_ebp();
    const std::uint32_t out_flag_b = memory.load32(out_flag_b_arg, frame.out_flag_b_arg_addr());
    const std::uint32_t settings = frame.call_placement_lookup();

    if (!frame.test_non_null(settings)) {
        frame.mark_no_settings();
        memory.store8(clear_flag_a, out_flag_a, 0u);
        memory.store8(clear_flag_b, out_flag_b, 0u);
    } else {
        const std::uint32_t opts = memory.load32(options_ptr_init, game_options_global);
        const std::uint32_t mode = memory.load32(options_mode_init, at(opts, offsetof(GameOptionsLayout, game_mode)));
        std::uint32_t diff_reg;
        if (frame.is_campaign_mode(mode)) {
            frame.mark_diff_campaign();
            diff_reg = memory.load16(options_difficulty, at(opts, offsetof(GameOptionsLayout, difficulty)));
        } else {
            frame.mark_diff_default();
            diff_reg = frame.set_default_difficulty();
        }

        const std::uint32_t raw_kind = widen16(memory.load16(kind_arg, frame.kind_arg_addr()));
        const std::uint32_t sw_idx = frame.dec_kind(raw_kind);
        bool run_default = !frame.cmp_le_jump_max(sw_idx);
        if (!run_default) {
            const std::uint32_t raw_target = memory.load32(jump_table_entry, kind_jump_table_addr + sw_idx * 4u);
            const std::uint32_t target = frame.resolve_branch(raw_target);
            if (target == case_threshold_pc) {
                frame.zero_xmm0();
                const std::uint32_t di = frame.widen_diff_to_ecx(diff_reg);
                const std::uint32_t val_bits = memory.load32(case0_value_load, settings + di * 4u + 0x24u);
                if (frame.is_positive_float(val_bits)) {
                    frame.mark_case0_positive();
                    memory.store8(case0_pos_flag_a, out_flag_a, 0u);
                    memory.store8(case0_pos_flag_b, out_flag_b, 1u);
                } else {
                    frame.mark_case0_nonpositive();
                    memory.store8(case0_nonpos_flag_a, out_flag_a, 1u);
                    memory.store32(case0_nonpos_out_zero, out_val, frame.xmm0_low_bits());
                }
            } else if (target == case_table_a_pc) {
                frame.mark_case1_table_a();
                const std::uint32_t di = frame.widen_diff_to_edx(diff_reg);
                memory.store8(case1_flag_a, out_flag_a, 1u);
                const std::uint32_t v = memory.load32(case1_value_load, settings + di * 4u + 0x4u);
                memory.store32(case1_out_store, out_val, v);
            } else if (target == case_table_c_pc) {
                frame.mark_case2_table_c();
                const std::uint32_t di = frame.widen_diff_to_ecx(diff_reg);
                memory.store8(case2_flag_a, out_flag_a, 1u);
                const std::uint32_t v = memory.load32(case2_value_load, settings + di * 4u + 0x24u);
                memory.store32(case2_out_store, out_val, v);
            } else if (target == case_clear_pc) {
                frame.mark_case3_clear();
                memory.store8(clear_flag_a, out_flag_a, 0u);
                memory.store8(clear_flag_b, out_flag_b, 0u);
            } else {
                frame.reject_branch();
            }
        } else {
            frame.mark_case_default();
            const std::uint32_t di = frame.widen_diff_to_ecx(diff_reg);
            memory.store8(default_flag_a, out_flag_a, 1u);
            const std::uint32_t v = memory.load32(default_value_load, settings + di * 4u + 0x14u);
            memory.store32(default_out_store, out_val, v);
        }
    }

    const std::uint32_t opts2 = memory.load32(options_ptr_skull, game_options_global);
    const std::uint32_t mode2 = memory.load32(options_mode_skull, at(opts2, offsetof(GameOptionsLayout, game_mode)));
    if (frame.is_campaign_mode(mode2)) {
        const std::uint32_t skull = memory.load8(skull_override_byte, skull_override_global);
        if (frame.test_byte_nonzero(skull)) {
            frame.mark_skull_override_applied();
            memory.store8(skull_flag_a, out_flag_a, 0u);
            memory.store8(skull_flag_b, out_flag_b, 1u);
        } else {
            frame.mark_skull_override_off();
        }
    } else {
        frame.mark_skull_non_campaign();
    }

    frame.epilogue();
}
} // namespace ai_placement_settings
} // namespace halo2::native_ai_placement_settings
