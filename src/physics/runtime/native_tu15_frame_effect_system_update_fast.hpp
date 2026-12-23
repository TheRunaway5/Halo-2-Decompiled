#pragma once
#include "halo2/physics_world_runtime.hpp"
#include <array>
#include <cstdint>
#include <type_traits>

namespace halo2::physics_world_runtime_detail { struct WorldState; }
namespace halo2::native_frame_effect_system_update_fast {
using State = physics_world_runtime_detail::WorldState;
using Word = std::uint32_t;
using Registers = std::array<Word, 8>;
using Memory = SourcePhysicsContactMemory;
using Abi = SourcePhysicsWorldRuntimeAbi;
using Observer = SourcePhysicsContactRecordObserver;
using Services = SourcePhysicsWorldRuntimeServices;
struct Flags { bool cf, pf, af, zf, sf, of; };
struct Request { const Registers &gp; Flags flags; Word *cursor; Word site, resume; };
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*invoke)(const void *, State &, Request);
    bool (*invoke_abi)(const void *, Memory &, Abi &, const Observer &, const Services &, Word, Word);
};

template<class Port>
bool transfer_port(Port &p, Word site, Word resume) {
    if constexpr (std::is_convertible_v<decltype(&p.s), State *>) {
        const auto *provider = Provider::current;
        if (!provider || p.trace) return false;
        const Flags fl{p.flags.cf, p.flags.pf, p.flags.af, p.flags.zf, p.flags.sf, p.flags.of};
        if (!provider->invoke(provider->context, p.s, {p.gp, fl, p.cursor, site, resume})) return false;
        p.gp = p.s.gp;
        p.flags = p.s.flags;
        return true;
    }
    return false;
}

inline bool transfer_abi(Memory &m, Abi &a, const Observer &o, const Services &s, Word site, Word resume) {
    const auto *provider = Provider::current;
    return provider && provider->invoke_abi(provider->context, m, a, o, s, site, resume);
}
} // namespace halo2::native_frame_effect_system_update_fast
