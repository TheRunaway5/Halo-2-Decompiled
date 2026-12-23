#pragma once

#include <array>
#include <cstdint>
#include <type_traits>
#include <utility>

namespace halo2::native_motion_basis {
using Word=std::uint32_t;
struct Request {
    Word controller,body,forward,up;
};

// The state dispatcher is also used by standalone and replay callers.
// Only the live, admitted owner can supply a writable basis in that bank.
template<class State> struct Provider {
    using Registers=std::array<Word,8>;
    using Flags=std::remove_cvref_t<decltype(std::declval<State&>().flags)>;
    inline static thread_local const Provider* current{};
    const void* context;
    bool (*prepare)(const void*,State&,Registers&,Flags&,const Request&);
    template<class Adapter> static bool try_prepare(Adapter& a,Word body) {
        if(a.trace || !current)return false;
        const Request args{a.gp[0],body,a.gp[3],a.gp[1]};
        return current->prepare(current->context,a.s,a.gp,a.flags,args);
    }
};
} // namespace halo2::native_motion_basis
