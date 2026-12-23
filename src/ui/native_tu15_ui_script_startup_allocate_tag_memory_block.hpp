#pragma once
// Boundary adapter for tag runtime pool 4-byte allocation, D7320
// (native_tu15_ui_script_startup_allocate_tag_memory_block_systems.hpp).
// ABI: void -> stores allocated 4-byte block pointer at [0x4ECBF4], RET 0.
#include "ui/native_tu15_ui_script_startup_allocate_tag_memory_block_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ui_script_startup_allocate_tag_memory_block_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_allocate_tag_memory_block;
using Access = logic::ui_script_startup_allocate_tag_memory_block::Access;
using Outcome = logic::ui_script_startup_allocate_tag_memory_block::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_ALLOCATE_TAG_MEMORY_BLOCK"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_ALLOCATE_TAG_MEMORY_BLOCK"); return v; }
enum Branch : unsigned { allocated, branch_count };
static_assert(unsigned(Outcome::allocated) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup allocate tag memory block"}; return v; }

inline constexpr std::uint32_t sites[]{0xd7321u, 0xd7326u, 0xd7338u, 0xd7346u, 0xd7350u};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::tag_block_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : Port<State>(s, c, t, {}), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::used_bytes_r) this->gp[eax] = v;
        else if (a == Access::base_ptr_r) this->gp[ecx] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void reserve_local_slot() { this->push(0xd7320u, this->gp[ecx]); }

    void save_registers() {
        this->push(0xd732cu, this->gp[esi]);
        this->push(0xd732du, this->gp[edi]);
        this->at(0xd732eu);
        this->gp[edi] = logic::kBlockSizeBytes;
    }

    std::uint32_t compute_block_address(std::uint32_t used, std::uint32_t base) {
        this->at(0xd7333u);
        this->gp[esi] = used + base;
        return this->gp[esi];
    }

    std::uint32_t advance_used(std::uint32_t used, std::uint32_t size) {
        this->at(0xd7336u);
        this->gp[eax] = this->flags.plus(used, size, 4);
        return this->gp[eax];
    }

    std::uint32_t prepare_tracker_call() {
        this->push(0xd733du, logic::kRuntimePoolTrackerAddr);
        this->at(0xd7342u);
        this->gp[eax] = this->gp[esp] + 0xcu;
        return this->gp[eax];
    }

    void call_record_allocation() {
        this->call(0xd734au, 0xd734fu, logic::kRecordAllocationTarget,
                   [&](State &v) { route(v, logic::kRecordAllocationTarget, 0xd734au, false); });
    }

    void restore_after_call() {
        this->gp[edi] = this->pop(0xd734fu);
    }

    void finish() {
        this->gp[esi] = this->pop(0xd7356u);
        this->gp[ecx] = this->pop(0xd7357u);
        this->ret(0xd7358u, 0u);
        this->publish(0xd7358u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_allocate_tag_memory_block::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0xd7320u, 0xd7358u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ui_script_startup_allocate_tag_memory_block_detail
