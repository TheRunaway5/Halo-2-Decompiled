#pragma once
// Boundary adapter for sound intrusive doubly-linked list node unlink, 383D40
// (native_tu15_sound_dlist_unlink_systems.hpp).
// ABI: [ESP+4] = node_ptr -> unlinks node in place, RET 4.
// HALO2_REFERENCE_SOUND_DLIST_UNLINK=1 restores the translated body.
// HALO2_VERIFY_SOUND_DLIST_UNLINK=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_dlist_unlink_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_dlist_unlink_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_dlist_unlink;
using Access = logic::sound_dlist_unlink::Access;
using Outcome = logic::sound_dlist_unlink::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_DLIST_UNLINK"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_DLIST_UNLINK"); return v; }
enum Branch : unsigned {
    already_unlinked,
    unlinked_node,
    branch_count,
};
static_assert(unsigned(Outcome::unlinked_node) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound dlist unlink"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x383d40u, 0x383d44u, 0x383d4au, 0x383d4du, 0x383d50u,
    0x383d53u, 0x383d55u, 0x383d57u, 0x383d5au,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::node_next_reset_write) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }

    bool is_self_linked(std::uint32_t next, std::uint32_t node) {
        this->flags.minus(next, node, 4);
        return this->flags.zf;
    }
    void finish(std::uint32_t pop_bytes) {
        this->ret(0x383d5cu, pop_bytes);
        this->publish(0x383d5cu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case arg_node_read: this->gp[eax] = v; break;
        case node_next_check_read:
        case node_prev_reload_read: this->gp[ecx] = v; break;
        case node_prev_read:
        case node_next_reload_read: this->gp[edx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_dlist_unlink::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x383d40u, 0x383d5cu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_dlist_unlink_detail
