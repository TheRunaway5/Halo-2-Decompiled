#pragma once

#include <array>
#include <cstdint>
#include <type_traits>
#include <utility>

namespace halo2::native_slide_contacts {
using Word=std::uint32_t;
enum class Site { preferred, scan, final, normal };
struct Contact {
    Site site;
    Word physics,velocity,contact,radius,flags;
};
struct Normal {
    Word physics,velocity,count,output;
};

// Only the authenticated live tick installs a provider. The ordinary
// adapter also runs in observed, standalone and replay builds that do
// not have permission to retain live pointers or combine writes.
template<class State> struct Calls {
    using Registers=std::array<Word,8>;
    using Flags=std::remove_cvref_t<decltype(std::declval<State&>().flags)>;
    inline static thread_local const Calls* current{};
    const void* owner;
    bool (*test)(const void*,State&,Registers&,Flags&,const Contact&);
    bool (*normal)(const void*,State&,Registers&,Flags&,const Normal&);
    template<class Port> static const Calls* available(Port& input) {
        if(input.trace || !current)return nullptr;
        return current;
    }
};
} // namespace halo2::native_slide_contacts
