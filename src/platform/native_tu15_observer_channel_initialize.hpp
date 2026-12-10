#pragma once
// Boundary adapter for observer channel initializer, 88470
// (native_tu15_observer_channel_initialize_systems.hpp).
// ABI: void (EAX = channel, ECX = identity_vec, EDX = endpoint, ESI = session,
//            [ESP+4..12] = peer_index, peer_datum, policy_flags) -> RET 12.
// HALO2_REFERENCE_OBSERVER_CHANNEL_INITIALIZE=1 restores the translated body.
// HALO2_VERIFY_OBSERVER_CHANNEL_INITIALIZE=1 records the native run and replays
// the unmodified translated body against it.
#include "platform/native_tu15_observer_channel_initialize_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_observer_channel_initialize_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_observer_channel_initialize;
using Access = logic::observer_channel_initialize::Access;
using Outcome = logic::observer_channel_initialize::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_OBSERVER_CHANNEL_INITIALIZE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_OBSERVER_CHANNEL_INITIALIZE"); return v; }
enum Branch : unsigned { mode_three, mode_five, other_mode, branch_count };
static_assert(unsigned(Outcome::other_mode) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Observer channel initialize"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x88472u, // arg0_read
    0x88476u, // channel_arg0_write
    0x88478u, // arg1_read
    0x8847cu, // channel_arg1_write
    0x8847fu, // arg2_read
    0x88483u, // channel_arg2_write
    0x88486u, // identity_word0_read
    0x8848bu, // channel_identity0_write
    0x8848du, // identity_word1_read
    0x88490u, // channel_identity1_write
    0x88493u, // identity_word2_read
    0x88496u, // channel_identity2_write
    0x88499u, // endpoint_lo_read
    0x8849eu, // channel_endpoint_lo_write
    0x884a0u, // endpoint_hi_read
    0x884a4u, // channel_endpoint_hi_write
    0x884a8u, // channel_connected_clear
    0x884acu, // channel_session_write
    0x884afu, // session_mode_read
    0x884cfu, // channel_local_mode_write
    0x884d2u, // channel_handle_reset
};

template<class State, class Route> struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void save_ebx_edi() {
        this->push(0x88470u, this->gp[ebx]);
        this->push(0x88471u, this->gp[edi]);
    }

    std::uint32_t channel_ptr() const { return this->gp[eax]; }
    std::uint32_t identity_ptr() const { return this->gp[ecx]; }
    std::uint32_t endpoint_ptr() const { return this->gp[edx]; }
    std::uint32_t session_ptr() const { return this->gp[esi]; }
    std::uint32_t current_esp() const { return this->gp[esp]; }

    std::uint32_t set_identity_dest(std::uint32_t addr) {
        this->gp[edi] = addr;
        return addr;
    }

    std::uint32_t set_endpoint_dest(std::uint32_t addr) {
        this->gp[ecx] = addr;
        return addr;
    }

    bool compare_mode_and_restore_regs(std::uint32_t mode, std::uint32_t expected) {
        this->flags.minus(mode, expected, 4);
        this->gp[edi] = this->pop(0x884b5u);
        this->gp[ebx] = this->pop(0x884b6u);
        return this->flags.zf;
    }

    bool compare_mode_five(std::uint32_t mode, std::uint32_t expected) {
        this->flags.minus(mode, expected, 4);
        return this->flags.zf;
    }

    void clear_mode_flag_reg() {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
    }

    void set_mode_flag_one() {
        this->gp[ecx] = 1u;
    }

    std::uint8_t invert_flag_and_prepare_subchannel(std::uint32_t subchannel_addr) {
        const std::uint8_t cl = static_cast<std::uint8_t>(this->gp[ecx] & 0xffu);
        this->flags.logic(cl & cl, 1);
        const std::uint8_t inverted = this->flags.zf ? 1u : 0u;
        this->gp[ecx] = (this->gp[ecx] & 0xffffff00u) | inverted;
        this->gp[edx] = subchannel_addr;
        return inverted;
    }

    void call_subchannel_init(std::uint32_t target) {
        this->call_routed(route, 0x884d9u, 0x884deu, target);
    }

    void finish() {
        this->ret(0x884deu, 12u);
        this->publish(0x884deu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == arg0_read || a == arg1_read || a == arg2_read || a == endpoint_lo_read) {
            this->gp[edi] = value;
        } else if (a == identity_word0_read || a == identity_word1_read) {
            this->gp[ebx] = value;
        } else if (a == identity_word2_read || a == session_mode_read) {
            this->gp[ecx] = value;
        } else if (a == endpoint_hi_read) {
            this->gp[edx] = (this->gp[edx] & 0xffff0000u) | (value & 0xffffu);
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::observer_channel_initialize::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x88470u, 0x884deu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_observer_channel_initialize_detail
