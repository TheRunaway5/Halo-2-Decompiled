#pragma once
#include <array>
#include <cstdint>
#include <type_traits>

namespace halo2::physics_world_runtime_detail { struct WorldState; }

namespace halo2::native_frame_descriptor_nodes {
using State = physics_world_runtime_detail::WorldState;
using Word = std::uint32_t;
using Registers = std::array<Word, 8>;

struct Query {
    Word descriptor, animation;
    // A typed caller supplies its actual return PC. Zero means a caller
    // already published the return and argument before entering 1E3150.
    Word resume;
};
struct Answer { Word node{}, cursor{}; };
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*resolve)(const void *, State &, const Registers &, Query, Answer &);
};

template<class S, class Flags>
bool invoke(S &state, Registers &gp, Flags &flags, Query query) {
    if constexpr (std::is_convertible_v<S *, State *>) {
        const auto *provider = Provider::current;
        Answer answer;
        if (!provider || !provider->resolve(provider->context, state, gp, query, answer)) return false;
        gp[0] = answer.node;
        gp[1] = answer.cursor;
        gp[2] = query.descriptor;
        if (!query.resume) gp[4] += 8;
        // Every admitted exit ends in TEST zero or CMP -1,-1.
        flags.logic(0, 4);
        return true;
    }
    return false;
}

template<class Port>
bool lookup(Port &port, Word graph, Word animation, Word resume) {
    return !port.trace && invoke(port.s, port.gp, port.flags, {graph, animation, resume});
}
} // namespace halo2::native_frame_descriptor_nodes
