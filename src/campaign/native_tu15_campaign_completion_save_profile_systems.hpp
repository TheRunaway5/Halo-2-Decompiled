#pragma once
// Native TU1.5 campaign completion profile saver (192AC1).
// Checks whether game save is active outside UI mode; if not, tail-dispatches
// 192B1D. Otherwise compares 0x78 dwords against profile slot in 0x55D770 table
// (stride 0xC74), committing changes via 192931 and marking dirty bit 0x40.
#include <cstddef>
#include <cstdint>

namespace halo2::native_campaign_completion_save_profile {

struct GameGlobalsLayout {
    std::uint8_t pad0[0x8];
    std::uint32_t game_mode;
};
static_assert(offsetof(GameGlobalsLayout, game_mode) == 0x8u);

struct ProfileSlotLayout {
    std::uint32_t flags;
    std::uint8_t pad0[0x14];
    std::uint32_t progress_words[0x78];
};
static_assert(offsetof(ProfileSlotLayout, flags) == 0x0u);
static_assert(offsetof(ProfileSlotLayout, progress_words) == 0x18u);

inline constexpr std::uint32_t kGameGlobalsPtr = 0x4f3218u;
inline constexpr std::uint32_t kProfileTableBase = 0x55d770u;
inline constexpr std::uint32_t kProfileSlotStride = 0xc74u;
inline constexpr std::uint32_t kCheckActiveTarget = 0x13b2e0u;
inline constexpr std::uint32_t kCommitProfileTarget = 0x192931u;
inline constexpr std::uint32_t kFallbackTailTarget = 0x192b1du;

struct campaign_completion_save_profile {
    enum class Access : unsigned {
        game_globals_read,
        game_mode_read,
        arg_slot_read,
        slot_flags_byte_read,
        arg_buf_read,
        cmpsd_src_read,
        cmpsd_dst_read,
        arg_handle_push_read,
        arg_buf_push_read,
        arg_slot_push_read,
        slot_flags_dirty_read,
        slot_flags_dirty_write,
    };

    enum class Outcome : unsigned {
        tail_fallback,
        slot_unbound_or_unchanged,
        profile_committed_dirty,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        port.prolog();
        if (!port.call_check_active()) {
            port.tail_fallback();
            return Outcome::tail_fallback;
        }
        const std::uint32_t globals = memory.load32(game_globals_read, kGameGlobalsPtr);
        const std::uint32_t mode = memory.load32(game_mode_read, globals + offsetof(GameGlobalsLayout, game_mode));
        if (port.is_ui_mode(mode)) {
            port.tail_fallback();
            return Outcome::tail_fallback;
        }
        const std::uint32_t slot_idx = memory.load32(arg_slot_read, port.ebp() + 8u);
        const std::uint32_t slot_addr = port.compute_slot_addr(slot_idx);
        const std::uint8_t flags = std::uint8_t(memory.load8(slot_flags_byte_read, slot_addr));
        if (!port.test_slot_bound(flags)) {
            port.finish_ret();
            return Outcome::slot_unbound_or_unchanged;
        }
        port.save_esi_edi();
        const std::uint32_t buf_ptr = memory.load32(arg_buf_read, port.ebp() + 0xcu);
        std::uint32_t src = 0u, dst = buf_ptr;
        port.begin_cmpsd(slot_addr, src);
        const std::uint32_t step4 = port.df_set() ? 0xfffffffcu : 4u;
        for (std::uint32_t i = 0u; i < 0x78u; ++i) {
            const std::uint32_t sw = memory.load32(cmpsd_src_read, src);
            const std::uint32_t dw = memory.load32(cmpsd_dst_read, dst);
            if (!port.step_cmpsd(sw, dw, src, dst, step4)) break;
        }
        if (port.end_cmpsd_equal()) {
            port.finish_ret();
            return Outcome::slot_unbound_or_unchanged;
        }
        const std::uint32_t arg_hdl = memory.load32(arg_handle_push_read, port.ebp() + 0x10u);
        port.push_arg(0x192b00u, arg_hdl);
        const std::uint32_t arg_buf = memory.load32(arg_buf_push_read, port.ebp() + 0xcu);
        port.push_arg(0x192b03u, arg_buf);
        const std::uint32_t arg_slot = memory.load32(arg_slot_push_read, port.ebp() + 8u);
        port.push_arg(0x192b06u, arg_slot);
        port.call_commit_profile();
        const std::uint32_t cur_flags = memory.load32(slot_flags_dirty_read, slot_addr);
        const std::uint32_t next_flags = port.or_dirty(cur_flags);
        memory.store32(slot_flags_dirty_write, slot_addr, next_flags);
        port.finish_ret();
        return Outcome::profile_committed_dirty;
    }
};

} // namespace halo2::native_campaign_completion_save_profile
