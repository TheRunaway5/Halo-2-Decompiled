#pragma once
// Native game logic for session channel list drain, 6C1C0.
// Iterates the singly-linked channel list rooted at [session + 0x121C] (next
// link at [node + 0x4048]), invoking vtable[1](node, &arg_slot) and
// vtable[0](node, -1) through the global channel manager at 0x4E5458 and
// decrementing the manager's active count at [manager + 4] for each node,
// then clears the session's list head/tail/count/handle fields at +0x1210..+0x1220.
#include <cstddef>
#include <cstdint>

namespace halo2::native_session_channel_list_drain {

inline constexpr std::uint32_t channel_manager_global = 0x4e5458u;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;

struct SessionChannelListFields {
    std::uint8_t pad_0000[0x1210];
    std::uint32_t field_1210;
    std::uint32_t active_handle;
    std::uint32_t list_count;
    std::uint32_t list_head;
    std::uint32_t list_tail;
};
static_assert(offsetof(SessionChannelListFields, field_1210) == 0x1210u);
static_assert(offsetof(SessionChannelListFields, active_handle) == 0x1214u);
static_assert(offsetof(SessionChannelListFields, list_count) == 0x1218u);
static_assert(offsetof(SessionChannelListFields, list_head) == 0x121cu);
static_assert(offsetof(SessionChannelListFields, list_tail) == 0x1220u);

struct ChannelNode {
    std::uint8_t pad_0000[0x4048];
    std::uint32_t next_node;
};
static_assert(offsetof(ChannelNode, next_node) == 0x4048u);

struct ChannelManager {
    std::uint32_t interface_ptr;
    std::uint32_t active_count;
};
static_assert(offsetof(ChannelManager, interface_ptr) == 0x00u);
static_assert(offsetof(ChannelManager, active_count) == 0x04u);

struct ChannelVtable {
    std::uint32_t release_fn;
    std::uint32_t query_fn;
};
static_assert(offsetof(ChannelVtable, release_fn) == 0x00u);
static_assert(offsetof(ChannelVtable, query_fn) == 0x04u);

namespace session_channel_list_drain {

enum class Access : unsigned {
    arg_session_read,
    list_head_read,
    manager_query_read,
    interface_query_read,
    vtable_query_read,
    next_node_read,
    vtable_query_fn_read,
    stack_arg_reset_write,
    manager_release_read,
    interface_release_read,
    vtable_release_read,
    vtable_release_fn_read,
    manager_count_read,
    manager_count_write,
    list_head_clear,
    list_tail_clear,
    list_count_clear,
    active_handle_reset,
    field_1210_clear,
};

enum class Outcome : unsigned {
    empty_list,
    drained_with_reset,
    drained_without_reset,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    frame.save_ebp();
    const std::uint32_t session = memory.load32(Access::arg_session_read, frame.current_esp() + 8u);
    frame.save_esi();
    std::uint32_t node = memory.load32(Access::list_head_read,
        session + offsetof(SessionChannelListFields, list_head));

    Outcome outcome = Outcome::empty_list;
    if (!frame.clear_eax_and_check_head_null(node)) {
        frame.save_ebx_edi();
        bool saw_reset = false;
        while (true) {
            const std::uint32_t mgr_q = memory.load32(Access::manager_query_read, channel_manager_global);
            const std::uint32_t iface_q = memory.load32(Access::interface_query_read,
                mgr_q + offsetof(ChannelManager, interface_ptr));
            const std::uint32_t vtable_q = memory.load32(Access::vtable_query_read, iface_q);
            (void)memory.load32(Access::next_node_read,
                node + offsetof(ChannelNode, next_node));

            frame.push_query_args(node);
            const std::uint32_t query_fn = memory.load32(Access::vtable_query_fn_read,
                vtable_q + offsetof(ChannelVtable, query_fn));
            frame.call_vtable_query(query_fn);

            if (frame.is_query_result_zero()) {
                saw_reset = true;
                memory.store32(Access::stack_arg_reset_write, frame.current_esp() + 0x14u, invalid_handle);
            }

            const std::uint32_t mgr_r = memory.load32(Access::manager_release_read, channel_manager_global);
            const std::uint32_t iface_r = memory.load32(Access::interface_release_read,
                mgr_r + offsetof(ChannelManager, interface_ptr));
            const std::uint32_t vtable_r = memory.load32(Access::vtable_release_read, iface_r);

            frame.push_release_args(invalid_handle);
            const std::uint32_t release_fn = memory.load32(Access::vtable_release_fn_read,
                vtable_r + offsetof(ChannelVtable, release_fn));
            frame.call_vtable_release(release_fn);

            const std::uint32_t mgr_after = frame.manager_ptr();
            const std::uint32_t count = memory.load32(Access::manager_count_read,
                mgr_after + offsetof(ChannelManager, active_count));
            const auto step = frame.decrement_count_and_test_next(count);
            memory.store32(Access::manager_count_write,
                mgr_after + offsetof(ChannelManager, active_count), step.decremented_count);
            node = frame.advance_to_next_node();
            if (!step.has_next) break;
        }
        frame.restore_ebx_edi_and_clear_eax();
        outcome = saw_reset ? Outcome::drained_with_reset : Outcome::drained_without_reset;
    }

    frame.restore_esi();
    const std::uint32_t session_final = frame.session_ptr();
    const std::uint32_t zero_val = frame.zero_reg();
    memory.store32(Access::list_head_clear, session_final + offsetof(SessionChannelListFields, list_head), zero_val);
    memory.store32(Access::list_tail_clear, session_final + offsetof(SessionChannelListFields, list_tail), zero_val);
    memory.store32(Access::list_count_clear, session_final + offsetof(SessionChannelListFields, list_count), zero_val);
    memory.store32(Access::active_handle_reset, session_final + offsetof(SessionChannelListFields, active_handle), invalid_handle);
    memory.store32(Access::field_1210_clear, session_final + offsetof(SessionChannelListFields, field_1210), zero_val);
    frame.finish();
    return outcome;
}

} // namespace session_channel_list_drain
} // namespace halo2::native_session_channel_list_drain
