#pragma once
#include <array>
#include <cstdint>
#include <span>
#include <type_traits>

namespace halo2::physics_world_runtime_detail { struct WorldState; }

namespace halo2::native_frame_stores {
using Word = std::uint32_t;
using State = physics_world_runtime_detail::WorldState;

// A run ends at every load, callback, register update or stack operation.
// The direct and observed paths share the same ordered field descriptions.
struct Field {
    Word site;
    std::uint16_t offset, width;
    Word value;
};

struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*publish)(const void *, State &, Word, std::span<const Field>);
    bool (*copy)(const void *, State &, Word, Word, Word, Word){};
};

// REP STOSD may commit in one guarded window only when the owner has
// excluded write observers, instruction services and partial faults.
// A decline must preserve the pre-instruction destination and count.
template<Word Site, Word Count, class Runtime>
bool clear_words(Runtime &s, Word &destination, Word &remaining) {
    static_assert(Count > 0 && Count <= 64);
    if constexpr (std::is_convertible_v<Runtime *, State *>) {
        const auto *provider = Provider::current;
        if (!provider || remaining != Count) return false;
        static constexpr auto fields = [](bool backward) {
            std::array<Field, Count> result{};
            for (Word i = 0; i < Count; ++i)
                result[i] = {Site, std::uint16_t(4 * (backward ? Count - 1 - i : i)), 4, 0};
            return result;
        };
        static constexpr auto forward = fields(false);
        static constexpr auto reverse = fields(true);
        const bool backward = (s.other_flags & 0x400u) != 0;
        const Word base = destination - (backward ? (Count - 1) * 4 : 0);
        if (!provider->publish(provider->context, s, base, backward ? reverse : forward))
            return false;
        destination += backward ? 0u - Count * 4 : Count * 4;
        remaining = 0;
        return true;
    }
    return false;
}

// A frame-local, disjoint REP MOVSD under an unobserved owner. The
// register values visible at the next instruction match all iterations.
template<class Port>
bool copy_words(Port &port, Word site) {
    if constexpr (std::is_convertible_v<decltype(&port.s), State *>) {
        const auto *p = Provider::current;
        auto &g = port.gp;
        if (port.trace || !p || !p->copy || !g[1] || g[1] > 16) return false;
        const bool backward = (port.s.other_flags & 0x400u) != 0;
        const Word delta = backward ? (g[1] - 1) * 4 : 0;
        if (!p->copy(p->context, port.s, site, g[6] - delta, g[7] - delta, g[1])) return false;
        const Word bytes = g[1] * 4;
        g[6] += backward ? 0u - bytes : bytes;
        g[7] += backward ? 0u - bytes : bytes;
        g[1] = 0;
        return true;
    }
    return false;
}

template<class Port>
void publish(Port &port, Word base, std::span<const Field> fields) {
    if constexpr (std::is_convertible_v<decltype(&port.s), State *>) {
        const auto *p = Provider::current;
        if (!port.trace && p && p->publish(p->context, port.s, base, fields)) return;
    }
    for (auto field : fields) port.store(field.site, base + field.offset, field.value, field.width);
}
} // namespace halo2::native_frame_stores
