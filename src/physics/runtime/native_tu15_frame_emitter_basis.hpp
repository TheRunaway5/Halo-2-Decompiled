#pragma once
#include <cstdint>
#include <type_traits>

namespace halo2::physics_world_runtime_detail { struct WorldState; }

namespace halo2::native_frame_emitter_basis {
using State = physics_world_runtime_detail::WorldState;
using Word = std::uint32_t;
inline constexpr Word angles = 0x250923, compose = 0x250937;
inline constexpr Word euler_target = 0x1458a0, product_target = 0x1459b0;
struct Angles { Word output, roll, pitch; };
struct Product { Word output, left, right; };
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*euler)(const void *, State &, Word *, Angles);
    bool (*multiply)(const void *, State &, Word *, Product);
};

// The genuine CALL store precedes each independent admission. Use the
// current child registers, including the two fresh emitter loads after
// 1458A0. Traces and remapped publications keep their original route.
template<Word Target, class Port, class Value>
bool transfer(Port &port, Value &s, Word site, Word pitch) {
    if constexpr (std::is_convertible_v<Value *, State *> &&
                  (Target == euler_target || Target == product_target)) {
        const auto *p = Provider::current;
        if (!p || port.trace || !port.publication.remapped.empty()) return false;
        if constexpr (Target == euler_target)
            return site == angles && p->euler(p->context, s, port.publication.cursor, {s.gp[0], s.gp[2], pitch});
        else
            return site == compose && p->multiply(p->context, s, port.publication.cursor, {s.gp[0], s.gp[2], s.gp[1]});
    }
    return false;
}
} // namespace halo2::native_frame_emitter_basis
