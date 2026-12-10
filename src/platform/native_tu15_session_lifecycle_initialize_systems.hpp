#pragma once
// Native game logic for session lifecycle initializer, 69FF0.
// Initializes a network session record (ESI): records owner pointer (EAX),
// maps the network mode byte at game_options->mode through jump table 0x6A190
// to session_mode 1..5, clears flags/counters and seeds the initial timestamp,
// configures host/client transport sub-structures (modes 4/5 via 0x8D1D0 and
// 0x8DE40; modes 1..3 clearing +0x1200..+0x120C and draining channels via 6C1C0
// for mode 3), zeroes the 16-dword scratch bank at +0x40..+0x7C, and transitions
// lifecycle_state to 2 via 6C830 while recording active_start_ms (+0x1C).
#include <cstddef>
#include <cstdint>

namespace halo2::native_session_lifecycle_initialize {

inline constexpr std::uint32_t game_options_ptr_global = 0x4f3218u;
inline constexpr std::uint32_t custom_clock_enabled_global = 0x51d048u;
inline constexpr std::uint32_t custom_clock_ms_global = 0x51d04cu;
inline constexpr std::uint32_t mode_jump_table_base = 0x6a190u;

inline constexpr std::uint32_t system_milliseconds_target = 0x33b590u;
inline constexpr std::uint32_t transport_init_target = 0x8d1d0u;
inline constexpr std::uint32_t host_service_init_target = 0x8de40u;

inline constexpr std::uint32_t case_mode1_target = 0x6a00cu;
inline constexpr std::uint32_t case_mode2_target = 0x6a015u;
inline constexpr std::uint32_t case_mode3_target = 0x6a01eu;
inline constexpr std::uint32_t case_mode4_target = 0x6a027u;
inline constexpr std::uint32_t case_mode5_target = 0x6a030u;

inline constexpr std::uint32_t session_mode_client = 3u;
inline constexpr std::uint32_t session_mode_host_four = 4u;
inline constexpr std::uint32_t session_mode_host_five = 5u;
inline constexpr std::uint32_t initial_lifecycle_state = 2u;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;
inline constexpr std::uint32_t zero_bank_count = 0x0fu;

struct GameOptionsHeader {
    std::uint8_t pad_00[0x0c];
    std::int8_t network_mode;
};
static_assert(offsetof(GameOptionsHeader, network_mode) == 0x0cu);

struct TransportBlock {
    std::uint32_t service_ptr;
    std::uint8_t pad_0004[0x2044];
    std::uint32_t sub_a_self;
    std::uint32_t sub_a_backlink;
    std::uint32_t sub_a_field8;
    std::uint32_t sub_a_zero_bank[15];
    std::uint32_t sub_a_tail0;
    std::uint32_t sub_a_tail1;
    std::uint32_t sub_b_head;
    std::uint8_t sub_b_ready;
    std::uint8_t sub_b_flag5;
    std::uint16_t sub_b_pad6;
    std::uint32_t sub_b_session;
    std::uint32_t sub_b_transport;
    std::uint32_t sub_b_extra;
    std::uint8_t pad_20ac[0x9000];
    std::uint32_t sub_c_head;
    std::uint8_t sub_c_ready;
    std::uint8_t sub_c_pad5[3];
    std::uint32_t sub_c_session;
    std::uint32_t sub_c_sub_a;
    std::uint32_t sub_c_extra;
    std::uint32_t sub_c_sub_b;
};
static_assert(offsetof(TransportBlock, sub_a_self) == 0x2048u);
static_assert(offsetof(TransportBlock, sub_a_backlink) == 0x204cu);
static_assert(offsetof(TransportBlock, sub_a_field8) == 0x2050u);
static_assert(offsetof(TransportBlock, sub_a_zero_bank) == 0x2054u);
static_assert(offsetof(TransportBlock, sub_a_tail0) == 0x2090u);
static_assert(offsetof(TransportBlock, sub_a_tail1) == 0x2094u);
static_assert(offsetof(TransportBlock, sub_b_head) == 0x2098u);
static_assert(offsetof(TransportBlock, sub_b_ready) == 0x209cu);
static_assert(offsetof(TransportBlock, sub_b_flag5) == 0x209du);
static_assert(offsetof(TransportBlock, sub_b_session) == 0x20a0u);
static_assert(offsetof(TransportBlock, sub_b_transport) == 0x20a4u);
static_assert(offsetof(TransportBlock, sub_b_extra) == 0x20a8u);
static_assert(offsetof(TransportBlock, sub_c_head) == 0xb0acu);
static_assert(offsetof(TransportBlock, sub_c_ready) == 0xb0b0u);
static_assert(offsetof(TransportBlock, sub_c_session) == 0xb0b4u);
static_assert(offsetof(TransportBlock, sub_c_sub_a) == 0xb0b8u);
static_assert(offsetof(TransportBlock, sub_c_extra) == 0xb0bcu);
static_assert(offsetof(TransportBlock, sub_c_sub_b) == 0xb0c0u);

struct SessionRecord {
    std::uint32_t owner_ptr;
    std::uint32_t transport_ptr;
    std::uint32_t session_mode;
    std::uint8_t flag_0c;
    std::uint8_t pad_0d[3];
    std::uint32_t pad_10;
    std::uint32_t field_14;
    std::uint32_t lifecycle_state;
    std::uint32_t active_start_ms;
    std::uint32_t pad_20;
    std::uint8_t flag_24;
    std::uint8_t flag_25;
    std::uint16_t pad_26;
    std::uint32_t field_28;
    std::uint8_t flag_2c;
    std::uint8_t pad_2d;
    std::uint8_t flag_2e;
    std::uint8_t flag_2f;
    std::uint32_t transition_count;
    std::uint32_t state_change_ms;
    std::uint32_t field_38;
    std::uint32_t accumulated_active_ms;
    std::uint32_t scratch_head;
    std::uint32_t scratch_bank[15];
    std::uint8_t pad_80[0x1180];
    std::uint8_t client_flag_1200;
    std::uint8_t pad_1201[3];
    std::uint32_t transport_peer_index;
    std::uint32_t client_transport_ptr;
    std::uint32_t field_120c;
    std::uint32_t field_1210;
    std::uint32_t active_handle;
    std::uint32_t list_count;
    std::uint32_t list_head;
    std::uint32_t list_tail;
};
static_assert(offsetof(SessionRecord, owner_ptr) == 0x00u);
static_assert(offsetof(SessionRecord, transport_ptr) == 0x04u);
static_assert(offsetof(SessionRecord, session_mode) == 0x08u);
static_assert(offsetof(SessionRecord, flag_0c) == 0x0cu);
static_assert(offsetof(SessionRecord, field_14) == 0x14u);
static_assert(offsetof(SessionRecord, lifecycle_state) == 0x18u);
static_assert(offsetof(SessionRecord, active_start_ms) == 0x1cu);
static_assert(offsetof(SessionRecord, flag_24) == 0x24u);
static_assert(offsetof(SessionRecord, flag_25) == 0x25u);
static_assert(offsetof(SessionRecord, field_28) == 0x28u);
static_assert(offsetof(SessionRecord, flag_2c) == 0x2cu);
static_assert(offsetof(SessionRecord, flag_2e) == 0x2eu);
static_assert(offsetof(SessionRecord, flag_2f) == 0x2fu);
static_assert(offsetof(SessionRecord, transition_count) == 0x30u);
static_assert(offsetof(SessionRecord, state_change_ms) == 0x34u);
static_assert(offsetof(SessionRecord, field_38) == 0x38u);
static_assert(offsetof(SessionRecord, accumulated_active_ms) == 0x3cu);
static_assert(offsetof(SessionRecord, scratch_head) == 0x40u);
static_assert(offsetof(SessionRecord, scratch_bank) == 0x44u);
static_assert(offsetof(SessionRecord, client_flag_1200) == 0x1200u);
static_assert(offsetof(SessionRecord, transport_peer_index) == 0x1204u);
static_assert(offsetof(SessionRecord, client_transport_ptr) == 0x1208u);
static_assert(offsetof(SessionRecord, field_120c) == 0x120cu);
static_assert(offsetof(SessionRecord, list_count) == 0x1218u);
static_assert(offsetof(SessionRecord, list_head) == 0x121cu);
static_assert(offsetof(SessionRecord, list_tail) == 0x1220u);

namespace session_lifecycle_initialize {

enum class Access : unsigned {
    arg_extra_read,
    game_options_read,
    owner_ptr_write,
    network_mode_read,
    mode_jump_table_read,
    mode1_write,
    mode2_write,
    mode3_write,
    mode4_write,
    mode5_write,
    clock_flag_init_read,
    lifecycle_state_clear,
    flag_24_clear,
    flag_25_clear,
    flag_2f_clear,
    flag_2c_clear,
    field_28_clear,
    flag_2e_clear,
    transition_count_clear,
    custom_clock_init_read,
    state_change_ms_write,
    session_mode_branch_read,
    field_38_clear,
    accumulated_ms_clear,
    host_transport_ptr_write,
    host_transport_reload1_read,
    host_sub_a_self_write,
    host_sub_a_backlink_clear,
    host_sub_a_field8_clear,
    host_sub_a_tail0_clear,
    host_sub_a_tail1_clear,
    host_transport_reload2_read,
    host_sub_b_flag5_clear,
    host_sub_b_session_write,
    host_sub_b_transport_write,
    host_sub_b_extra_write,
    host_service_ptr_write,
    host_sub_b_ready_write,
    host_transport_reload3_read,
    host_sub_c_extra_write,
    host_sub_c_session_write,
    host_sub_c_sub_a_write,
    host_sub_c_sub_b_write,
    host_sub_a_backlink_write,
    host_sub_c_ready_write,
    client_flag_1200_clear,
    client_peer_index_reset,
    client_transport_clear,
    client_field_120c_reset,
    session_mode_drain_read,
    list_count_clear,
    list_head_clear,
    list_tail_clear,
    scratch_head_clear,
    lifecycle_state_check_read,
    flag_0c_clear,
    field_14_reset,
    clock_flag_final_read,
    custom_clock_final_read,
    active_start_ms_custom_write,
    active_start_ms_system_write,
};

enum class Outcome : unsigned {
    mode1_or_2_custom_clock,
    mode1_or_2_system_clock,
    mode3_client_drain,
    mode4_host_init,
    mode5_host_init,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    frame.save_ebp();
    (void)memory.load32(Access::arg_extra_read, frame.current_esp() + 8u);
    frame.save_edi_and_capture_transport();

    const std::uint32_t game_options = memory.load32(Access::game_options_read, game_options_ptr_global);
    const std::uint32_t session = frame.session_ptr();
    memory.store32(Access::owner_ptr_write, session + offsetof(SessionRecord, owner_ptr), frame.owner_reg());

    (void)memory.load8(Access::network_mode_read, game_options + offsetof(GameOptionsHeader, network_mode));
    const std::uint32_t table_index = frame.decrement_mode_index();
    const std::uint32_t target = memory.load32(Access::mode_jump_table_read, mode_jump_table_base + table_index * 4u);

    std::uint32_t selected_mode = 0u;
    switch (target) {
    case case_mode1_target:
        memory.store32(Access::mode1_write, session + offsetof(SessionRecord, session_mode), 1u);
        selected_mode = 1u;
        break;
    case case_mode2_target:
        memory.store32(Access::mode2_write, session + offsetof(SessionRecord, session_mode), 2u);
        selected_mode = 2u;
        break;
    case case_mode3_target:
        memory.store32(Access::mode3_write, session + offsetof(SessionRecord, session_mode), 3u);
        selected_mode = 3u;
        break;
    case case_mode4_target:
        memory.store32(Access::mode4_write, session + offsetof(SessionRecord, session_mode), 4u);
        selected_mode = 4u;
        break;
    case case_mode5_target:
        memory.store32(Access::mode5_write, session + offsetof(SessionRecord, session_mode), 5u);
        selected_mode = 5u;
        break;
    default:
        frame.unbound_target();
        return Outcome::mode1_or_2_custom_clock;
    }

    const std::uint32_t init_clk_flag = memory.load8(Access::clock_flag_init_read, custom_clock_enabled_global);
    const bool init_use_custom = frame.save_ebx_zero_and_compare_clock(init_clk_flag);

    memory.store32(Access::lifecycle_state_clear, session + offsetof(SessionRecord, lifecycle_state), 0u);
    memory.store8(Access::flag_24_clear, session + offsetof(SessionRecord, flag_24), 0u);
    memory.store8(Access::flag_25_clear, session + offsetof(SessionRecord, flag_25), 0u);
    memory.store8(Access::flag_2f_clear, session + offsetof(SessionRecord, flag_2f), 0u);
    memory.store8(Access::flag_2c_clear, session + offsetof(SessionRecord, flag_2c), 0u);
    memory.store32(Access::field_28_clear, session + offsetof(SessionRecord, field_28), 0u);
    memory.store8(Access::flag_2e_clear, session + offsetof(SessionRecord, flag_2e), 0u);
    memory.store32(Access::transition_count_clear, session + offsetof(SessionRecord, transition_count), 0u);

    if (init_use_custom) {
        (void)memory.load32(Access::custom_clock_init_read, custom_clock_ms_global);
    } else {
        frame.call_system_clock_init(system_milliseconds_target);
    }

    const std::uint32_t session_after_clk = frame.session_ptr();
    memory.store32(Access::state_change_ms_write,
        session_after_clk + offsetof(SessionRecord, state_change_ms), frame.eax_reg());

    const std::uint32_t mode_now = memory.load32(Access::session_mode_branch_read,
        session_after_clk + offsetof(SessionRecord, session_mode));
    const bool is_mode4 = frame.compare_mode_four(mode_now, session_mode_host_four);
    memory.store32(Access::field_38_clear, session_after_clk + offsetof(SessionRecord, field_38), 0u);
    memory.store32(Access::accumulated_ms_clear, session_after_clk + offsetof(SessionRecord, accumulated_active_ms), 0u);

    const bool is_host = is_mode4 || frame.compare_mode_five(mode_now, session_mode_host_five);
    if (is_host) {
        const std::uint32_t transport_in = frame.set_ebx_from_edi();
        memory.store32(Access::host_transport_ptr_write,
            session_after_clk + offsetof(SessionRecord, transport_ptr), transport_in);
        frame.call_transport_init(transport_init_target);

        const std::uint32_t session_h1 = frame.session_ptr();
        const std::uint32_t transport1 = memory.load32(Access::host_transport_reload1_read,
            session_h1 + offsetof(SessionRecord, transport_ptr));
        memory.store32(Access::host_sub_a_self_write,
            transport1 + offsetof(TransportBlock, sub_a_self), transport1);
        frame.clear_ebx();
        memory.store32(Access::host_sub_a_backlink_clear,
            transport1 + offsetof(TransportBlock, sub_a_backlink), 0u);
        memory.store32(Access::host_sub_a_field8_clear,
            transport1 + offsetof(TransportBlock, sub_a_field8), 0u);
        frame.zero_transport_bank(transport1 + offsetof(TransportBlock, sub_a_zero_bank), zero_bank_count);
        memory.store32(Access::host_sub_a_tail0_clear,
            transport1 + offsetof(TransportBlock, sub_a_tail0), 0u);
        memory.store32(Access::host_sub_a_tail1_clear,
            transport1 + offsetof(TransportBlock, sub_a_tail1), 0u);

        const std::uint32_t transport2 = memory.load32(Access::host_transport_reload2_read,
            session_h1 + offsetof(SessionRecord, transport_ptr));
        const std::uint32_t sub_b = frame.set_edi_sub_b(transport2 + offsetof(TransportBlock, sub_b_head));
        memory.store8(Access::host_sub_b_flag5_clear, sub_b + 0x05u, 0u);
        memory.store32(Access::host_sub_b_session_write, sub_b + 0x08u, session_h1);
        memory.store32(Access::host_sub_b_transport_write, sub_b + 0x0cu, transport2);
        memory.store32(Access::host_sub_b_extra_write, sub_b + 0x10u, frame.ebp_reg());
        frame.set_ebx_from_edi();
        memory.store32(Access::host_service_ptr_write,
            transport2 + offsetof(TransportBlock, service_ptr), sub_b);
        frame.call_host_service_init(host_service_init_target);

        const std::uint32_t sub_b_after = frame.edi_reg();
        frame.set_bl_one();
        memory.store8(Access::host_sub_b_ready_write, sub_b_after + 0x04u, 1u);

        const std::uint32_t session_h2 = frame.session_ptr();
        const std::uint32_t transport3 = memory.load32(Access::host_transport_reload3_read,
            session_h2 + offsetof(SessionRecord, transport_ptr));
        const auto sub_ptrs = frame.compute_host_sub_ptrs(transport3,
            offsetof(TransportBlock, sub_a_self),
            offsetof(TransportBlock, sub_b_head),
            offsetof(TransportBlock, sub_c_head));
        memory.store32(Access::host_sub_c_extra_write, sub_ptrs.sub_c + 0x10u, frame.ebp_reg());
        memory.store32(Access::host_sub_c_session_write, sub_ptrs.sub_c + 0x08u, session_h2);
        memory.store32(Access::host_sub_c_sub_a_write, sub_ptrs.sub_c + 0x0cu, sub_ptrs.sub_a);
        memory.store32(Access::host_sub_c_sub_b_write, sub_ptrs.sub_c + 0x14u, sub_ptrs.sub_b);
        memory.store32(Access::host_sub_a_backlink_write, sub_ptrs.sub_a + 0x04u, sub_ptrs.sub_c);
        memory.store8(Access::host_sub_c_ready_write, sub_ptrs.sub_c + 0x04u, 1u);
        frame.clear_ebx_and_set_ebp_neg1();
    } else {
        frame.set_ebp_neg1();
        memory.store8(Access::client_flag_1200_clear,
            session_after_clk + offsetof(SessionRecord, client_flag_1200), 0u);
        memory.store32(Access::client_peer_index_reset,
            session_after_clk + offsetof(SessionRecord, transport_peer_index), invalid_handle);
        memory.store32(Access::client_transport_clear,
            session_after_clk + offsetof(SessionRecord, client_transport_ptr), 0u);
        memory.store32(Access::client_field_120c_reset,
            session_after_clk + offsetof(SessionRecord, field_120c), invalid_handle);
    }

    const std::uint32_t session_drain = frame.session_ptr();
    const std::uint32_t mode_drain = memory.load32(Access::session_mode_drain_read,
        session_drain + offsetof(SessionRecord, session_mode));
    if (frame.compare_mode_equal(mode_drain, session_mode_client)) {
        frame.push_session_for_drain();
        memory.store32(Access::list_count_clear, session_drain + offsetof(SessionRecord, list_count), 0u);
        memory.store32(Access::list_head_clear, session_drain + offsetof(SessionRecord, list_head), 0u);
        memory.store32(Access::list_tail_clear, session_drain + offsetof(SessionRecord, list_tail), 0u);
        frame.call_drain_channels();
    }

    const std::uint32_t session_scratch = frame.session_ptr();
    frame.prepare_scratch_zero(session_scratch + offsetof(SessionRecord, scratch_bank), zero_bank_count);
    memory.store32(Access::scratch_head_clear,
        session_scratch + offsetof(SessionRecord, scratch_head), frame.ebx_reg());
    frame.zero_scratch_bank();

    const std::uint32_t cur_state = memory.load32(Access::lifecycle_state_check_read,
        session_scratch + offsetof(SessionRecord, lifecycle_state));
    const bool already_state2 = frame.compare_mode_equal(cur_state, initial_lifecycle_state);
    memory.store8(Access::flag_0c_clear, session_scratch + offsetof(SessionRecord, flag_0c), static_cast<std::uint8_t>(frame.ebx_reg() & 0xffu));
    memory.store32(Access::field_14_reset, session_scratch + offsetof(SessionRecord, field_14), frame.ebp_reg());

    if (!already_state2) {
        frame.call_set_lifecycle_state(initial_lifecycle_state);
        const std::uint32_t final_clk_flag = memory.load8(Access::clock_flag_final_read, custom_clock_enabled_global);
        if (frame.compare_final_clock_flag(final_clk_flag)) {
            const std::uint32_t now = memory.load32(Access::custom_clock_final_read, custom_clock_ms_global);
            frame.pop_ebx_edi_before_custom_store();
            memory.store32(Access::active_start_ms_custom_write,
                frame.session_ptr() + offsetof(SessionRecord, active_start_ms), now);
            frame.finish_custom_clock_tail();
        } else {
            frame.call_system_clock_final(system_milliseconds_target);
            memory.store32(Access::active_start_ms_system_write,
                frame.session_ptr() + offsetof(SessionRecord, active_start_ms), frame.eax_reg());
            frame.finish_common();
        }
    } else {
        frame.finish_common();
    }

    if (selected_mode == 3u) return Outcome::mode3_client_drain;
    if (selected_mode == 4u) return Outcome::mode4_host_init;
    if (selected_mode == 5u) return Outcome::mode5_host_init;
    return init_use_custom ? Outcome::mode1_or_2_custom_clock : Outcome::mode1_or_2_system_clock;
}

} // namespace session_lifecycle_initialize
} // namespace halo2::native_session_lifecycle_initialize
