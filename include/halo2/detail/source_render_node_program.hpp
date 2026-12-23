#pragma once
#include <array>
#include <cstdint>
#include <span>

namespace halo2::detail {
// A snapshot of BF0C0's pure descendants. No pointer into a WORLD bank,
// animation channel, mutable placement frame or write lease survives.
struct SourceRenderNodeProgram {
    using Word=std::uint32_t;
    using Matrix=std::array<Word,13>;
    using Orientation=std::array<Word,8>;
    struct Root {
        Matrix matrix;
        Word mxcsr,epsilon;
    };
    struct Child {
        Orientation local;
        Word parent;
    };
    using Compose=void (*)(const Root&,std::span<const Child>,std::span<std::byte>) noexcept;
    static constexpr unsigned max_children=4096u/sizeof(Matrix);
    // The nonzero quaternion branch of 144CF0 performs eight stores.
    // The scale and position add three, then 145560 performs nine.
    static constexpr unsigned stores_per_child=20;
};
}
