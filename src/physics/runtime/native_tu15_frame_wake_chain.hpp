#pragma once
#include <array>
#include <cstdint>
#include <type_traits>

namespace halo2::physics_world_runtime_detail { struct WorldState; }
namespace halo2::native_frame_wake_chain {
using State = physics_world_runtime_detail::WorldState;
using Word = std::uint32_t;
using Registers = std::array<Word, 8>;
struct Request { const Registers &gp; Word *cursor; Word site, resume, handle; bool tail; };
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*invoke)(const void *, State &, Request);
};

template<class Port>
bool transfer(Port &p, Word site, Word resume, Word handle, bool tail = false) {
    if constexpr (std::is_convertible_v<decltype(&p.s), State *>) {
        const auto *provider = Provider::current;
        if (!provider || p.trace) return false;
        Word *cursor = nullptr;
        if constexpr (requires { p.cursor; }) cursor = p.cursor;
        else if constexpr (requires { p.publication.cursor; }) {
            if (!p.publication.remapped.empty()) return false;
            cursor = p.publication.cursor;
        }
        if (!cursor) {
            const auto *pc = p.s.live_instruction_cursor();
            cursor = pc ? pc->position : nullptr;
        }
        if (cursor && provider->invoke(provider->context, p.s, {p.gp, cursor, site, resume, handle, tail})) {
            p.gp = p.s.gp;
            p.flags = p.s.flags;
            return true;
        }
    }
    return false;
}

template<class StateLike>
bool transfer_state(StateLike &s, Word *cursor, Word site, Word resume, Word handle, bool tail = false) {
    if constexpr (std::is_convertible_v<StateLike *, State *>) {
        const auto *provider = Provider::current;
        if (provider && provider->invoke(provider->context, s, {s.gp, cursor, site, resume, handle, tail}))
            return true;
    }
    return false;
}

template<class StateLike>
bool transfer_live(StateLike &s, Word site, Word resume, Word handle, bool tail = false) {
    if constexpr (std::is_convertible_v<StateLike *, State *>) {
        const auto *provider = Provider::current;
        if (!provider) return false;
        const auto *pc = s.live_instruction_cursor();
        return pc && provider->invoke(provider->context, s, {s.gp, pc->position, site, resume, handle, tail});
    }
    return false;
}
} // namespace halo2::native_frame_wake_chain
