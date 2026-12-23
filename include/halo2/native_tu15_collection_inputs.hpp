#pragma once
#include <cstdint>

namespace halo2 {
// The two island-agent callers own the values through the synchronous
// 304350 invocation. The first child can change their live stack copies.
struct NativeTu15CollectionInputs {
    static constexpr std::uint32_t entry = 0x304350u;
    std::uint32_t stack, receiver;
    std::uint32_t body_a, body_b, input, output;
};
} // namespace halo2
