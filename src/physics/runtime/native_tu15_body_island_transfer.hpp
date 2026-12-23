#pragma once

#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <utility>

namespace halo2::native_body_island_transfer {
using Word = std::uint32_t;
using State = physics_world_runtime_detail::WorldState;
using Registers = std::array<Word, 8>;
using Flags = physics_contact_runtime_detail::Flags;
inline constexpr Word transform_site = 0x1d9043u, tick_site = 0x1d71fcu, target = 0x315c90u;

struct Query { Word site, body, output; };
struct Result {
    enum { declined, dispatched, direct } route;
    Word active{};
    unsigned long long *faults{};
};
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    Result (*call)(const void *, State &, Word *, const Registers &, const Flags &, Query);
};

// A cold input or an observed output can still refuse after the two PUSHes.
// Resume the exact dispatcher with the published CALL frame in that case.
// Only an unobserved, committed byte supplies the result without a load.
template<class Dispatch>
bool query(State &s, Word *cursor, Registers &gp, Flags &flags, Query input, Word &active, Dispatch dispatch) {
    const auto *provider = Provider::current;
    if (!provider || !cursor) return false;
    const auto answer = provider->call(provider->context, s, cursor, gp, flags, input);
    if (answer.route == Result::declined) return false;
    if (answer.route == Result::direct) {
        active = answer.active;
        *cursor = input.site + 5u;
    } else {
        struct Restore {
            const Provider *prior = std::exchange(Provider::current, nullptr);
            ~Restore() { Provider::current = prior; }
        } restore;
        try {
            dispatch();
            *cursor = input.site + 5u;
            active = physics_step_detail::r(s.memory, s.gp[0], 1);
        } catch (...) {
            if (answer.faults) ++*answer.faults;
            throw;
        }
    }
    gp = s.gp;
    flags = s.flags;
    return true;
}
} // namespace halo2::native_body_island_transfer
