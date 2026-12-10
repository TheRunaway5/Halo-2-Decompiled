#pragma once
// Boundary adapter for session lifecycle initializer, 69FF0
// (native_tu15_session_lifecycle_initialize_systems.hpp).
// ABI: void (EAX = owner_ptr, ECX = transport_ptr, ESI = session, [ESP+4] = extra_arg) -> RET 4.
// HALO2_REFERENCE_SESSION_LIFECYCLE_INITIALIZE=1 restores the translated body.
// HALO2_VERIFY_SESSION_LIFECYCLE_INITIALIZE=1 records the native run and replays
// the unmodified translated body against it.
#include "platform/native_tu15_session_lifecycle_initialize_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstddef>
#include <cstdint>
#include <stdexcept>

namespace halo2::native_session_lifecycle_initialize_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_session_lifecycle_initialize;
using Access = logic::session_lifecycle_initialize::Access;
using Outcome = logic::session_lifecycle_initialize::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SESSION_LIFECYCLE_INITIALIZE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SESSION_LIFECYCLE_INITIALIZE"); return v; }
enum Branch : unsigned {
    mode1_or_2_custom_clock,
    mode1_or_2_system_clock,
    mode3_client_drain,
    mode4_host_init,
    mode5_host_init,
    branch_count,
};
static_assert(unsigned(Outcome::mode5_host_init) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Session lifecycle initialize"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x69ff1u, // arg_extra_read
    0x69ff8u, // game_options_read
    0x69ffeu, // owner_ptr_write
    0x6a000u, // network_mode_read
    0x6a005u, // mode_jump_table_read
    0x6a00cu, // mode1_write
    0x6a015u, // mode2_write
    0x6a01eu, // mode3_write
    0x6a027u, // mode4_write
    0x6a030u, // mode5_write
    0x6a037u, // clock_flag_init_read
    0x6a041u, // lifecycle_state_clear
    0x6a044u, // flag_24_clear
    0x6a047u, // flag_25_clear
    0x6a04au, // flag_2f_clear
    0x6a04du, // flag_2c_clear
    0x6a050u, // field_28_clear
    0x6a053u, // flag_2e_clear
    0x6a056u, // transition_count_clear
    0x6a05bu, // custom_clock_init_read
    0x6a067u, // state_change_ms_write
    0x6a06au, // session_mode_branch_read
    0x6a070u, // field_38_clear
    0x6a073u, // accumulated_ms_clear
    0x6a083u, // host_transport_ptr_write
    0x6a08bu, // host_transport_reload1_read
    0x6a08eu, // host_sub_a_self_write
    0x6a096u, // host_sub_a_backlink_clear
    0x6a09cu, // host_sub_a_field8_clear
    0x6a0b1u, // host_sub_a_tail0_clear
    0x6a0b7u, // host_sub_a_tail1_clear
    0x6a0bdu, // host_transport_reload2_read
    0x6a0c6u, // host_sub_b_flag5_clear
    0x6a0c9u, // host_sub_b_session_write
    0x6a0ccu, // host_sub_b_transport_write
    0x6a0cfu, // host_sub_b_extra_write
    0x6a0d4u, // host_service_ptr_write
    0x6a0ddu, // host_sub_b_ready_write
    0x6a0e0u, // host_transport_reload3_read
    0x6a0f4u, // host_sub_c_extra_write
    0x6a0f7u, // host_sub_c_session_write
    0x6a0fau, // host_sub_c_sub_a_write
    0x6a0fdu, // host_sub_c_sub_b_write
    0x6a100u, // host_sub_a_backlink_write
    0x6a103u, // host_sub_c_ready_write
    0x6a110u, // client_flag_1200_clear
    0x6a116u, // client_peer_index_reset
    0x6a11cu, // client_transport_clear
    0x6a122u, // client_field_120c_reset
    0x6a128u, // session_mode_drain_read
    0x6a12fu, // list_count_clear
    0x6a135u, // list_head_clear
    0x6a13bu, // list_tail_clear
    0x6a150u, // scratch_head_clear
    0x6a155u, // lifecycle_state_check_read
    0x6a159u, // flag_0c_clear
    0x6a15cu, // field_14_reset
    0x6a16au, // clock_flag_final_read
    0x6a172u, // custom_clock_final_read
    0x6a179u, // active_start_ms_custom_write
    0x6a185u, // active_start_ms_system_write
};

template<class State, class Route, class DrainChannels, class SetState> struct Adapter : Port<State> {
    Route &route;
    DrainChannels &drain_channels;
    SetState &set_state;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r, DrainChannels &dc, SetState &ss)
        : Port<State>(s, c, t, {}), route(r), drain_channels(dc), set_state(ss) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void save_ebp() { this->push(0x69ff0u, this->gp[ebp]); }
    void save_edi_and_capture_transport() {
        this->push(0x69ff5u, this->gp[edi]);
        this->gp[edi] = this->gp[ecx];
    }
    std::uint32_t current_esp() const { return this->gp[esp]; }
    std::uint32_t session_ptr() const { return this->gp[esi]; }
    std::uint32_t owner_reg() const { return this->gp[eax]; }
    std::uint32_t eax_reg() const { return this->gp[eax]; }
    std::uint32_t ebx_reg() const { return this->gp[ebx]; }
    std::uint32_t ebp_reg() const { return this->gp[ebp]; }
    std::uint32_t edi_reg() const { return this->gp[edi]; }

    std::uint32_t decrement_mode_index() {
        this->gp[edx] = this->flags.increment(this->gp[edx], 4, true);
        return this->gp[edx];
    }

    void unbound_target() {
        this->publish(0x6a005u);
        throw std::runtime_error("Unbound TU1.5 contact dispatch target");
    }

    bool save_ebx_zero_and_compare_clock(std::uint32_t clk_flag) {
        this->push(0x6a03cu, this->gp[ebx]);
        this->gp[ebx] = this->flags.logic(this->gp[ebx] ^ this->gp[ebx], 4);
        this->flags.minus(clk_flag & 0xffu, this->gp[ebx] & 0xffu, 1);
        return !this->flags.zf;
    }

    void call_system_clock_init(std::uint32_t target) {
        this->call_routed(route, 0x6a062u, 0x6a067u, target);
    }

    bool compare_mode_four(std::uint32_t mode, std::uint32_t four) {
        this->flags.minus(mode, four, 4);
        return this->flags.zf;
    }

    bool compare_mode_five(std::uint32_t mode, std::uint32_t five) {
        this->flags.minus(mode, five, 4);
        return this->flags.zf;
    }

    std::uint32_t set_ebx_from_edi() {
        this->gp[ebx] = this->gp[edi];
        return this->gp[ebx];
    }

    void call_transport_init(std::uint32_t target) {
        this->call_routed(route, 0x6a086u, 0x6a08bu, target);
    }

    void clear_ebx() {
        this->gp[ebx] = this->flags.logic(this->gp[ebx] ^ this->gp[ebx], 4);
    }

    void rep_stosd(std::uint32_t site) {
        const std::uint32_t delta = (this->s.other_flags & 1024u) ? 0xfffffffcu : 4u;
        while (this->gp[ecx] != 0u) {
            this->store(site, this->gp[edi], 4, this->gp[eax]);
            this->gp[edi] += delta;
            --this->gp[ecx];
        }
    }

    void zero_transport_bank(std::uint32_t start, std::uint32_t count) {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[edi] = start;
        this->gp[ecx] = count;
        rep_stosd(0x6a0afu);
    }

    std::uint32_t set_edi_sub_b(std::uint32_t addr) {
        this->gp[edi] = addr;
        return addr;
    }

    void call_host_service_init(std::uint32_t target) {
        this->call_routed(route, 0x6a0d6u, 0x6a0dbu, target);
    }

    void set_bl_one() {
        this->gp[ebx] = (this->gp[ebx] & 0xffffff00u) | 1u;
    }

    struct HostSubPtrs {
        std::uint32_t sub_a;
        std::uint32_t sub_b;
        std::uint32_t sub_c;
    };

    HostSubPtrs compute_host_sub_ptrs(std::uint32_t transport, std::uint32_t off_a,
                                      std::uint32_t off_b, std::uint32_t off_c) {
        this->gp[ecx] = transport + off_a;
        this->gp[edx] = transport + off_b;
        this->gp[eax] = this->flags.plus(transport, off_c, 4);
        return {this->gp[ecx], this->gp[edx], this->gp[eax]};
    }

    void clear_ebx_and_set_ebp_neg1() {
        this->gp[ebx] = this->flags.logic(this->gp[ebx] ^ this->gp[ebx], 4);
        this->gp[ebp] = this->flags.logic(this->gp[ebp] | 0xffffffffu, 4);
    }

    void set_ebp_neg1() {
        this->gp[ebp] = this->flags.logic(this->gp[ebp] | 0xffffffffu, 4);
    }

    bool compare_mode_equal(std::uint32_t val, std::uint32_t expected) {
        this->flags.minus(val, expected, 4);
        return this->flags.zf;
    }

    void push_session_for_drain() {
        this->push(0x6a12eu, this->gp[esi]);
    }

    void call_drain_channels() {
        this->call(0x6a141u, 0x6a146u, 0x6c1c0u, drain_channels);
    }

    void prepare_scratch_zero(std::uint32_t start, std::uint32_t count) {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[ecx] = count;
        this->gp[edi] = start;
    }

    void zero_scratch_bank() {
        rep_stosd(0x6a153u);
    }

    void call_set_lifecycle_state(std::uint32_t state_val) {
        this->push(0x6a161u, state_val);
        this->gp[eax] = this->gp[esi];
        this->call(0x6a165u, 0x6a16au, 0x6c830u, set_state);
    }

    bool compare_final_clock_flag(std::uint32_t flag_byte) {
        this->flags.minus(flag_byte & 0xffu, this->gp[ebx] & 0xffu, 1);
        return !this->flags.zf;
    }

    void pop_ebx_edi_before_custom_store() {
        this->gp[ebx] = this->pop(0x6a177u);
        this->gp[edi] = this->pop(0x6a178u);
    }

    void finish_custom_clock_tail() {
        this->gp[ebp] = this->pop(0x6a17cu);
        this->ret(0x6a17du, 4u);
        this->publish(0x6a17du);
    }

    void call_system_clock_final(std::uint32_t target) {
        this->call_routed(route, 0x6a180u, 0x6a185u, target);
    }

    void finish_common() {
        this->gp[ebx] = this->pop(0x6a188u);
        this->gp[edi] = this->pop(0x6a189u);
        this->gp[ebp] = this->pop(0x6a18au);
        this->ret(0x6a18bu, 4u);
        this->publish(0x6a18bu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == arg_extra_read) this->gp[ebp] = value;
        else if (a == game_options_read) this->gp[ecx] = value;
        else if (a == network_mode_read) {
            this->gp[edx] = static_cast<std::uint32_t>(
                static_cast<std::int32_t>(std::bit_cast<std::int8_t>(static_cast<std::uint8_t>(value))));
        } else if (a == clock_flag_init_read) {
            this->gp[eax] = (this->gp[eax] & 0xffffff00u) | (value & 0xffu);
        } else if (a == custom_clock_init_read || a == session_mode_branch_read ||
                   a == host_transport_reload2_read || a == host_transport_reload3_read ||
                   a == custom_clock_final_read) {
            this->gp[eax] = value;
        } else if (a == host_transport_reload1_read) {
            this->gp[edx] = value;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::session_lifecycle_initialize::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class DrainChannels, class SetState>
bool bridge(State &s, Reference reference, Route route, DrainChannels drain_channels, SetState set_state) {
    return run_owner(s, 0x69ff0u, 0x6a18bu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, DrainChannels, SetState>(v, c, t, route, drain_channels, set_state);
        });
}
} // namespace halo2::native_session_lifecycle_initialize_detail
