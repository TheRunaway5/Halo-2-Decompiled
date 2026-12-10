#pragma once
// Native TU1.5 Xbox XGetLanguage query (33A4A6).
// Calls run_2e101c (ExQueryNonVolatileSetting) with setting id XC_LANGUAGE (7)
// into a 4-byte stack local. Returns 0 on negative NTSTATUS, returns the
// raw value if unsigned <= 9, or returns 1 (English default) if > 9.
#include <cstdint>

namespace halo2::native_xbox_get_language {

inline constexpr std::uint32_t nv_query_target = 0x2e101cu;
inline constexpr std::uint32_t setting_id_language = 7u;
inline constexpr std::uint32_t value_buffer_bytes = 4u;
inline constexpr std::uint32_t max_valid_language = 9u;
inline constexpr std::uint32_t fallback_language = 1u;

struct xbox_get_language {
    enum class Access : unsigned {
        value_local_read,
    };

    enum class Outcome : unsigned {
        query_failed,
        language_in_range,
        language_fallback_default,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        frame.enter_and_prepare_locals();
        const std::uint32_t status = frame.call_nv_query();
        if (frame.status_failed(status)) {
            frame.finish_failed();
            return Outcome::query_failed;
        }

        const std::uint32_t lang = memory.load32(value_local_read, frame.value_local_addr());
        if (frame.language_in_range(lang)) {
            frame.finish_in_range();
            return Outcome::language_in_range;
        }

        frame.finish_fallback();
        return Outcome::language_fallback_default;
    }
};

} // namespace halo2::native_xbox_get_language
