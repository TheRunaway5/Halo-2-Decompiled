#pragma once
// Boundary adapter for portal cluster ring queue enqueue, 1769F0
// (native_tu15_light_portal_queue_push_systems.hpp).
// ABI: custom register call (EAX=queue, SI=item), RET 0.
// HALO2_REFERENCE_LIGHT_PORTAL_QUEUE_PUSH=1 restores the translated body.
// HALO2_VERIFY_LIGHT_PORTAL_QUEUE_PUSH=1 records the native run and replays
// the unmodified translated body against it.
#include "pstencil/native_tu15_light_portal_queue_push_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>

namespace halo2::native_light_portal_queue_push_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_light_portal_queue_push;
using Outcome = logic::light_portal_queue_push::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_LIGHT_PORTAL_QUEUE_PUSH");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_LIGHT_PORTAL_QUEUE_PUSH");
    return v;
}
enum Branch : unsigned { advance_tail, wrap_tail, branch_count };
static_assert(unsigned(Outcome::wrap_tail) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Light portal queue push"}; return v; }

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    std::uint32_t read_tail() {
        this->gp[ecx] = this->read(0x1769f0u, this->gp[eax] + logic::kTailOffset, 4);
        return this->gp[ecx];
    }

    bool write_next_tail(std::uint32_t next_tail) {
        this->gp[edx] = next_tail;
        this->flags.minus(this->gp[edx], logic::kCapacity, 4);
        this->store(0x1769fcu, this->gp[eax] + logic::kTailOffset, 4, this->gp[edx]);
        if (this->flags.zf) {
            this->store(0x176a01u, this->gp[eax] + logic::kTailOffset, 4, 0u);
            return true;
        }
        return false;
    }

    void write_entry(std::uint32_t slot) {
        this->store(0x176a08u, this->gp[eax] + logic::kEntriesOffset + slot * 2u, 2, this->gp[esi] & 0xffffu);
    }

    void run() {
        const auto outcome = logic::light_portal_queue_push::enqueue(*this);
        this->reached(unsigned(outcome));
        this->ret(0x176a0du, 0u);
        this->publish(0x176a0du);
    }
};

template<class State, class Reference>
inline bool bridge(State &s, Reference &&reference) {
    return run_owner(
        s, 0x1769f0u, 0x176a0du, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State>{v, c, t};
        });
}
} // namespace halo2::native_light_portal_queue_push_detail
