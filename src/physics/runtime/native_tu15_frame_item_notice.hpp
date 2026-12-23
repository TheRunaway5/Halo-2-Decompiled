#pragma once
#include <array>
#include <cstdint>
#include <type_traits>

namespace halo2::physics_world_runtime_detail { struct WorldState; }
namespace halo2::native_frame_item_notice {
using State = physics_world_runtime_detail::WorldState;
using Word = std::uint32_t;
using Registers = std::array<Word, 8>;
struct Request { const Registers &gp; Word *cursor; Word site, observed_site, resume, record; };
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*invoke)(const void *, State &, Request);
};

template<class StateLike>
bool transfer_state(StateLike &s, Word *cursor, Word site, Word resume, Word record) {
    if constexpr (std::is_convertible_v<StateLike *, State *>) {
        const auto *provider = Provider::current;
        if (provider && provider->invoke(provider->context, s, {s.gp, cursor, site, site, resume, record}))
            return true;
    }
    return false;
}

template<class StateLike>
bool transfer_live(StateLike &s, Word site, Word observed_site, Word resume, Word record) {
    if constexpr (std::is_convertible_v<StateLike *, State *>) {
        const auto *provider = Provider::current;
        if (!provider) return false;
        const auto *pc = s.live_instruction_cursor();
        return provider->invoke(provider->context, s,
                                {s.gp, pc ? pc->position : nullptr, site, observed_site, resume, record});
    }
    return false;
}

template<class StateLike>
bool transfer_live(StateLike &s, Word site, Word resume, Word record) {
    return transfer_live(s, site, site, resume, record);
}
} // namespace halo2::native_frame_item_notice
