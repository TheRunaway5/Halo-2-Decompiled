#pragma once
#include <array>
#include <cstdint>
#include <type_traits>

namespace halo2::physics_world_runtime_detail { struct WorldState; }
namespace halo2::native_frame_motion_kind {
using State = physics_world_runtime_detail::WorldState;
using Word = std::uint32_t;
using Registers = std::array<Word, 8>;
struct Request { const Registers &gp; Word *cursor; Word site, observed_site, resume; };
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*invoke)(const void *, State &, Request);
};

template<class StateLike>
bool transfer_live(StateLike &s, Word site, Word observed_site, Word resume) {
    if constexpr (std::is_convertible_v<StateLike *, State *>) {
        const auto *provider = Provider::current;
        if (!provider) return false;
        const auto *pc = s.live_instruction_cursor();
        return provider->invoke(provider->context, s,
                                {s.gp, pc ? pc->position : nullptr, site, observed_site, resume});
    }
    return false;
}

template<class StateLike>
bool transfer_live(StateLike &s, Word site, Word resume) {
    return transfer_live(s, site, site, resume);
}
} // namespace halo2::native_frame_motion_kind
