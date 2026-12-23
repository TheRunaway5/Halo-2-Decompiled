#pragma once
#include <array>
#include <cstdint>
#include <type_traits>

namespace halo2::physics_world_runtime_detail { struct WorldState; }
namespace halo2::native_frame_object_hierarchy_root {
using State = physics_world_runtime_detail::WorldState;
using Word = std::uint32_t;
using Registers = std::array<Word, 8>;
struct Flags { bool cf, pf, af, zf, sf, of; };
struct Request { const Registers &gp; Flags flags; Word *cursor; Word site, resume; };
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*invoke)(const void *, State &, Request);
};

template<class Port>
bool transfer_port(Port &p, Word site, Word resume) {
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
        const Flags fl{p.flags.cf, p.flags.pf, p.flags.af, p.flags.zf, p.flags.sf, p.flags.of};
        if (cursor && provider->invoke(provider->context, p.s, {p.gp, fl, cursor, site, resume})) {
            p.gp = p.s.gp;
            p.flags = p.s.flags;
            return true;
        }
    }
    return false;
}

template<class StateLike>
bool transfer_live(StateLike &s, Word site, Word resume) {
    if constexpr (std::is_convertible_v<StateLike *, State *>) {
        const auto *provider = Provider::current;
        if (!provider) return false;
        const auto *pc = s.live_instruction_cursor();
        const Flags fl{s.flags.cf, s.flags.pf, s.flags.af, s.flags.zf, s.flags.sf, s.flags.of};
        return pc && provider->invoke(provider->context, s, {s.gp, fl, pc->position, site, resume});
    }
    return false;
}
} // namespace halo2::native_frame_object_hierarchy_root
