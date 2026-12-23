#pragma once
// Boundary adapter for portal visibility node chain search, 1761B0
// (native_tu15_light_portal_node_find_systems.hpp).
// ABI: custom register call (AX=head index, DX=target key, ESI=pool base), RET 0.
// HALO2_REFERENCE_LIGHT_PORTAL_NODE_FIND=1 restores the translated body.
// HALO2_VERIFY_LIGHT_PORTAL_NODE_FIND=1 records the native run and replays
// the unmodified translated body against it.
#include "pstencil/native_tu15_light_portal_node_find_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>

namespace halo2::native_light_portal_node_find_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_light_portal_node_find;
using Outcome = logic::light_portal_node_find::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_LIGHT_PORTAL_NODE_FIND");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_LIGHT_PORTAL_NODE_FIND");
    return v;
}
enum Branch : unsigned { empty_list, found_first, found_after_walk, not_found_after_walk, branch_count };
static_assert(unsigned(Outcome::not_found_after_walk) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Light portal node find"}; return v; }

template<class State>
struct Adapter : Port<State> {
    static void set_low_word(std::uint32_t &reg, std::uint32_t v) { reg = (reg & 0xffff0000u) | (v & 0xffffu); }
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    static std::uint32_t sign_extend16(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::int16_t(v & 0xffffu)));
    }

    bool is_sentinel() {
        this->flags.minus(this->gp[eax] & 0xffffu, logic::kSentinel, 2);
        return this->flags.zf;
    }

    bool check_node_key() {
        this->gp[ecx] = sign_extend16(this->gp[eax]);
        this->gp[ecx] = this->flags.product(this->gp[ecx], logic::kNodeStride);
        const std::uint32_t key = this->read(0x1761c6u, logic::kKeyOffset + this->gp[ecx] + this->gp[esi], 2);
        this->flags.minus(key, this->gp[edx] & 0xffffu, 2);
        this->gp[ecx] = logic::kNodesOffset + this->gp[ecx] + this->gp[esi];
        return this->flags.zf;
    }

    bool advance_next_and_test_sentinel() {
        const std::uint32_t next = this->read(0x1761d1u, this->gp[ecx] + logic::kNextOffset, 2);
        set_low_word(this->gp[eax], next);
        this->flags.minus(this->gp[eax] & 0xffffu, logic::kSentinel, 2);
        return this->flags.zf;
    }

    void run() {
        const auto outcome = logic::light_portal_node_find::find(*this);
        this->reached(unsigned(outcome));
        this->ret(0x1761dbu, 0u);
        this->publish(0x1761dbu);
    }
};

template<class State, class Reference>
inline bool bridge(State &s, Reference &&reference) {
    return run_owner(
        s, 0x1761b0u, 0x1761dbu, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State>{v, c, t};
        });
}
} // namespace halo2::native_light_portal_node_find_detail
