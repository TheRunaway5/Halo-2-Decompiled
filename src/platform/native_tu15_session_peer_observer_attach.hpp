#pragma once
// Boundary adapter for session peer observer attach, 6A8E0
// (native_tu15_session_peer_observer_attach_systems.hpp).
// ABI: void ([ESP+4] = session_table_base, [ESP+8] = peer_datum) -> RET 8.
// HALO2_REFERENCE_SESSION_PEER_OBSERVER_ATTACH=1 restores the translated body.
// HALO2_VERIFY_SESSION_PEER_OBSERVER_ATTACH=1 records the native run and replays
// the unmodified translated body against it.
#include "platform/native_tu15_session_peer_observer_attach_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstddef>
#include <cstdint>
#include <stdexcept>

namespace halo2::native_session_peer_observer_attach_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_session_peer_observer_attach;
using Access = logic::session_peer_observer_attach::Access;
using Outcome = logic::session_peer_observer_attach::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SESSION_PEER_OBSERVER_ATTACH"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SESSION_PEER_OBSERVER_ATTACH"); return v; }
enum Branch : unsigned {
    case_zero_no_reset,
    case_zero_with_reset,
    case_mask3_no_reset,
    case_mask3_with_reset,
    case_one_or_five_no_reset,
    case_one_or_five_with_reset,
    case_mask4_no_reset,
    case_mask4_with_reset,
    branch_count,
};
static_assert(unsigned(Outcome::case_mask4_with_reset) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Session peer observer attach"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x6a8e0u, // players_globals_read
    0x6a8e5u, // game_options_read
    0x6a8ebu, // network_mode_read
    0x6a8f0u, // arg_peer_datum_read
    0x6a8f6u, // peer_array_base_read
    0x6a90au, // peer_local_user_read
    0x6a916u, // mode_jump_table_read
    0x6a959u, // arg_peer_datum_for_call_read
    0x6a95du, // arg_session_table_read
};

template<class State, class ResetCameraSlot, class InitChannel> struct Adapter : Port<State> {
    ResetCameraSlot &reset_camera_slot;
    InitChannel &init_channel;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, ResetCameraSlot &rc, InitChannel &ic)
        : Port<State>(s, c, t, {}), reset_camera_slot(rc), init_channel(ic) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void save_ebx() { this->push(0x6a8efu, this->gp[ebx]); }
    void save_ebp_esi() {
        this->push(0x6a8f4u, this->gp[ebp]);
        this->push(0x6a8f5u, this->gp[esi]);
    }
    std::uint32_t current_esp() const { return this->gp[esp]; }

    std::uint32_t compute_peer_entry(std::uint32_t datum, std::uint32_t array_base,
                                     std::uint32_t mask, std::uint32_t stride) {
        this->gp[ebx] = this->flags.logic(datum & mask, 4);
        this->push(0x6a8ffu, this->gp[edi]);
        this->gp[edi] = this->gp[ebx];
        this->gp[edi] = this->flags.product(this->gp[edi], stride);
        this->gp[edi] = this->flags.plus(this->gp[edi], array_base, 4);
        return this->gp[edi];
    }

    std::uint32_t check_local_user_and_decrement_mode(std::uint32_t user_word, std::uint32_t invalid_word) {
        this->flags.minus(user_word & 0xffffu, invalid_word, 2);
        const std::uint8_t valid = this->flags.zf ? 0u : 1u;
        this->gp[eax] = (this->gp[eax] & 0xffffff00u) | valid;
        this->gp[edx] = this->flags.increment(this->gp[edx], 4, true);
        return this->gp[edx];
    }

    void select_policy_zero() {
        this->gp[ebp] = this->flags.logic(this->gp[ebp] ^ this->gp[ebp], 4);
    }

    void select_policy_mask3() {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        const std::uint8_t al = static_cast<std::uint8_t>(this->gp[eax] & 0xffu);
        this->flags.logic(al & al, 1);
        this->gp[ecx] = (this->gp[ecx] & 0xffffff00u) | (this->flags.zf ? 0u : 1u);
        this->gp[ecx] = this->flags.increment(this->gp[ecx], 4, true);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] & 3u, 4);
        this->gp[ebp] = this->gp[ecx];
    }

    void select_policy_one_or_five() {
        this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4);
        const std::uint8_t al = static_cast<std::uint8_t>(this->gp[eax] & 0xffu);
        this->flags.logic(al & al, 1);
        this->gp[edx] = (this->gp[edx] & 0xffffff00u) | (this->flags.zf ? 1u : 0u);
        this->gp[edx] = 1u + this->gp[edx] * 4u;
        this->gp[ebp] = this->gp[edx];
    }

    void select_policy_mask4() {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        const std::uint8_t al = static_cast<std::uint8_t>(this->gp[eax] & 0xffu);
        this->flags.logic(al & al, 1);
        this->gp[ecx] = (this->gp[ecx] & 0xffffff00u) | (this->flags.zf ? 0u : 1u);
        this->gp[ecx] = this->flags.increment(this->gp[ecx], 4, true);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] & 4u, 4);
        this->gp[ebp] = this->gp[ecx];
    }

    void unbound_target() {
        this->publish(0x6a916u);
        throw std::runtime_error("Unbound TU1.5 contact dispatch target");
    }

    bool test_has_local_user() {
        const std::uint8_t al = static_cast<std::uint8_t>(this->gp[eax] & 0xffu);
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }

    void sign_extend_local_user_and_reset_camera() {
        const std::uint16_t si = static_cast<std::uint16_t>(this->gp[esi] & 0xffffu);
        this->gp[eax] = static_cast<std::uint32_t>(static_cast<std::int32_t>(std::bit_cast<std::int16_t>(si)));
        this->call(0x6a954u, 0x6a959u, 0x158240u, reset_camera_slot);
    }

    void call_init_observer_channel(std::uint32_t datum, std::uint32_t session_table,
                                    std::uint32_t channel_stride,
                                    std::uint32_t endpoint_offset,
                                    std::uint32_t identity_offset,
                                    std::uint32_t table_base_offset) {
        this->push(0x6a961u, this->gp[ebp]);
        this->push(0x6a962u, datum);
        this->push(0x6a963u, this->gp[ebx]);
        this->gp[ebx] = this->flags.product(this->gp[ebx], channel_stride);
        this->gp[edx] = this->gp[edi] + endpoint_offset;
        this->gp[ecx] = this->gp[edi] + identity_offset;
        this->gp[eax] = table_base_offset + this->gp[ebx] + session_table;
        this->call(0x6a977u, 0x6a97cu, 0x88470u, init_channel);
    }

    void finish() {
        this->gp[edi] = this->pop(0x6a97cu);
        this->gp[esi] = this->pop(0x6a97du);
        this->gp[ebp] = this->pop(0x6a97eu);
        this->gp[ebx] = this->pop(0x6a97fu);
        this->ret(0x6a980u, 8u);
        this->publish(0x6a980u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == players_globals_read || a == arg_peer_datum_for_call_read) this->gp[eax] = value;
        else if (a == game_options_read) this->gp[ecx] = value;
        else if (a == network_mode_read) {
            this->gp[edx] = static_cast<std::uint32_t>(
                static_cast<std::int32_t>(std::bit_cast<std::int8_t>(static_cast<std::uint8_t>(value))));
        } else if (a == arg_peer_datum_read) this->gp[ebx] = value;
        else if (a == peer_array_base_read || a == arg_session_table_read) this->gp[esi] = value;
        else if (a == peer_local_user_read) this->gp[esi] = (this->gp[esi] & 0xffff0000u) | (value & 0xffffu);
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::session_peer_observer_attach::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class ResetCameraSlot, class InitChannel>
bool bridge(State &s, Reference reference, ResetCameraSlot reset_camera_slot, InitChannel init_channel) {
    return run_owner(s, 0x6a8e0u, 0x6a980u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, ResetCameraSlot, InitChannel>(v, c, t, reset_camera_slot, init_channel);
        });
}
} // namespace halo2::native_session_peer_observer_attach_detail
