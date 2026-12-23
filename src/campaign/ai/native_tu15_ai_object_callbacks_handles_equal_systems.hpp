#pragma once
// Pure native domain logic for AI callback handle equality predicate (267A40).
#include <cstdint>

namespace halo2::native_ai_object_callbacks_handles_equal {
namespace ai_object_callbacks_handles_equal {

enum class Access : unsigned {
    arg_lhs_r,
    arg_rhs_r,
};

enum class Outcome : unsigned {
    not_equal,
    equal,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint32_t lhs = memory.load32(Access::arg_lhs_r, adapter.esp_off(4u));
    const std::uint32_t rhs = memory.load32(Access::arg_rhs_r, adapter.esp_off(8u));
    const bool eq = adapter.compare_and_finish(lhs, rhs);
    return eq ? Outcome::equal : Outcome::not_equal;
}

} // namespace ai_object_callbacks_handles_equal
} // namespace halo2::native_ai_object_callbacks_handles_equal
