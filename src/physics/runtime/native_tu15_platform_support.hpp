#pragma once
#include <array>
#include <cstdint>
#include <type_traits>
#include <utility>

namespace halo2::native_platform_support {
using Word=std::uint32_t;
struct Request {
    Word character_slot,ground,offset,rotation;
};

// Optional because the standalone platform solver, replay and per-call
// verification do not hold the live world's scratch and memory permissions.
template<class State> struct Provider {
    using Registers=std::array<Word,8>;
    using Flags=std::remove_cvref_t<decltype(std::declval<State&>().flags)>;
    inline static thread_local const Provider* current{};
    const void* context;
    bool (*select)(const void*,State&,Registers&,Flags&,const Request&);

    template<class Port> static bool try_select(Port& port,const Request& args) {
        return !port.trace && current && current->select(current->context,port.s,port.gp,port.flags,args);
    }
};
} // namespace halo2::native_platform_support
