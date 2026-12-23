#pragma once
#include <array>
#include <cstdint>
#include <type_traits>

namespace halo2::physics_world_runtime_detail { struct WorldState; }
namespace halo2::native_frame_kind_slot {
using State = physics_world_runtime_detail::WorldState;
using Word = std::uint32_t;
using Registers = std::array<Word,8>;
struct Request { const Registers &gp; Word *cursor; Word kind, count; };
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*invoke)(const void *,State &,Request);
};

// The engine may have rewritten both the record and its own session.
// Transfer only the actual caller registers and literal count.
template<class Port>
bool transfer(Port &p,Word kind,Word count) {
    if constexpr (std::is_convertible_v<decltype(&p.s), State *>) {
        const auto *provider = Provider::current;
        if (provider && !p.trace && provider->invoke(provider->context,p.s,{p.gp,p.cursor,kind,count})) {
            p.gp = p.s.gp;
            p.flags = p.s.flags;
            return true;
        }
    }
    return false;
}
} // namespace halo2::native_frame_kind_slot
