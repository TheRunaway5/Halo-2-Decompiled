#pragma once
#include <array>
#include <cstdint>
#include <type_traits>
#include <utility>

namespace halo2::native_platform_motion {
using Word=std::uint32_t;
struct Motion {
    Word character,body,ground,displacement;
};

template<class State> struct Provider {
    using Registers=std::array<Word,8>;
    using Flags=std::remove_cvref_t<decltype(std::declval<State&>().flags)>;
    inline static thread_local const Provider* current{};
    const void* context;
    bool (*update)(const void*,State&,Registers&,Flags&,const Motion&);
    template<class Port> static bool try_update(Port& port,const Motion& args) {
        return !port.trace && current && current->update(current->context,port.s,port.gp,port.flags,args);
    }
};
} // namespace halo2::native_platform_motion
