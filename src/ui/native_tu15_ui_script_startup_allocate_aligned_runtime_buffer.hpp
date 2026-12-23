#pragma once
// Boundary adapter for aligned runtime pool buffer allocation, 126890
// (native_tu15_ui_script_startup_allocate_aligned_runtime_buffer_systems.hpp).
// ABI: eax = size, cl = align_shift, returns aligned pointer in eax, RET 0.
#include "ui/native_tu15_ui_script_startup_allocate_aligned_runtime_buffer_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ui_script_startup_allocate_aligned_runtime_buffer_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_allocate_aligned_runtime_buffer;
using Access = logic::ui_script_startup_allocate_aligned_runtime_buffer::Access;
using Outcome = logic::ui_script_startup_allocate_aligned_runtime_buffer::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_ALLOCATE_ALIGNED_RUNTIME_BUFFER"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_ALLOCATE_ALIGNED_RUNTIME_BUFFER"); return v; }
enum Branch : unsigned { allocated, branch_count };
static_assert(unsigned(Outcome::allocated) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup allocate aligned runtime buffer"}; return v; }

inline constexpr std::uint32_t sites[]{0x126891u, 0x1268a0u, 0x1268b3u, 0x1268c5u};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::used_bytes_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : Port<State>(s, c, t, {}), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::base_ptr_r) this->gp[edx] = v;
        else if (a == Access::used_bytes_r) this->gp[ecx] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void reserve_local_slot() { this->push(0x126890u, this->gp[ecx]); }

    std::uint32_t compute_alignment_bytes() {
        this->push(0x126897u, this->gp[ebx]);
        this->push(0x126898u, this->gp[esi]);
        this->at(0x126899u);
        this->gp[esi] = 1u;
        this->at(0x12689eu);
        this->gp[esi] = this->flags.shift(this->gp[esi], this->gp[ecx] & 0xffu, 4);
        return this->gp[esi];
    }

    std::uint32_t compute_padded_allocation(std::uint32_t base, std::uint32_t used, std::uint32_t align) {
        this->push(0x1268a6u, this->gp[edi]);
        this->at(0x1268a7u);
        this->gp[ebx] = used + base;
        this->at(0x1268aau);
        this->gp[eax] = 3u + align + this->gp[eax];
        this->at(0x1268aeu);
        this->gp[eax] = this->flags.logic(this->gp[eax] & 0xfffffffcu, 4);
        return this->gp[eax];
    }

    std::uint32_t advance_used(std::uint32_t used, std::uint32_t size) {
        this->at(0x1268b1u);
        this->gp[ecx] = this->flags.plus(used, size, 4);
        return this->gp[ecx];
    }

    std::uint32_t local_size_addr() const { return this->gp[esp] + 0xcu; }

    void prepare_tracker_call() {
        this->push(0x1268b7u, logic::kRuntimePoolTrackerAddr);
        this->at(0x1268bcu);
        this->gp[edi] = logic::kRecordStrideBytes;
        this->at(0x1268c1u);
        this->gp[eax] = this->gp[esp] + 0x10u;
    }

    void call_record_allocation() {
        this->call(0x1268cbu, 0x1268d0u, logic::kRecordAllocationTarget,
                   [&](State &v) { route(v, logic::kRecordAllocationTarget, 0x1268cbu, false); });
    }

    void finish_aligned(std::uint32_t) {
        this->at(0x1268d0u);
        this->gp[ecx] = this->gp[esi] - 1u;
        this->at(0x1268d3u);
        this->gp[eax] = this->gp[ebx] + this->gp[ecx];
        this->gp[edi] = this->pop(0x1268d6u);
        this->at(0x1268d7u);
        this->gp[ecx] = ~this->gp[ecx];
        this->gp[esi] = this->pop(0x1268d9u);
        this->at(0x1268dau);
        this->gp[eax] = this->flags.logic(this->gp[eax] & this->gp[ecx], 4);
        this->gp[ebx] = this->pop(0x1268dcu);
        this->gp[ecx] = this->pop(0x1268ddu);
        this->ret(0x1268deu, 0u);
        this->publish(0x1268deu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_allocate_aligned_runtime_buffer::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x126890u, 0x1268deu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ui_script_startup_allocate_aligned_runtime_buffer_detail
