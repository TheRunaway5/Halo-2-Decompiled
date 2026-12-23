#pragma once
#include <array>
#include <cstdint>
#include <type_traits>

namespace halo2::physics_contact_runtime_detail { struct Flags; }
namespace halo2::physics_world_runtime_detail { struct WorldState; }

namespace halo2::native_frame_swarm_inputs {
using Word = std::uint32_t;
using Registers = std::array<Word, 8>;
using State = physics_world_runtime_detail::WorldState;
using Flags = physics_contact_runtime_detail::Flags;
enum class Source { swarm, particle };

struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*evaluate)(const void *, State &, Word *, Registers &, Flags &, Source);
};

template<class Port>
bool transfer(Port &caller, Source kind) {
    if constexpr (std::is_convertible_v<decltype(&caller.s), State *>) {
        const auto *route = Provider::current;
        return route && !caller.trace && caller.cursor &&
               route->evaluate(route->context, caller.s, caller.cursor, caller.gp, caller.flags, kind);
    }
    return false;
}
} // namespace halo2::native_frame_swarm_inputs
