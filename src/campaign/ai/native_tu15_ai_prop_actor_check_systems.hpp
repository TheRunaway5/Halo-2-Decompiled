#pragma once
// Native TU1.5 AI prop actor list check (20A5D0).
// Pure systems logic: walks the actor linked list anchored at prop+0x68 and
// queries 1E9560 on each actor handle, returning as soon as any actor returns
// nonzero (or when the chain terminates at 0xFFFFFFFF).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_prop_actor_check {

inline constexpr std::uint32_t ai_props_array_ptr = 0x52be7cu;
inline constexpr std::uint32_t ai_actors_array_ptr = 0x5020c8u;
inline constexpr std::uint32_t prop_stride = 0x98u;
inline constexpr std::uint32_t actor_stride = 0x888u;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;

struct DataArray {
    std::byte pad0[0x44];
    std::uint32_t data;
};
static_assert(offsetof(DataArray, data) == 0x44u);

struct PropRecord {
    std::byte pad0[0x68];
    std::uint32_t first_actor;
    std::byte pad6c[0x2c];
};
static_assert(offsetof(PropRecord, first_actor) == 0x68u);
static_assert(sizeof(PropRecord) == prop_stride);

struct ActorRecord {
    std::byte pad0[0x20];
    std::uint32_t next_prop_actor;
    std::byte pad24[0x864];
};
static_assert(offsetof(ActorRecord, next_prop_actor) == 0x20u);
static_assert(sizeof(ActorRecord) == actor_stride);

enum class Access : unsigned {
    props_ptr,
    props_data,
    first_actor_load,
    actors_ptr,
    actors_data,
    next_actor_load,
    count,
};

template<class Memory, class Frame>
void check_prop_actors(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t props_array = memory.load32(props_ptr, ai_props_array_ptr);
    const std::uint32_t props_base = memory.load32(props_data, props_array + offsetof(DataArray, data));
    const std::uint32_t prop_offset = frame.scale_prop_offset();
    std::uint32_t actor_handle = memory.load32(
        first_actor_load, prop_offset + props_base + offsetof(PropRecord, first_actor));
    if (!frame.has_actor(actor_handle)) {
        frame.finish_early();
        return;
    }

    frame.save_edi();
    const std::uint32_t actors_array = memory.load32(actors_ptr, ai_actors_array_ptr);
    frame.save_esi();
    for (;;) {
        const std::uint32_t actors_base = memory.load32(actors_data, actors_array + offsetof(DataArray, data));
        const std::uint32_t actor_ptr = frame.compute_actor_ptr(actor_handle, actors_base);
        frame.query_actor(actor_handle);
        if (frame.actor_matched()) break;
        actor_handle = memory.load32(next_actor_load, actor_ptr + offsetof(ActorRecord, next_prop_actor));
        if (!frame.more_actors(actor_handle)) break;
    }

    frame.finish_loop();
}

} // namespace halo2::native_ai_prop_actor_check
