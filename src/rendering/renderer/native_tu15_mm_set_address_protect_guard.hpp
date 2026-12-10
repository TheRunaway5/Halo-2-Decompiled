#pragma once
// Boundary adapter for MmSetAddressProtect zero-size guard, 2DB4CA
// (native_tu15_mm_set_address_protect_guard_systems.hpp).
// ABI: stdcall (void* addr, uint32_t size, uint32_t protect) -> void (RET 12) or tail-dispatch [0x41B648].
// HALO2_REFERENCE_MM_SET_ADDRESS_PROTECT_GUARD=1 restores the translated body.
// HALO2_VERIFY_MM_SET_ADDRESS_PROTECT_GUARD=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/renderer/native_tu15_mm_set_address_protect_guard_systems.hpp"

namespace halo2::native_mm_set_address_protect_guard_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_mm_set_address_protect_guard;
using Access = logic::mm_set_address_protect_guard::Access;
using Outcome = logic::mm_set_address_protect_guard::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_MM_SET_ADDRESS_PROTECT_GUARD"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_MM_SET_ADDRESS_PROTECT_GUARD"); return v; }
enum Branch : unsigned {
    zero_size_noop,
    tail_dispatched_protect,
    branch_count,
};
static_assert(unsigned(Outcome::tail_dispatched_protect) == Branch::tail_dispatched_protect);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"MmSetAddressProtect guard"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x2db4cau, 0x2db4d1u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::iat_target_read) + 1u);

template<class State, class Dispatch> struct Adapter : Port<State> {
    Dispatch &dispatch_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &dc)
        : Port<State>(s, c, t, {}), dispatch_child(dc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }

    bool is_zero(std::uint32_t size) {
        this->flags.minus(size, 0u, 4);
        return this->flags.zf;
    }

    void finish_noop() {
        this->ret(0x2db4d7u, logic::stack_cleanup_bytes);
        this->publish(0x2db4d7u);
    }

    void tail_dispatch(std::uint32_t target) {
        if (this->cursor) *this->cursor = 0x2db4d1u;
        this->enter(target, [&](State &st) { dispatch_child(st, target, 0x2db4d1u, true); });
    }

    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::mm_set_address_protect_guard::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch_child) {
    return run_owner(s, 0x2db4cau, 0x2db4d7u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Dispatch>(v, c, t, dispatch_child);
        });
}
} // namespace halo2::native_mm_set_address_protect_guard_detail
