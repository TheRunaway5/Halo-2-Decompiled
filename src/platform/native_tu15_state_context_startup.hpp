#pragma once
// Boundary adapter for state context startup allocation, 1E7710
// (native_tu15_state_context_startup_systems.hpp).
// ABI: void(void) (RET 0); calls dispatched 0x166A80.
// HALO2_REFERENCE_STATE_CONTEXT_STARTUP=1 restores the translated body.
// HALO2_VERIFY_STATE_CONTEXT_STARTUP=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "platform/native_tu15_state_context_startup_systems.hpp"

namespace halo2::native_state_context_startup_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_state_context_startup;
using Access = logic::state_context_startup::Access;
using Outcome = logic::state_context_startup::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_STATE_CONTEXT_STARTUP"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_STATE_CONTEXT_STARTUP"); return v; }
enum Branch : unsigned { cleared_forward, cleared_backward, branch_count };
static_assert(unsigned(Outcome::cleared_backward) == Branch::cleared_backward);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"State context startup"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1e7711u, 0x1e7716u, 0x1e7726u, 0x1e7739u, 0x1e774fu, 0x1e7752u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::state_context_write) + 1u);

template<class State, class Dispatch> struct Adapter : Port<State> {
    Dispatch &dispatch_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch_child(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void push_local_slot() { this->push(0x1e7710u, this->gp[ecx]); }
    void push_esi() { this->push(0x1e771cu, this->gp[esi]); }

    std::uint32_t compute_block_ptr(std::uint32_t offset, std::uint32_t base) {
        this->gp[esi] = offset + base;
        return this->gp[esi];
    }

    std::uint32_t advance_offset(std::uint32_t offset) {
        this->gp[eax] = this->flags.plus(offset, logic::context_size_bytes, 4);
        return this->gp[eax];
    }

    void push_edi() { this->push(0x1e7725u, this->gp[edi]); }

    void prepare_record_call() {
        this->push(0x1e772bu, logic::bump_descriptor_addr);
        this->gp[edi] = logic::context_alignment;
        this->gp[eax] = this->gp[esp] + 0xcu;
    }

    std::uint32_t local_size_addr() const { return this->gp[esp] + 0xcu; }

    void call_record_alloc() {
        this->call(0x1e7741u, 0x1e7746u, logic::record_alloc_target,
                   [&](State &st) { dispatch_child(st, logic::record_alloc_target, 0x1e7741u, false); });
    }

    bool direction_backward() const { return (this->s.other_flags & 1024u) != 0u; }

    void begin_rep_stosd(std::uint32_t block) {
        auto &gp = this->gp;
        gp[edi] = block;
        gp[ecx] = logic::context_size_dwords;
        gp[eax] = this->flags.logic(gp[eax] ^ gp[eax], 4);
    }

    void step_rep_stosd(std::uint32_t next_edi, std::uint32_t next_ecx) {
        this->gp[edi] = next_edi;
        this->gp[ecx] = next_ecx;
    }

    void pop_edi() { this->gp[edi] = this->pop(0x1e7751u); }

    void finish() {
        this->gp[esi] = this->pop(0x1e7758u);
        this->gp[ecx] = this->pop(0x1e7759u);
        this->ret(0x1e775au, 0u);
        this->publish(0x1e775au);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::bump_offset_read) this->gp[eax] = v;
        else if (a == Access::bump_base_read) this->gp[ecx] = v;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::state_context_startup::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch_child) {
    return run_owner(s, 0x1e7710u, 0x1e775au, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>(v, c, t, dispatch_child); });
}
} // namespace halo2::native_state_context_startup_detail
