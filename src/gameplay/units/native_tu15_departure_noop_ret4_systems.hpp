#pragma once
// Native TU1.5 departure no-op stdcall stub (2E4D60).
// Pops one 4-byte stack argument and returns without modifying memory or flags.
#include <cstdint>

namespace halo2::native_departure_noop_ret4 {

inline constexpr std::uint32_t kStackPopBytes = 4u;

struct departure_noop_ret4 {
    enum class Outcome : unsigned {
        returned_noop,
    };

    template<class Abi>
    static Outcome run(Abi &abi) {
        abi.finish(kStackPopBytes);
        return Outcome::returned_noop;
    }
};

} // namespace halo2::native_departure_noop_ret4
