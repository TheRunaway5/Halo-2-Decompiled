#pragma once

#include <cstdint>
#include <limits>
#include <optional>

namespace halo2::native_replication_lookup_fields {

inline constexpr std::uint32_t hash_multiplier = 0xb0b38edbu;
inline constexpr unsigned descriptor_directory_shift = 5u;
inline constexpr unsigned arena_page_shift = 12u;
inline constexpr std::uint32_t arena_page_bytes = 1u << arena_page_shift;

constexpr std::uint32_t descriptor_directory_list_offset(bool directly_backed) {
    return directly_backed ? 4u : 0x14u;
}

struct ClassDivision {
    std::int32_t quotient, remainder;
};

constexpr std::optional<ClassDivision> divide_class_displacement(std::int32_t displacement,
                                                               std::int32_t divisor) {
    if (!divisor || (displacement == std::numeric_limits<std::int32_t>::min() && divisor == -1))
        return std::nullopt;
    return ClassDivision{displacement / divisor, displacement % divisor};
}

constexpr std::uint32_t descriptor_link_offset(bool alternate) {
    return alternate ? 0x18u : 0x10u;
}

template<class MatchesKey, class MatchesClass, class Advance>
std::uint32_t find_descriptor_link(std::uint32_t cursor, MatchesKey matches_key,
                                   MatchesClass matches_class, Advance advance) {
    while (cursor) {
        if (matches_key(cursor) && matches_class(cursor))
            return cursor;
        cursor = advance(cursor);
    }
    return 0;
}

// The 339240 descriptor query distinguishes a directly backed block from a
// block owned by a size class. The raw ABI caller also observes the reads.
template<class ReadWord, class IsDirect>
std::uint32_t descriptor_size(std::uint32_t descriptor, ReadWord read, IsDirect direct) {
    if (direct(read(0x339240u, descriptor + 0x38u)))
        return read(0x339246u, descriptor + 0x24u);
    const auto size_class = read(0x33924au, descriptor + 0x34u);
    return read(0x33924du, size_class + 0x1cu);
}

} // namespace halo2::native_replication_lookup_fields
