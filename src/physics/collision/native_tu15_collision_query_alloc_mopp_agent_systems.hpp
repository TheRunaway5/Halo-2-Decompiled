#pragma once
// Pure domain logic for TU1.5 Havok MOPP collision agent factory (3040D0).
// Allocates a 0x40-byte agent via the global Havok memory allocator [0x48C938],
// sets its m_memSizeAndFlags word to 0x40, constructs base agent via 0x2F3620,
// and installs vtable 0x41D03C.
#include <cstdint>

namespace halo2::native_collision_query_alloc_mopp_agent {

namespace globals {
inline constexpr std::uint32_t kAllocatorPtr = 0x48c938u;
inline constexpr std::uint32_t kBaseCtorTarget = 0x2f3620u;
} // namespace globals

inline constexpr std::uint32_t kSehHandler = 0x37ed4bu;
inline constexpr std::uint32_t kAgentBytes = 0x40u;
inline constexpr std::uint32_t kAllocClassId = 0x1au;
inline constexpr std::uint32_t kAgentVtable = 0x41d03cu;
inline constexpr std::uint32_t kCleanupBytes = 0x10u;

namespace collision_query_alloc_mopp_agent {
enum class Outcome : unsigned {
    allocated,
};

template<class Port>
Outcome run(Port &port) {
    port.allocate_and_construct();
    return Outcome::allocated;
}
} // namespace collision_query_alloc_mopp_agent

} // namespace halo2::native_collision_query_alloc_mopp_agent
