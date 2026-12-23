#pragma once

#include <array>
#include <cstdint>
#include <type_traits>

namespace halo2::physics_world_runtime_detail { struct WorldState; }
namespace halo2::native_frame_object_orientation_fast {
using Word = std::uint32_t;
using State = physics_world_runtime_detail::WorldState;

struct Flags { bool cf{}, pf{}, af{}, zf{}, sf{}, of{}; };
struct Request {
    Word site{}, resume{};
    std::array<Word, 8> gp{};
    Flags flags{};
    Word *cursor{};
};
struct Provider {
    const void *context{};
    bool (*call)(const void *, State &, Request){};
    static inline thread_local const Provider *current{};
};

template<class Port>
inline bool transfer_port(Port &p, Word site, Word resume) {
    if constexpr (std::is_convertible_v<decltype(&p.s), State *>) {
        if (p.trace || !Provider::current) return false;
        const Request req{site, resume, p.gp, {p.flags.cf, p.flags.pf, p.flags.af, p.flags.zf, p.flags.sf, p.flags.of}, p.cursor};
        if (!Provider::current->call(Provider::current->context, p.s, req)) return false;
        p.gp = p.s.gp;
        p.flags = p.s.flags;
        return true;
    }
    return false;
}
} // namespace halo2::native_frame_object_orientation_fast
