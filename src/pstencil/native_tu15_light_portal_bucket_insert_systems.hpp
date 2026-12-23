#pragma once
// Pure domain logic for TU1.5 portal cluster hash bucket insert (176990).
// Prepends a 16-bit item index (SI) into the bucket list for a 16-bit cluster
// bucket key (AX) inside a bitset-indexed bucket table (EDX):
//   +0x000: occupied bitset (uint32_t[])
//   +0x040: int16_t bucket_head[]
//   +0x440: int16_t item_next[]
#include <cstdint>

namespace halo2::native_light_portal_bucket_insert {

inline constexpr std::uint32_t kHeadsOffset = 0x40u;
inline constexpr std::uint32_t kNextOffset = 0x440u;
inline constexpr std::uint32_t kSentinel = 0xffffu;

namespace light_portal_bucket_insert {
enum class Outcome : unsigned {
    insert_new_bucket,
    prepend_existing_bucket,
};

template<class Port>
Outcome insert(Port &port) {
    if (!port.test_bucket_occupied()) {
        port.insert_into_empty_bucket();
        return Outcome::insert_new_bucket;
    }
    port.prepend_to_occupied_bucket();
    return Outcome::prepend_existing_bucket;
}
} // namespace light_portal_bucket_insert

} // namespace halo2::native_light_portal_bucket_insert
