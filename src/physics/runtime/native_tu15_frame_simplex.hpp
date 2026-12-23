#pragma once
#include <cstdint>
#include <type_traits>

namespace halo2::physics_world_runtime_detail { struct WorldState; }
namespace halo2::native_simplex_source_owner_detail { struct NoInstructionHook; }

namespace halo2::native_frame_simplex {
using State = physics_world_runtime_detail::WorldState;

enum class Stage {
    features, first, second, last_first, transform_second,
    candidate_first, candidate_second, candidate_last
};
enum class Result { fallback, completed, blocked };
// 2F898F supplies two shapes, the local pair cache, its relative
// transform and the separation result. The last three are fixed offsets
// from top. Only the parent's saved registers need additional values.
struct PairInput {
    std::uint32_t top, first, second, saved_bp, saved_si, saved_di;
};
using Continuation = void (*)(State &);
void continue_pair(State &);
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    Result (*run)(const void *, State &, Stage);
    bool (*start)(const void *, State &, std::uint32_t *, PairInput){};
};

template<class Port>
bool start_pair(Port &pair) {
    if constexpr (std::is_convertible_v<decltype(&pair.s), State *>) {
        const auto *p = Provider::current;
        auto &g = pair.gp;
        if (!p || !p->start || pair.trace ||
            !p->start(p->context, pair.s, pair.cursor, {g[4], g[3], g[0], g[5], g[6], g[7]})) return false;
        g = pair.s.gp;
        pair.flags = pair.s.flags;
        return true;
    }
    return false;
}

template<class S, class Before>
Result run(S &state, Before &, Stage stage) {
    // The physical oracle and private step/trace drivers share this
    // controller. Only the selected World owner binds the silent hook.
    if constexpr (std::is_same_v<Before, native_simplex_source_owner_detail::NoInstructionHook> &&
                  std::is_convertible_v<S *, State *> && requires { state.selected_observation_pcs; }) {
        const auto *p = Provider::current;
        if (p && state.selected_observation_pcs) return p->run(p->context, state, stage);
    }
    return Result::fallback;
}
} // namespace halo2::native_frame_simplex
