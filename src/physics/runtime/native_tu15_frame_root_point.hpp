#pragma once
#include <array>
#include <cstdint>
#include <type_traits>

namespace halo2::physics_world_runtime_detail { struct WorldState; }
namespace halo2::native_frame_root_point {
using State = physics_world_runtime_detail::WorldState;
using Word = std::uint32_t;
using Registers = std::array<Word, 8>;
struct Request { const Registers &gp; Word *cursor; Word site, observed_site, resume, handle, dst; };
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*invoke)(const void *, State &, Request);
};

template<class Port>
bool transfer_port(Port &p, Word site, Word resume, Word handle, Word dst) {
    if constexpr (std::is_convertible_v<decltype(&p.s), State *>) {
        const auto *provider = Provider::current;
        if (!provider || p.trace) return false;
        Word *cursor = p.cursor;
        if (!cursor) {
            const auto *pc = p.s.live_instruction_cursor();
            cursor = pc ? pc->position : nullptr;
        }
        if (cursor && provider->invoke(provider->context, p.s, {p.gp, cursor, site, site, resume, handle, dst})) {
            p.gp = p.s.gp;
            p.flags = p.s.flags;
            return true;
        }
    }
    return false;
}

template<class StateLike>
bool transfer_live(StateLike &s, Word site, Word observed_site, Word resume, Word handle, Word dst) {
    if constexpr (std::is_convertible_v<StateLike *, State *>) {
        const auto *provider = Provider::current;
        if (!provider) return false;
        const auto *pc = s.live_instruction_cursor();
        return provider->invoke(provider->context, s,
                                {s.gp, pc ? pc->position : nullptr, site, observed_site, resume, handle, dst});
    }
    return false;
}
} // namespace halo2::native_frame_root_point
