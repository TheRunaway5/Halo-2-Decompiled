#pragma once

#include <array>
#include <cstdint>
#include <type_traits>

namespace halo2::physics_world_runtime_detail { struct WorldState; }

namespace halo2::native_frame_search {
using Word = std::uint32_t;
using Registers = std::array<Word, 8>;
using State = physics_world_runtime_detail::WorldState;

struct Query {
    Word table, key, stride, resume;
    // Nonzero when the caller reads a definition pointer after saving
    // the key. Resolve that pointer only after checking stack aliases.
    Word definition_offset{};
};

// Two callers also save the chosen graph or three output identifiers
// between the argument setup and the lookup. These can alias the table.
struct Saved {
    Word address{}, count{};
    std::array<Word, 3> words{};
    Word width{4};
};

struct Answer {
    Word result{}, midpoint{}, low{}, high{}, definition_table{};
    bool probed{}, endpoint{};
};

struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*lookup)(const void *, State &, const Registers &, Query, Saved, Answer &);
    void (*indirect)(const void *, State &);
};

// Only an admitted live owner supplies native storage. An observer,
// comparison replay or imported call needs every intermediate access.
template<class S, class Flags>
bool invoke(S &state, Registers &gp, Flags &flags, const Registers &entry,
            Query query, Saved saved = {}) {
    if constexpr (std::is_convertible_v<S *, State *>) {
        const auto *provider = Provider::current;
        Answer answer;
        if (!provider || !provider->lookup(provider->context, state, entry, query, saved, answer)) return false;
        gp = entry;
        gp[0] = answer.result;
        if (query.definition_offset) gp[2] = answer.definition_table;
        if (answer.probed) {
            gp[1] = answer.result;
            gp[2] = answer.midpoint;
        }
        if (answer.result) flags.logic(answer.result, 4);
        else if (answer.endpoint) flags.logic(1, 1);
        else flags.minus(answer.low, answer.high, 4);
        return true;
    }
    return false;
}

template<class Port>
bool lookup(Port &port, const Registers &entry, Query query, Saved saved = {}) {
    return !port.trace && invoke(port.s, port.gp, port.flags, entry, query, saved);
}

template<class S>
void indirect(S &state) {
    if constexpr (std::is_convertible_v<S *, State *>) {
        if (const auto *p = Provider::current; p && p->indirect) p->indirect(p->context, state);
    }
}
} // namespace halo2::native_frame_search
