#pragma once
// Boundary adapter for top-down virtual buffer allocator, 11F3F0
// (native_tu15_virtual_alloc_topdown_systems.hpp).
// ABI: [ESP+4]=byte_size (RET 4); returns pointer in EAX.
// HALO2_REFERENCE_VIRTUAL_ALLOC_TOPDOWN=1 restores the translated body.
// HALO2_VERIFY_VIRTUAL_ALLOC_TOPDOWN=1 records the native run and replays
// the unmodified translated body against it.
#include "rendering/renderer/native_tu15_virtual_alloc_topdown_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_virtual_alloc_topdown_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_virtual_alloc_topdown;
using Access = logic::virtual_alloc_topdown::Access;
using Outcome = logic::virtual_alloc_topdown::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_VIRTUAL_ALLOC_TOPDOWN"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_VIRTUAL_ALLOC_TOPDOWN"); return v; }
enum Branch : unsigned { allocated, alloc_failed, branch_count };
static_assert(unsigned(Outcome::alloc_failed) == Branch::alloc_failed);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Virtual alloc topdown"}; return v; }

template<class State, class Dispatch, class AllocChild> struct Adapter : Port<State> {
    Dispatch &dispatch;
    AllocChild &alloc_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d, AllocChild &ac)
        : Port<State>(s, c, t, {}), dispatch(d), alloc_child(ac) {}

    std::uint32_t instruction(Access, std::uint32_t) { return 0x11f3f0u; }
    std::uint32_t esp_offset(std::uint32_t off) const { return this->gp[esp] + off; }

    std::uint32_t call_virtual_alloc(std::uint32_t sz) {
        this->push(0x11f3f4u, this->gp[esi]);
        this->push(0x11f3f5u, logic::page_readwrite_arg);
        this->push(0x11f3f7u, logic::alloc_flags_arg);
        this->push(0x11f3fcu, sz);
        this->push(0x11f3fdu, 0u);
        this->call(0x11f3ffu, 0x11f404u, logic::virtual_alloc_target, alloc_child);
        this->gp[esi] = this->gp[eax];
        return this->gp[esi];
    }

    bool test_nonzero(std::uint32_t ptr) {
        this->flags.logic(ptr & ptr, 4);
        return !this->flags.zf;
    }

    std::uint32_t call_oom_hook() {
        auto child = [&](State &v) { dispatch(v, logic::oom_hook_target, 0x11f40au, false); };
        this->call(0x11f40au, 0x11f40fu, logic::oom_hook_target, child);
        return this->gp[esi];
    }

    void epilogue(std::uint32_t ptr) {
        this->gp[eax] = ptr;
        this->gp[esi] = this->pop(0x11f411u);
        this->ret(0x11f412u, logic::stack_cleanup_bytes);
        this->publish(0x11f412u);
    }

    void loaded(Access, std::uint32_t, std::uint32_t v) { this->gp[eax] = v; }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::virtual_alloc_topdown::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch, class AllocChild>
bool bridge(State &s, Reference reference, Dispatch dispatch, AllocChild alloc_child) {
    return run_owner(s, 0x11f3f0u, 0x11f412u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Dispatch, AllocChild>(v, c, t, dispatch, alloc_child);
        });
}
} // namespace halo2::native_virtual_alloc_topdown_detail
