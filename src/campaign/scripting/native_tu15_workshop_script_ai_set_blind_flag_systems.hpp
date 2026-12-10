#pragma once
// Native TU1.5 workshop script AI squad blind-flag toggle (27F760).
// Checks AI globals active byte *( *(0x5020A8) + 1 ), iterates squads matching
// AI ref EAX via 27CA60 / 20D0D0, and sets or clears bit 0x2 at squad+0x3.
#include <cstddef>
#include <cstdint>

namespace halo2::native_workshop_script_ai_set_blind_flag {

struct AiGlobalsLayout {
    std::uint8_t pad0;
    std::uint8_t ai_enabled;
};
static_assert(offsetof(AiGlobalsLayout, ai_enabled) == 0x1u);

struct AiSquadFlagsLayout {
    std::uint8_t pad0[3];
    std::uint8_t blind_flags;
};
static_assert(offsetof(AiSquadFlagsLayout, blind_flags) == 0x3u);

inline constexpr std::uint32_t kAiGlobalsPtr = 0x5020a8u;
inline constexpr std::uint32_t kSquadTablePtr = 0x52be7cu;

struct workshop_script_ai_set_blind_flag {
    enum class Access : unsigned {
        ai_globals_r, ai_enabled_r, sq_tbl_r,
        grp_idx_r, single_idx_r, active_single_w, single_clear_w, sq_data_r,
        grp_sq_hdl_r, active_grp_w,
        arg_enable_r, fl_set_r, fl_set_w, fl_clr_r, fl_clr_w,
    };
    enum class Outcome : unsigned {
        disabled_or_invalid,
        single_squad_updated,
        group_squads_updated,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t ag = memory.load32(ai_globals_r, kAiGlobalsPtr);
        const std::uint8_t en = std::uint8_t(memory.load8(ai_enabled_r, ag + offsetof(AiGlobalsLayout, ai_enabled)));
        port.enter_frame();
        if (!port.check_ai_enabled(en)) {
            port.leave_frame_no_pop();
            return Outcome::disabled_or_invalid;
        }
        if (!port.push_edi_check_ref()) {
            port.leave_frame_edi();
            return Outcome::disabled_or_invalid;
        }
        port.call_iter_init();
        const std::uint32_t sq_tbl = memory.load32(sq_tbl_r, kSquadTablePtr);
        Outcome outcome = Outcome::disabled_or_invalid;
        for (;;) {
            const std::uint32_t grp_idx = memory.load32(grp_idx_r, port.esp() + 0x1cu);
            std::uint32_t sq_ptr = 0u;
            if (port.is_neg1(grp_idx)) {
                const std::uint32_t s_idx = memory.load32(single_idx_r, port.esp() + 0x24u);
                if (port.is_neg1(s_idx)) break;
                memory.store32(active_single_w, port.esp() + 0x20u, s_idx);
                const std::uint32_t off = port.mul_squad_idx(s_idx);
                memory.store32(single_clear_w, port.esp() + 0x24u, 0xffffffffu);
                const std::uint32_t sdata = memory.load32(sq_data_r, sq_tbl + 0x44u);
                sq_ptr = port.add_sq_base(off, sdata);
                outcome = Outcome::single_squad_updated;
            } else {
                sq_ptr = port.call_iter_next();
                const std::uint32_t cur_sq = memory.load32(grp_sq_hdl_r, port.esp() + 0x10u);
                memory.store32(active_grp_w, port.esp() + 0x20u, cur_sq);
                if (sq_ptr != 0u) outcome = Outcome::group_squads_updated;
            }
            if (!port.test_sq_nonnull(sq_ptr)) break;
            const std::uint8_t flag_arg = std::uint8_t(memory.load8(arg_enable_r, port.esp() + 0x2cu));
            if (port.test_arg_nonzero(flag_arg)) {
                const std::uint8_t cur = std::uint8_t(memory.load8(fl_set_r, sq_ptr + 3u));
                memory.store8(fl_set_w, sq_ptr + 3u, port.or_bit2(cur));
            } else {
                const std::uint8_t cur = std::uint8_t(memory.load8(fl_clr_r, sq_ptr + 3u));
                memory.store8(fl_clr_w, sq_ptr + 3u, port.and_not_bit2(cur));
            }
        }
        port.leave_frame_all();
        return outcome;
    }
};

} // namespace halo2::native_workshop_script_ai_set_blind_flag
