#pragma once
#include <cstdint>
#include <type_traits>

namespace halo2::physics_world_runtime_detail { struct WorldState; }

namespace halo2::native_frame_curve_remainder {
using Word = std::uint32_t;
using State = physics_world_runtime_detail::WorldState;

// Only the two LiveSupport samplers can supply this pair of arguments.
// The CALL has already committed. An ineligible child uses that same word.
enum class Sample : Word { periodic = 0x17f7c5, transition = 0x17f8e9 };

struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*reduce)(const void *, State &, Sample, Word *);
    bool (*wheel)(const void *, State &, Word phase);
};

inline bool wheel(State &state, Word phase) {
    const auto *p = Provider::current;
    return p && p->wheel(p->context, state, phase);
}

template<class Caller>
bool reduce(Caller &caller, Sample sample, Word *cursor) {
    if constexpr (std::is_convertible_v<Caller *, State *>) {
        const auto *p = Provider::current;
        return p && cursor && p->reduce(p->context, caller, sample, cursor);
    }
    return false;
}
} // namespace halo2::native_frame_curve_remainder
