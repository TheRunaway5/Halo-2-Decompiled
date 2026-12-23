#pragma once
#include <cstdint>
#include <type_traits>

namespace halo2::physics_world_runtime_detail { struct WorldState; }

namespace halo2::native_particle_curve {
using Word = std::uint32_t;
using State = physics_world_runtime_detail::WorldState;

// 24FFE0 owns the endpoint indices and the original scratch area.
// A refusal must precede both x87 conversions and every scratch write.
struct Request {
    Word property, inputs, lower, upper, scratch, saved_edi;
};

struct Result {
    Word accumulator, index, upper;
};

// The flock caller supplies typed source fields and the location of the
// observable CALL residue. No argument or return value travels through it.
struct ParticleProperty {
    Word property, inputs, frame, saved_ebp, saved_edi, return_pc;
};
struct PropertyResult : Result {
    Word exit_pc;
};

struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*sample)(const void *, State &, const Request &, Result &);
    bool (*property)(const void *, State &, const ParticleProperty &, PropertyResult &, const Word *){};
};
// The caller keeps its locals until all admission checks have passed.
// A trace needs a real child boundary and always takes the ordinary call.
template<class Port> bool try_flock_property(Port &caller, Word next) {
    if constexpr (std::is_convertible_v<decltype(&caller.s), State *>) {
        const auto *provider = Provider::current;
        if (!provider || !provider->property || caller.trace || !caller.cursor) return false;
        auto &g = caller.gp;
        const ParticleProperty request{g[6], g[3], g[4], g[5], g[7], next};
        PropertyResult value{};
        if (!provider->property(provider->context, caller.s, request, value, caller.cursor)) return false;
        g[0] = value.accumulator;
        g[1] = value.index;
        g[2] = value.upper;
        caller.flags = caller.s.flags;
        caller.s.gp = g;
        *caller.cursor = value.exit_pc;
        return true;
    }
    return false;
}
} // namespace halo2::native_particle_curve
