#pragma once
// Native TU1.5 AI prop actor iterator initializer (20CFF0).
// Pure systems logic: checks AI globals enabled flag, writes the prop handle
// and initial sentinel (-1) into the caller's iterator struct, and populates
// the first actor handle from either the orphan list (handle == -1) or the
// indexed prop record's first_actor field.
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_prop_actor_iter_init {

inline constexpr std::uint32_t ai_globals_ptr = 0x5020a8u;
inline constexpr std::uint32_t ai_props_array_ptr = 0x52be7cu;
inline constexpr std::uint32_t prop_stride = 0x98u;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;

struct DataArray {
    std::byte pad0[0x44];
    std::uint32_t data;
};
static_assert(offsetof(DataArray, data) == 0x44u);

struct AiGlobals {
    std::byte pad0[0x01];
    std::uint8_t enabled;
    std::byte pad2[0x12];
    std::uint32_t first_orphan_actor;
};
static_assert(offsetof(AiGlobals, enabled) == 0x01u);
static_assert(offsetof(AiGlobals, first_orphan_actor) == 0x14u);

struct PropRecord {
    std::byte pad0[0x68];
    std::uint32_t first_actor;
    std::byte pad6c[0x2c];
};
static_assert(offsetof(PropRecord, first_actor) == 0x68u);
static_assert(sizeof(PropRecord) == prop_stride);

struct PropActorIterator {
    std::uint32_t prop_handle;
    std::uint32_t current_actor;
    std::uint32_t next_actor;
};
static_assert(offsetof(PropActorIterator, prop_handle) == 0x00u);
static_assert(offsetof(PropActorIterator, current_actor) == 0x04u);
static_assert(offsetof(PropActorIterator, next_actor) == 0x08u);

enum class Access : unsigned {
    ai_globals_load,
    ai_enabled_load,
    iter_prop_store,
    iter_cur_store,
    orphan_first_load,
    iter_next_orphan_store,
    props_array_load,
    props_data_load,
    prop_first_actor_load,
    iter_next_prop_store,
    count,
};

template<class Memory, class Frame>
void init_prop_actor_iterator(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t globals = memory.load32(ai_globals_load, ai_globals_ptr);
    frame.save_ebx();
    const std::uint32_t enabled = memory.load8(ai_enabled_load, globals + offsetof(AiGlobals, enabled));
    if (!frame.test_enabled_and_restore_ebx(enabled)) {
        frame.finish_common();
        return;
    }

    const std::uint32_t prop_handle = frame.compare_prop_handle();
    const std::uint32_t iter = frame.iter_ptr();
    memory.store32(iter_prop_store, iter + offsetof(PropActorIterator, prop_handle), prop_handle);
    memory.store32(iter_cur_store, iter + offsetof(PropActorIterator, current_actor), invalid_handle);
    if (frame.is_orphan_handle()) {
        const std::uint32_t first = memory.load32(
            orphan_first_load, globals + offsetof(AiGlobals, first_orphan_actor));
        memory.store32(iter_next_orphan_store, iter + offsetof(PropActorIterator, next_actor), first);
        frame.finish_orphan();
        return;
    }

    const std::uint32_t props_array = memory.load32(props_array_load, ai_props_array_ptr);
    const std::uint32_t props_data = memory.load32(props_data_load, props_array + offsetof(DataArray, data));
    const std::uint32_t prop_off = frame.scale_prop_handle(prop_handle);
    const std::uint32_t first = memory.load32(
        prop_first_actor_load, prop_off + props_data + offsetof(PropRecord, first_actor));
    memory.store32(iter_next_prop_store, iter + offsetof(PropActorIterator, next_actor), first);
    frame.finish_common();
}

} // namespace halo2::native_ai_prop_actor_iter_init
