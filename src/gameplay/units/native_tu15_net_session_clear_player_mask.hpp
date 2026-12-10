#pragma once
// Boundary adapter for network session player bitmask clearing, 6A9A0
// (native_tu15_net_session_clear_player_mask_systems.hpp).
// ABI: EAX = player_handle, ECX = session_state* -> clears player slot and peer bitmasks, RET 0.
// HALO2_REFERENCE_NET_SESSION_CLEAR_PLAYER_MASK=1 restores the translated body.
// HALO2_VERIFY_NET_SESSION_CLEAR_PLAYER_MASK=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/units/native_tu15_net_session_clear_player_mask_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_net_session_clear_player_mask_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_net_session_clear_player_mask;
using Access = logic::net_session_clear_player_mask::Access;
using Outcome = logic::net_session_clear_player_mask::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_NET_SESSION_CLEAR_PLAYER_MASK"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_NET_SESSION_CLEAR_PLAYER_MASK"); return v; }
enum Branch : unsigned {
    no_peers,
    peers_all_skipped,
    cleared_peer_masks,
    branch_count,
};
static_assert(unsigned(Outcome::cleared_peer_masks) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Net session clear player mask"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x6a9bfu, 0x6a9c2u, 0x6a9d2u, 0x6a9d4u, 0x6a9d7u,
    0x6a9dau, 0x6a9f0u, 0x6a9f4u, 0x6a9f9u, 0x6aa09u, 0x6aa10u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::peer_mask_write) + 1u);

template<class State, class NextPeerChild> struct Adapter : Port<State> {
    NextPeerChild &next_peer_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, NextPeerChild &np)
        : Port<State>(s, c, t, {}), next_peer_child(np) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_val() const { return this->gp[esp]; }

    std::uint32_t prologue_and_locate_slot(std::uint32_t frame, std::uint32_t mask,
                                           std::uint32_t stride, std::uint32_t slots_off) {
        this->gp[esp] = this->flags.minus(this->gp[esp], frame, 4);
        this->push(0x6a9a3u, this->gp[ebx]);
        this->push(0x6a9a4u, this->gp[ebp]);
        this->gp[eax] = this->flags.logic(this->gp[eax] & mask, 4);
        this->gp[ebp] = this->gp[eax];
        this->gp[eax] = this->flags.product(this->gp[eax], stride);
        this->push(0x6a9b2u, this->gp[esi]);
        this->push(0x6a9b3u, this->gp[edi]);
        this->gp[edi] = this->gp[ecx];
        this->gp[eax] = slots_off + this->gp[eax] + this->gp[edi];
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        return this->gp[eax];
    }
    void prepare_first_peer_iter(std::uint32_t inv, std::uint32_t peer_off, std::uint32_t iter_off) {
        this->gp[ebx] = this->flags.logic(this->gp[ebx] | inv, 4);
        this->gp[ecx] = this->gp[esp] + peer_off;
        this->push(0x6a9cdu, this->gp[ecx]);
        this->gp[esi] = this->gp[esp] + iter_off;
    }
    bool next_peer_initial(std::uint32_t target) {
        this->call(0x6a9e2u, 0x6a9e7u, target, next_peer_child);
        const std::uint8_t al = std::uint8_t(this->gp[eax] & 0xffu);
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }
    bool is_invalid_handle(std::uint32_t conn) {
        this->flags.minus(conn, this->gp[ebx], 4);
        return this->flags.zf;
    }
    bool is_nonzero8(std::uint8_t v) {
        this->flags.logic(v & v, 1);
        return !this->flags.zf;
    }
    std::uint32_t compute_player_bit() {
        this->gp[ecx] = this->gp[ebp];
        this->gp[edx] = 1u;
        this->gp[edx] = this->flags.shift(this->gp[edx], this->gp[ecx] & 0xffu, 4);
        return this->gp[edx];
    }
    std::uint32_t clear_mask_bit(std::uint32_t cur_mask, std::uint32_t bit) {
        this->gp[edx] = ~bit;
        this->gp[ecx] = this->flags.logic(cur_mask & this->gp[edx], 4);
        return this->gp[ecx];
    }
    bool next_peer_loop(std::uint32_t peer_off, std::uint32_t iter_off, std::uint32_t target) {
        this->gp[eax] = this->gp[esp] + peer_off;
        this->push(0x6aa17u, this->gp[eax]);
        this->gp[esi] = this->gp[esp] + iter_off;
        this->call(0x6aa1cu, 0x6aa21u, target, next_peer_child);
        const std::uint8_t al = std::uint8_t(this->gp[eax] & 0xffu);
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }
    void finish(std::uint32_t frame) {
        this->gp[edi] = this->pop(0x6aa25u);
        this->gp[esi] = this->pop(0x6aa26u);
        this->gp[ebp] = this->pop(0x6aa27u);
        this->gp[ebx] = this->pop(0x6aa28u);
        this->gp[esp] = this->flags.plus(this->gp[esp], frame, 4);
        this->ret(0x6aa2cu, 0u);
        this->publish(0x6aa2cu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case peer_ptr_read: this->gp[eax] = v; break;
        case peer_active_read: this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (v & 0xffu); break;
        case peer_mask_read: this->gp[ecx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::net_session_clear_player_mask::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class NextPeerChild>
bool bridge(State &s, Reference reference, NextPeerChild next_peer_child) {
    return run_owner(s, 0x6a9a0u, 0x6aa2cu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, NextPeerChild>(v, c, t, next_peer_child);
        });
}
} // namespace halo2::native_net_session_clear_player_mask_detail
