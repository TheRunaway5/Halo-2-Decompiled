#pragma once
// Boundary adapter for AI prop allocate and initialize, 274490
// (native_tu15_ai_prop_allocate_and_initialize_systems.hpp).
// ABI: EAX = prop_handle (EBX = descriptor_ptr, [ESP+4] = clump_handle) -> RET 4.
// HALO2_REFERENCE_AI_PROP_ALLOCATE_AND_INITIALIZE=1 restores the translated body.
// HALO2_VERIFY_AI_PROP_ALLOCATE_AND_INITIALIZE=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/ai/native_tu15_ai_prop_allocate_and_initialize_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_prop_allocate_and_initialize_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ai_prop_allocate_and_initialize;
using Access = logic::ai_prop_allocate_and_initialize::Access;
using Outcome = logic::ai_prop_allocate_and_initialize::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_AI_PROP_ALLOCATE_AND_INITIALIZE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_AI_PROP_ALLOCATE_AND_INITIALIZE"); return v; }
enum Branch : unsigned { allocation_failed, allocated_and_initialized, branch_count };
static_assert(unsigned(Outcome::allocated_and_initialized) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"AI prop allocate and initialize"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x274492u, // desc_type_alloc_read
    0x274497u, // arg_clump_read
    0x2744aau, // prop_table_read
    0x2744b0u, // prop_data_base_read
    0x2744c4u, // desc_type_init_read
    0x2744cau, // desc_object_read
    0x2744d0u, // desc_flags_read
};

template<class State, class Route> struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void clear_eax() { this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4); }
    std::uint32_t descriptor_ptr() const { return this->gp[ebx]; }
    void save_ebp() { this->push(0x274496u, this->gp[ebp]); }
    std::uint32_t current_esp() const { return this->gp[esp]; }

    void push_alloc_args_and_call(std::uint32_t clump, std::uint32_t target) {
        this->push(0x27449bu, this->gp[esi]);
        this->push(0x27449cu, this->gp[eax]);
        this->push(0x27449du, clump);
        this->call_routed(route, 0x27449eu, 0x2744a3u, target);
    }

    bool capture_and_check_invalid(std::uint32_t invalid_val) {
        this->gp[esi] = this->gp[eax];
        this->flags.minus(this->gp[esi], invalid_val, 4);
        return this->flags.zf;
    }

    void prepare_entry_offset(std::uint32_t mask, std::uint32_t stride) {
        this->push(0x2744b3u, this->gp[edi]);
        this->gp[edi] = this->gp[esi];
        this->gp[edi] = this->flags.logic(this->gp[edi] & mask, 4);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        this->gp[edi] = this->flags.product(this->gp[edi], stride);
    }

    void add_data_base(std::uint32_t data_base) {
        this->gp[edi] = this->flags.plus(this->gp[edi], data_base, 4);
    }

    void push_type_and_set_clump() {
        this->gp[edx] = this->gp[ebp];
        this->push(0x2744cfu, this->gp[ecx]);
    }

    void call_populate_and_restore_edi(std::uint32_t target) {
        this->call_routed(route, 0x2744d3u, 0x2744d8u, target);
        this->gp[edi] = this->pop(0x2744d8u);
    }

    void finish() {
        this->gp[eax] = this->gp[esi];
        this->gp[esi] = this->pop(0x2744dbu);
        this->gp[ebp] = this->pop(0x2744dcu);
        this->ret(0x2744ddu, 4u);
        this->publish(0x2744ddu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == desc_type_alloc_read) this->gp[eax] = (this->gp[eax] & 0xffff0000u) | (value & 0xffffu);
        else if (a == arg_clump_read) this->gp[ebp] = value;
        else if (a == prop_table_read) this->gp[edx] = value;
        else if (a == prop_data_base_read || a == desc_object_read) this->gp[eax] = value;
        else if (a == desc_type_init_read || a == desc_flags_read) {
            this->gp[ecx] = (this->gp[ecx] & 0xffff0000u) | (value & 0xffffu);
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ai_prop_allocate_and_initialize::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x274490u, 0x2744ddu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ai_prop_allocate_and_initialize_detail
