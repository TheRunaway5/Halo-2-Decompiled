#pragma once

#include <cstdint>
#include <type_traits>

namespace halo2::physics_world_runtime_detail { struct WorldState; }

namespace halo2::native_frame_integer_queries {
using State = physics_world_runtime_detail::WorldState;
using Word = std::uint32_t;

enum class Query : unsigned char { none, cluster, hierarchy, slot, kind, both, channel, hold };

// Only the actual cross-owner calls. In particular the damage unit's
// canonical DAD34 has a different observation PC and stays in that unit.
constexpr Query route(Word site, Word target) {
    switch (site) {
    case 0x17c637: return target == 0x11e780 ? Query::cluster : Query::none;
    case 0x17c351: return target == 0xbbd10 ? Query::hierarchy : Query::none;
    case 0x168d30: case 0x1f041a: case 0x1f0ccf: case 0x1f0cfc:
        return target == 0xce230 ? Query::slot : Query::none;
    case 0x16900a: case 0x16b61e: case 0x16b39a: case 0x10b239: case 0x16921f:
        return target == 0x11e060 ? Query::kind : Query::none;
    case 0x16b533: case 0x1067ac: case 0xeb3f5: case 0x15389f: case 0x16b3e3: case 0x10509d:
        return target == 0xcfb40 ? Query::both : Query::none;
    case 0x1efe29: case 0x1efe8b: case 0x1efeed: case 0x1eff2b: case 0x1eff8e: case 0x1effdf:
        return target == 0x13f620 ? Query::hold : Query::none;
    case 0x251158: return target == 0x22ac90 ? Query::channel : Query::none;
    default: return Query::none;
    }
}

struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*invoke)(const void *, State &, Word, Query);
};

// The caller has already pushed its return PC and handed off the live
// registers. A refusal leaves that frame exactly as the old route saw it.
template<class Caller>
bool complete(Caller &s, Word site, Word target) {
    if constexpr (std::is_convertible_v<Caller *, State *>) {
        const auto query = route(site, target);
        if (query == Query::none) return false;
        const auto *p = Provider::current;
        return p && p->invoke(p->context, s, site, query);
    }
    return false;
}

// The second field may fault after MOV has already published the first.
template<class Read>
void effect_channel(Word &result, Word object, Read read) {
    result = read(0x22ac90, object + 8);
    result = read(0x22ac93, result + 0x84);
}
} // namespace halo2::native_frame_integer_queries
