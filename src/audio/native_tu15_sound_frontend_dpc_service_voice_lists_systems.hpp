#pragma once
// Pure native logic for DirectSound MCPX active and deferred voice list servicing (0x00388978).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_frontend_dpc_service_voice_lists {

inline constexpr std::uint32_t kWaitDspIdleTarget = 0x388915u;
inline constexpr std::uint32_t kRemoveListEntryTarget = 0x383d40u;
inline constexpr std::uint32_t kActiveListCount = 3u;

struct McpxApuLists {
    std::uint8_t pad0[0x84];
    std::uint32_t irql_guard_count;
    std::uint8_t pad1[0x400];
    std::uint32_t active_heads[6];
    std::uint32_t deferred_head;
};
static_assert(offsetof(McpxApuLists, irql_guard_count) == 0x84u);
static_assert(offsetof(McpxApuLists, active_heads) == 0x488u);
static_assert(offsetof(McpxApuLists, deferred_head) == 0x4a0u);

namespace sound_frontend_dpc_service_voice_lists {

enum class Access : unsigned {
    list_rem_init_w,
    list_head_first_r,
    voice_vtbl_r,
    voice_service_fn_r,
    guard_inc1_r,
    guard_inc1_w,
    node_next_r,
    list_head_restart_r,
    guard_dec1_r,
    guard_dec1_w,
    list_rem_dec_r,
    list_rem_dec_w,
    deferred_first_r,
    guard_inc2_r,
    guard_inc2_w,
    guard_dec2_r,
    guard_dec2_w,
    deferred_vtbl_r,
    deferred_service_fn_r,
};

enum class Outcome : unsigned {
    empty_lists,
    serviced_active_only,
    serviced_deferred_only,
    serviced_both,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t ebp = control.prolog_and_wait_idle();
    const std::uint32_t apu = control.apu_ptr();
    std::uint32_t list_head = control.init_active_list_head(apu);
    memory.store32(Access::list_rem_init_w, ebp - 4u, kActiveListCount);

    bool did_active = false;
    bool did_deferred = false;
    for (;;) {
        std::uint32_t node = memory.load32(Access::list_head_first_r, list_head);
        while (!control.equals32(node, list_head)) {
            did_active = true;
            const std::uint32_t voice = control.active_voice_from_node(node);
            const std::uint32_t vtbl = memory.load32(Access::voice_vtbl_r, voice);
            const std::uint32_t fn = memory.load32(Access::voice_service_fn_r, vtbl + 0x18u);
            control.call_active_service(fn);
            const std::uint32_t g1 = memory.load32(Access::guard_inc1_r, apu + std::uint32_t(offsetof(McpxApuLists, irql_guard_count)));
            memory.store32(Access::guard_inc1_w, apu + std::uint32_t(offsetof(McpxApuLists, irql_guard_count)), control.add1(g1));
            const std::uint32_t next = memory.load32(Access::node_next_r, node);
            const bool self_linked = control.compare_and_set_edi(next, node);
            node = next;
            if (self_linked) {
                node = memory.load32(Access::list_head_restart_r, list_head);
            }
            const std::uint32_t g2 = memory.load32(Access::guard_dec1_r, apu + std::uint32_t(offsetof(McpxApuLists, irql_guard_count)));
            memory.store32(Access::guard_dec1_w, apu + std::uint32_t(offsetof(McpxApuLists, irql_guard_count)), control.sub1(g2));
        }
        list_head = control.advance_list_head(list_head);
        const std::uint32_t rem = memory.load32(Access::list_rem_dec_r, ebp - 4u);
        memory.store32(Access::list_rem_dec_w, ebp - 4u, control.dec_rem(rem));
        if (control.last_zero()) break;
    }

    const std::uint32_t deferred_head = control.set_deferred_head(apu);
    for (;;) {
        const std::uint32_t first = memory.load32(Access::deferred_first_r, deferred_head);
        control.push_deferred_node(first);
        const std::uint32_t g3 = memory.load32(Access::guard_inc2_r, apu + std::uint32_t(offsetof(McpxApuLists, irql_guard_count)));
        memory.store32(Access::guard_inc2_w, apu + std::uint32_t(offsetof(McpxApuLists, irql_guard_count)), control.add1(g3));
        const std::uint32_t removed = control.call_remove_entry();
        const std::uint32_t g4 = memory.load32(Access::guard_dec2_r, apu + std::uint32_t(offsetof(McpxApuLists, irql_guard_count)));
        memory.store32(Access::guard_dec2_w, apu + std::uint32_t(offsetof(McpxApuLists, irql_guard_count)), control.sub1(g4));
        if (control.equals32(deferred_head, removed)) break;
        did_deferred = true;
        const std::uint32_t voice = control.deferred_voice_from_node(removed);
        const std::uint32_t vtbl = memory.load32(Access::deferred_vtbl_r, voice);
        const std::uint32_t fn = memory.load32(Access::deferred_service_fn_r, vtbl + 0x18u);
        control.call_deferred_service(fn);
    }

    control.finish();
    if (did_active && did_deferred) return Outcome::serviced_both;
    if (did_active) return Outcome::serviced_active_only;
    if (did_deferred) return Outcome::serviced_deferred_only;
    return Outcome::empty_lists;
}

} // namespace sound_frontend_dpc_service_voice_lists
} // namespace halo2::native_sound_frontend_dpc_service_voice_lists
