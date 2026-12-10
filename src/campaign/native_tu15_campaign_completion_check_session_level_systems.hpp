#pragma once
// Native TU1.5 campaign completion session level check (64FD0).
// Checks whether the active multiplayer/coop session matches the next level
// and dispatches the session transition check (5C450) when required.
#include <cstddef>
#include <cstdint>

namespace halo2::native_campaign_completion_check_session_level {

struct SessionStateLayout {
    std::uint8_t pad0[0x50];
    std::uint32_t current_level_id;
    std::uint8_t pad1[0x72d8 - 0x54];
    std::uint32_t target_level_id;
    std::uint8_t pad2[0x741c - 0x72dc];
    std::uint32_t session_mode;
};
static_assert(offsetof(SessionStateLayout, current_level_id) == 0x50u);
static_assert(offsetof(SessionStateLayout, target_level_id) == 0x72d8u);
static_assert(offsetof(SessionStateLayout, session_mode) == 0x741cu);

inline constexpr std::uint32_t kSessionActiveGlobal = 0x535f00u;
inline constexpr std::uint32_t kSessionStateGlobal = 0x535f34u;
inline constexpr std::uint32_t kDispatchTarget = 0x5c450u;

struct campaign_completion_check_session_level {
    enum class Access : unsigned {
        session_active_read,
        session_ptr_read,
        session_mode_read,
        target_level_read,
        current_level_read,
        arg2_read,
        arg1_read,
        arg3_read,
    };

    enum class Outcome : unsigned {
        session_inactive,
        mode_rejected,
        level_mismatch_allowed,
        dispatched_session_check,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint8_t active = std::uint8_t(memory.load8(session_active_read, kSessionActiveGlobal));
        if (!port.check_active(active)) {
            port.finish_inactive();
            return Outcome::session_inactive;
        }
        port.save_esi();
        const std::uint32_t session = memory.load32(session_ptr_read, kSessionStateGlobal);
        const std::uint32_t mode = memory.load32(session_mode_read, session + offsetof(SessionStateLayout, session_mode));
        if (!port.mode_in_range(mode)) {
            port.finish_rejected();
            return Outcome::mode_rejected;
        }
        const std::uint32_t target_level = memory.load32(target_level_read, session + offsetof(SessionStateLayout, target_level_id));
        const std::uint32_t current_level = memory.load32(current_level_read, session + offsetof(SessionStateLayout, current_level_id));
        if (!port.levels_match(target_level, current_level)) {
            port.finish_allowed();
            return Outcome::level_mismatch_allowed;
        }
        const std::uint32_t arg2 = memory.load32(arg2_read, port.esp() + 0xcu);
        const std::uint32_t arg1 = memory.load32(arg1_read, port.esp() + 0x8u);
        port.push_dispatch_args(arg2, arg1);
        const std::uint32_t arg3 = memory.load32(arg3_read, port.esp() + 0x18u);
        port.dispatch_check(arg3);
        port.finish_dispatched();
        return Outcome::dispatched_session_check;
    }
};

} // namespace halo2::native_campaign_completion_check_session_level
