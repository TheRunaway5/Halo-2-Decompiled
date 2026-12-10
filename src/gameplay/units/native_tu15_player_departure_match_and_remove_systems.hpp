#pragma once
// Native TU1.5 player departure identity match and removal (88C50).
// Validates a departure request's player index, matches its 12-byte player
// identity against the players datum table, verifies the player has not already
// departed (flag bit 1 clear), and invokes player_departure_teardown (155920).
#include <cstddef>
#include <cstdint>

namespace halo2::native_player_departure_match_and_remove {

inline constexpr std::uint32_t kPlayersTablePtrAddr = 0x4f54f4u;
inline constexpr std::uint32_t kInvalidIndex = 0xffffffffu;
inline constexpr std::uint32_t kIdentityDwords = 0x3u;
inline constexpr std::uint8_t kDepartedFlagMask = 0x2u;
inline constexpr std::uint32_t kTeardownTarget = 0x155920u;

struct DepartureRequest {
    std::uint32_t player_index;
    std::uint32_t identity[kIdentityDwords];
};
static_assert(offsetof(DepartureRequest, player_index) == 0x0u);
static_assert(offsetof(DepartureRequest, identity) == 0x4u);

struct PlayersDatumTable {
    std::byte pad0[0x24];
    std::uint32_t element_size;
    std::byte pad1[0x10];
    std::uint32_t max_count;
    std::byte pad2[0x8];
    std::uint32_t data_ptr;
};
static_assert(offsetof(PlayersDatumTable, element_size) == 0x24u);
static_assert(offsetof(PlayersDatumTable, max_count) == 0x38u);
static_assert(offsetof(PlayersDatumTable, data_ptr) == 0x44u);

struct PlayerDatum {
    std::uint16_t salt;
    std::uint8_t flags;
    std::uint8_t pad0;
    std::uint32_t identity[kIdentityDwords];
};
static_assert(offsetof(PlayerDatum, salt) == 0x0u);
static_assert(offsetof(PlayerDatum, flags) == 0x2u);
static_assert(offsetof(PlayerDatum, identity) == 0x4u);

struct player_departure_match_and_remove {
    enum class Access : unsigned {
        players_table_ptr_read,
        req_player_index_read,
        players_max_count_read,
        players_stride_read,
        players_data_read,
        player_salt_read,
        cmp_player_id_read,
        cmp_req_id_read,
        player_flags_read,
        handle_stride_read,
        handle_data_read,
        handle_salt_read,
    };

    enum class Outcome : unsigned {
        player_not_found,
        identity_mismatch,
        already_departed,
        removed_player,
    };

    template<class Memory, class Abi>
    static Outcome run(Memory &memory, Abi &abi) {
        abi.push_ebx_ebp();
        const std::uint32_t ptbl = memory.load32(Access::players_table_ptr_read, kPlayersTablePtrAddr);
        const std::uint32_t req = abi.save_req_ptr();
        const std::uint32_t pidx = memory.load32(Access::req_player_index_read, req + offsetof(DepartureRequest, player_index));
        std::uint32_t player = 0u;
        if (abi.init_lookup_and_check_index(pidx, kInvalidIndex)) {
            const std::uint32_t lim = memory.load32(Access::players_max_count_read, ptbl + offsetof(PlayersDatumTable, max_count));
            if (abi.is_signed_lt(pidx, lim)) {
                const std::uint32_t stride = memory.load32(Access::players_stride_read, ptbl + offsetof(PlayersDatumTable, element_size));
                const std::uint32_t data = memory.load32(Access::players_data_read, ptbl + offsetof(PlayersDatumTable, data_ptr));
                const std::uint32_t cand = abi.compute_player_ptr(stride, pidx, data);
                const std::uint16_t salt = memory.load16(Access::player_salt_read, cand + offsetof(PlayerDatum, salt));
                if (!abi.is_salt_zero(salt)) {
                    player = abi.accept_player_ptr(cand);
                }
            }
        }
        if (!abi.clear_al_and_has_player(player)) {
            abi.finish_false_no_clear();
            return Outcome::player_not_found;
        }
        abi.prepare_identity_compare(req + offsetof(DepartureRequest, identity),
                                     player + offsetof(PlayerDatum, identity),
                                     kIdentityDwords);
        for (std::uint32_t i = 0u; i < kIdentityDwords; ++i) {
            // The retained translated route evaluates EDI's dword before ESI's; match its read trace order.
            const std::uint32_t rhs = memory.load32(Access::cmp_req_id_read, abi.edi_val());
            const std::uint32_t lhs = memory.load32(Access::cmp_player_id_read, abi.esi_val());
            if (!abi.step_dword_compare(lhs, rhs)) break;
        }
        if (!abi.last_compare_equal()) {
            abi.finish_false_clear_al();
            return Outcome::identity_mismatch;
        }
        const std::uint8_t flags = memory.load8(Access::player_flags_read, player + offsetof(PlayerDatum, flags));
        if (abi.is_departed(flags, kDepartedFlagMask)) {
            abi.finish_false_clear_al();
            return Outcome::already_departed;
        }
        std::uint32_t handle = kInvalidIndex;
        if (abi.init_handle_and_is_valid_index(pidx, kInvalidIndex)) {
            const std::uint32_t stride2 = memory.load32(Access::handle_stride_read, ptbl + offsetof(PlayersDatumTable, element_size));
            const std::uint32_t data2 = memory.load32(Access::handle_data_read, ptbl + offsetof(PlayersDatumTable, data_ptr));
            const std::uint32_t salt_addr = abi.compute_handle_entry_addr(stride2, pidx, data2);
            const std::uint16_t salt2 = memory.load16(Access::handle_salt_read, salt_addr);
            handle = abi.compose_handle(salt2, pidx);
        }
        abi.call_teardown_and_finish_true(handle, kTeardownTarget);
        return Outcome::removed_player;
    }
};

} // namespace halo2::native_player_departure_match_and_remove
