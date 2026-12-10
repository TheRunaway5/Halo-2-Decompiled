#pragma once
// Native TU1.5 unit action type-10 cancel helper (105420).
// Looks up unit object datum EDX via [0x4ECBD0]+0x44 (stride 12, ptr at +8),
// checks if its active action type at +0x178 equals 10, and if so invokes
// action cancel 0x10A980(datum, 0, 1) and returns AL = 1; otherwise AL = 0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_unit_action_cancel_check {

inline constexpr std::uint32_t object_header_array_global = 0x4ecbd0u;
inline constexpr std::uint32_t array_data_offset = 0x44u;
inline constexpr std::uint32_t header_ptr_offset = 0x8u;
inline constexpr std::uint32_t cancelable_action_type = 0xau;
inline constexpr std::uint32_t cancel_action_target = 0x10a980u;

struct UnitActionStateLayout {
    std::byte pad_00[0x178];
    std::uint32_t action_type; // +0x178
};
static_assert(offsetof(UnitActionStateLayout, action_type) == 0x178u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct unit_action_cancel_check {
    enum class Access : unsigned {
        object_array_ptr,
        object_headers_ptr,
        unit_object_ptr,
        unit_action_type,
    };

    enum class Outcome : unsigned {
        action_not_matching,
        canceled_action,
    };

    template<class Memory, class Frame>
    static Outcome try_cancel(Memory &memory, Frame &frame, std::uint32_t unit_datum) {
        using enum Access;

        frame.push_esi();
        const std::uint32_t arr = memory.load32(object_array_ptr, object_header_array_global);
        const std::uint32_t headers = memory.load32(object_headers_ptr, at(arr, array_data_offset));
        const std::uint32_t slot_words = frame.slot_triple_index(unit_datum);
        const std::uint32_t unit_ptr = memory.load32(unit_object_ptr, headers + slot_words * 4u + header_ptr_offset);
        const std::uint32_t action_type =
            memory.load32(unit_action_type, at(unit_ptr, offsetof(UnitActionStateLayout, action_type)));

        if (!frame.clear_al_cmp_action_and_pop_esi(action_type)) {
            frame.return_result();
            return Outcome::action_not_matching;
        }
        frame.call_cancel_and_set_al_one(unit_datum);
        frame.return_result();
        return Outcome::canceled_action;
    }
};

} // namespace halo2::native_unit_action_cancel_check
