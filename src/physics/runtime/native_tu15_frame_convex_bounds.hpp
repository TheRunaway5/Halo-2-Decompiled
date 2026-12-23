#pragma once

#include <cstdint>
#include <optional>
#include <type_traits>

namespace halo2::physics_world_runtime_detail { struct WorldState; }

namespace halo2::native_frame_convex_bounds {
using Word = std::uint32_t;
using State = physics_world_runtime_detail::WorldState;
struct Call {
    Word output, margin, transform, target;
};
using Issue = Call (*)(void *);
using Entry = void (*)(State &, const Call &);
void enter(State &, const Call &);

struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    std::optional<Word> (*invoke)(const void *, State &, void *, Issue);
};

// Issue the original pushes and virtual target read exactly once. An
// unconsumed target, including zero, returns to World's normal dispatcher.
template<class S, class Prepare> std::optional<Word> invoke(S &s, Prepare &prepare) {
    if constexpr (std::is_convertible_v<S *, State *> && requires { s.selected_observation_pcs; }) {
        const auto *p = Provider::current;
        if (p && s.selected_observation_pcs)
            return p->invoke(p->context, s, &prepare, [](void *context) {
                return (*static_cast<Prepare *>(context))();
            });
    }
    return prepare().target;
}
} // namespace halo2::native_frame_convex_bounds
