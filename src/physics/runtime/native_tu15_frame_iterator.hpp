#pragma once

#include "halo2/native_tu15_object_scan_kernel.hpp"
#include <array>
#include <cstdint>
#include <type_traits>

namespace halo2::physics_world_runtime_detail { struct WorldState; }

namespace halo2::native_frame_iterator {
using Word = std::uint32_t;
using Registers = std::array<Word, 8>;
using State = physics_world_runtime_detail::WorldState;

struct Answer {
    NativeTu15ObjectScanResult result;
    Word pool{}, limit{};
};

struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*scan)(const void *, State &, const Registers &, Word *, Word, Word, bool, Answer &);
};

// Both entry paths expose the same caller-saved registers, including
// CL on a match and EDX on an initially exhausted iterator.
template<class Flags>
Word finish(Registers &gp, Flags &flags, const NativeTu15ObjectScanResult &result, Word pool, Word limit) {
    gp[0]=result.object;gp[1]=result.index;
    std::uint32_t final_pc{};
    switch(result.exit) {
    case NativeTu15ObjectScanExit::initial_bound:
        gp[2]=pool;flags.minus(result.index,limit,4);final_pc=0xbcf65u;break;
    case NativeTu15ObjectScanExit::exhausted:
        gp[2]=result.datum;flags.logic(0,4);final_pc=0xbcf47u;break;
    case NativeTu15ObjectScanExit::matched:
        gp[1]=(result.index&0xffffff00u)|result.kind;gp[2]=result.datum;
        flags.logic(result.selected_bit,4);final_pc=0xbcf58u;break;
    }
    return final_pc;
}

// The initial argument is pushed before the caller initializes the
// iterator. Leave that store in place so faults in the setup still see it.
template<class Port>
bool advance(Port &p, Word iterator, Word resume, bool pushed = false) {
    if constexpr (std::is_convertible_v<decltype(&p.s), State *>) {
        const auto *provider = Provider::current;
        Answer answer;
        if (p.trace || !provider ||
            !provider->scan(provider->context, p.s, p.gp, p.cursor, iterator, resume, pushed, answer))
            return false;
        if (pushed) p.gp[4] += 4;
        *p.cursor = finish(p.gp, p.flags, answer.result, answer.pool, answer.limit);
        return true;
    }
    return false;
}
} // namespace halo2::native_frame_iterator
