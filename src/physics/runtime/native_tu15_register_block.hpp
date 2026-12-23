#pragma once
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_tu15_contact {
// For a TU1.5 block containing only register arithmetic, the next read,
// store or child call will publish its own PC. Require masked SIMD
// exceptions and a cursor with no observers or service sites in the block.
// Recheck at every block boundary since callbacks can turn on tracing.
template<class State, class F> void register_block(State &s, F block) {
    const auto *cursor = s.live_instruction_cursor();
    if (cursor && s.literal_service_sites && s.has_literal_service_sites(*cursor) &&
        !(cursor->first_trace && *cursor->first_trace) &&
        !(cursor->second_trace && *cursor->second_trace) &&
        (_mm_getcsr() & 0x1f80u) == 0x1f80u) {
        block([](std::uint32_t) {});
    } else {
        block([&](std::uint32_t pc) { s.instruction_literal(pc); });
    }
}
} // namespace halo2::native_tu15_contact
