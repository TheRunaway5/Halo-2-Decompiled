#pragma once
#include <array>
#include <cstdint>
#include <type_traits>

namespace halo2::physics_world_runtime_detail { struct WorldState; }

namespace halo2::native_frame_resource_query {
using Word = std::uint32_t;
using State = physics_world_runtime_detail::WorldState;
using Registers = std::array<Word, 8>;
struct Answer {
    Word resource{}, fence_or_parent{};
    bool busy{};
};
struct ScanResult {
    Word eax, ecx, edx;
    bool empty;
};
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*query)(const void *, State &, const Registers &, Word, Answer &);
    bool (*scan)(const void *, State &, Word *, const Registers &, Word, ScanResult &){};
};

// The caller still owns the cache block at 130D91. Keep that word
// native all the way through the scan instead of reloading it at 22A795.
template<class Entry>
bool scan(Entry &entry, Word block) {
    if constexpr (std::is_convertible_v<decltype(&entry.s), State *>) {
        const auto *provider = Provider::current;
        ScanResult result{};
        if (!provider || !provider->scan || entry.trace ||
            !provider->scan(provider->context, entry.s, entry.cursor, entry.gp, block, result)) return false;
        entry.gp[0] = result.eax;
        entry.gp[1] = result.ecx;
        entry.gp[2] = result.edx;
        if (result.empty) entry.flags.logic(result.ecx, 4);
        else entry.flags.logic(0u, 1);
        entry.publish(result.empty ? 0x22a80cu : 0x22a804u);
        return true;
    }
    return false;
}

// On the live frame the scan only needs a positive busy count and the
// selected pointer and fence left by 4057F0. Observed callers still enter
// the original child with its entire register file and stack.
template<class Io, class Machine>
bool query(Io &io, Machine &m, Word resource) {
    if constexpr (requires { io.s; io.trace; }) {
        if constexpr (std::is_convertible_v<decltype(&io.s), State *>) {
            const auto *provider = Provider::current;
            Answer out;
            if (!provider || io.trace || !provider->query(provider->context, io.s, m.gp, resource, out)) return false;
            m.gp[0] = out.busy;
            m.gp[1] = out.resource;
            m.gp[2] = out.fence_or_parent;
            m.flags.logic(m.gp[0], 1); // TEST AL,AL after SETG at 22A7ED
            return true;
        }
    }
    return false;
}
} // namespace halo2::native_frame_resource_query
