#pragma once

#include <bit>
#include <cstdint>

namespace halo2::weapon_magazine_detail {
constexpr std::int16_t short_word(std::uint32_t value) {
    return std::bit_cast<std::int16_t>(std::uint16_t(value));
}

constexpr std::uint32_t cap_loaded(std::uint32_t loaded, std::int16_t capacity) {
    return short_word(loaded) > capacity ? std::uint32_t(std::int32_t(capacity)) : loaded;
}

constexpr std::int16_t reload_mode(std::int16_t weapon_type, std::int16_t current_mode) {
    return weapon_type == 1 ? ((current_mode == 3 || current_mode == 4) ? 3 : 2) : 1;
}

constexpr int reload_activity(std::int16_t mode, bool empty) {
    switch (mode) {
        case 1: return empty ? 7 : 8;
        case 2: return 9;
        case 3: return empty ? 10 : 11;
        default: return -1;
    }
}
}
