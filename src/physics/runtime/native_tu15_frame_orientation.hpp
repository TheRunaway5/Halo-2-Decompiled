#pragma once
#include "physics/runtime/physics_step_internal.hpp"
#include <array>
#include <cmath>
#include <cstdint>
#include <type_traits>

namespace halo2::physics_world_runtime_detail { struct WorldState; }
namespace halo2::native_frame_orientation {
using State = physics_world_runtime_detail::WorldState;
using Word = std::uint32_t;
using Registers = std::array<Word,8>;
enum class Gate { attached, flagged, definition, floating };

// The three integer decisions in FA8C0. Each exit exposes different
// EAX, ECX, EDX and flags. The floating-point test starts at FA917.
template<class Flags,class Member,class Read>
Gate integer_tests(Registers &g,Flags &flags,Member member,Read read) {
    if (flags.minus(member(0xfa8ddu,0x14u),0xffffffffu,4)) return Gate::attached;
    g[0] = member(0xfa8e7u,4u) >> 7;
    if (flags.logic(g[0]&1u,1)) return Gate::flagged;
    g[1] = member(0xfa8f5u,0u);
    g[2] = read(0xfa8f7u,0x4f0414u,4);
    g[1] = flags.shift(flags.logic(g[1]&65535u,4),4,4);
    g[0] = read(0xfa906u,g[2]+g[1]+8u,4);
    return flags.logic(read(0xfa90au,g[0]+0xbcu,1)&1u,1) ? Gate::floating : Gate::definition;
}

// FA917..FA92F. The regular owner reads at each instruction. The silent
// path supplies the same three words only when rejection is exact.
template<class Machine,class Read>
bool floating_test(Machine &s,Word base,Read read) {
    namespace fp = physics_step_detail;
    auto &st = s.fp;
    st.push(fp::ext(fp::f(read(0xfa917, base + 0x84))));
    st.st(0) = fp::sub(st.st(0), fp::ext(fp::f(read(0xfa91d, 0x46a0d0))));
    st.st(0) = std::fabs(st.st(0));
    st.push(fp::ext(fp::f(read(0xfa925, 0x46a0ec))));
    s.compare_and_pop(st.st(1));
    st.pop();
    return s.flags.cf || s.flags.zf;
}

struct Request { const Registers &gp; Word *cursor; Word object; };
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*invoke)(const void *,State &,Request);
};

template<class Port>
bool transfer(Port &p, Word object) {
    if constexpr (std::is_convertible_v<decltype(&p.s), State *>) {
        const auto *provider = Provider::current;
        if (provider && !p.trace && provider->invoke(provider->context,p.s,{p.gp,p.cursor,object})) {
            p.gp = p.s.gp;
            p.flags = p.s.flags;
            return true;
        }
    }
    return false;
}
} // namespace halo2::native_frame_orientation
