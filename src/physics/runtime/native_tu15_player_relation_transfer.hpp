#pragma once
#include "halo2/physics_contact_runtime.hpp"
#include <cstdint>
#include <cstdlib>

namespace halo2::native_player_relation_transfer {
using Word=std::uint32_t;
using Services=SourcePhysicsContactRuntimeServices;

// The map unit dispatches BCFE0 through the World. The LiveSupport-local
// version of 1902E0 already calls its own child and never uses this provider.
struct Query {
    Word object,ancestor;
    Word slot,stack,site;
};
struct Result {
    bool admitted{},within{};
    Word visited{},headers{};
};
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    Result (*run)(const void *,const SourcePhysicsContactMemory &,const Services &,Word *,Query) noexcept;
};
inline bool reference() {
    static const bool value=[] {
        const auto *p=std::getenv("HALO2_REFERENCE_PLAYER_ANCESTRY_TRANSFER");
        return p && *p;
    }();
    return value;
}
template<class State> Result attempt(const State &state,Word *cursor,Query request) {
    const auto *provider=Provider::current;
    if(!provider || !cursor || reference() || state.observe || state.active_mmx ||
       state.image!=SourcePhysicsContactImage::TitleUpdate15 || state.fp.count>8)return {};
    const auto *live=state.live_instruction_cursor();
    if(!live || cursor!=live->position || !State::has_literal_service_sites(*live) ||
       (live->first_trace && *live->first_trace) || (live->second_trace && *live->second_trace))return {};
    return provider->run(provider->context,state.memory,state.services,cursor,request);
}
} // namespace halo2::native_player_relation_transfer
