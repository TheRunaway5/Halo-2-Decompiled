#pragma once
// Native TU1.5 cache files startup initialization (21C0A0).
// Ensures the cache root directory (0x463318) exists via run_21ce50, zeroes
// 0x95 dwords of cache state at 0x56AED0 via REP STOSD, initializes cache
// control flags/globals (0x52BE9C, 0x52BEA0, 0x56AFEC..0x56B114), and if
// cached language (0x48C750) is -1 queries Xbox language via run_33a4a6 and
// maps it via run_11f440 before publishing to 0x48C750 and 0x56B120.
#include <cstdint>

namespace halo2::native_cache_startup_init {

inline constexpr std::uint32_t cache_root_path_addr = 0x463318u;
inline constexpr std::uint32_t ensure_dir_target = 0x21ce50u;
inline constexpr std::uint32_t xbox_get_language_target = 0x33a4a6u;
inline constexpr std::uint32_t xbox_language_map_target = 0x11f440u;

inline constexpr std::uint32_t cache_state_base = 0x56aed0u;
inline constexpr std::uint32_t cache_state_dwords = 0x95u;
inline constexpr std::uint32_t cache_global_52be9c = 0x52be9cu;
inline constexpr std::uint32_t cache_global_52bea0 = 0x52bea0u;
inline constexpr std::uint32_t cache_flag_56afec = 0x56afecu;
inline constexpr std::uint32_t cache_flag_56afed = 0x56afedu;
inline constexpr std::uint32_t cache_flag_56afee = 0x56afeeu;
inline constexpr std::uint32_t cache_flag_56afef = 0x56afefu;
inline constexpr std::uint32_t cache_field_56aff0 = 0x56aff0u;
inline constexpr std::uint32_t cache_field_56aff8 = 0x56aff8u;
inline constexpr std::uint32_t cache_field_56affc = 0x56affcu;
inline constexpr std::uint32_t cache_flag_56b114 = 0x56b114u;
inline constexpr std::uint32_t cached_language_global = 0x48c750u;
inline constexpr std::uint32_t active_language_global = 0x56b120u;

inline constexpr std::uint32_t invalid_language = 0xffffffffu;
inline constexpr std::uint32_t default_field_56aff0 = 3u;
inline constexpr std::uint32_t default_field_56affc = 0x7bu;

struct cache_startup_init {
    enum class Access : unsigned {
        state_zero_dword,
        global_52be9c_write,
        global_52bea0_zero_write,
        flag_56afec_write,
        global_52bea0_byte_write,
        flag_56afed_write,
        flag_56b114_write,
        cached_language_read,
        flag_56afef_write,
        field_56aff0_write,
        field_56aff8_write,
        field_56affc_write,
        flag_56afee_write,
        cached_language_write,
        active_language_write,
    };

    enum class Outcome : unsigned {
        language_cached_forward,
        language_cached_backward,
        language_queried,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        frame.call_ensure_dir();

        const bool backward = frame.direction_backward();
        std::uint32_t dst = frame.begin_state_zero();
        const std::uint32_t step = backward ? 0xfffffffcu : 4u;
        for (std::uint32_t left = cache_state_dwords; left > 0u; --left) {
            memory.store32(state_zero_dword, dst, 0u);
            dst += step;
            frame.step_stosd(dst, left - 1u);
        }

        frame.set_al_one();
        memory.store32(global_52be9c_write, cache_global_52be9c, 0u);
        memory.store32(global_52bea0_zero_write, cache_global_52bea0, 0u);
        frame.clear_cl();
        memory.store8(flag_56afec_write, cache_flag_56afec, 1u);
        memory.store8(global_52bea0_byte_write, cache_global_52bea0, 1u);
        memory.store8(flag_56afed_write, cache_flag_56afed, 1u);
        memory.store8(flag_56b114_write, cache_flag_56b114, 1u);

        std::uint32_t lang = memory.load32(cached_language_read, cached_language_global);
        const bool need_query = frame.cmp_invalid_language(lang);
        memory.store8(flag_56afef_write, cache_flag_56afef, 0u);
        memory.store32(field_56aff0_write, cache_field_56aff0, default_field_56aff0);
        memory.store32(field_56aff8_write, cache_field_56aff8, invalid_language);
        memory.store32(field_56affc_write, cache_field_56affc, default_field_56affc);
        memory.store8(flag_56afee_write, cache_flag_56afee, 0u);
        frame.pop_edi();

        if (need_query) {
            lang = frame.query_and_map_language();
            memory.store32(cached_language_write, cached_language_global, lang);
        }

        memory.store32(active_language_write, active_language_global, lang);
        frame.finish();
        if (need_query) return Outcome::language_queried;
        return backward ? Outcome::language_cached_backward : Outcome::language_cached_forward;
    }
};

} // namespace halo2::native_cache_startup_init
