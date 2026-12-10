#pragma once
// Boundary adapter for level handles startup, 1A5410
// (native_tu15_level_handles_startup_systems.hpp).
// ABI: void(void) (RET 0); dispatches allocator vtable[0] and 0x16E450.
// HALO2_REFERENCE_LEVEL_HANDLES_STARTUP=1 restores the translated body.
// HALO2_VERIFY_LEVEL_HANDLES_STARTUP=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/native_tu15_level_handles_startup_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_level_handles_startup_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_level_handles_startup;
using Access = logic::level_handles_startup::Access;
using Outcome = logic::level_handles_startup::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_LEVEL_HANDLES_STARTUP"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_LEVEL_HANDLES_STARTUP"); return v; }
enum Branch : unsigned { both_null, first_only, second_only, both_allocated, branch_count };
static_assert(unsigned(Outcome::both_allocated) == Branch::both_allocated);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Level handles startup"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1a5410u, 0x1a5416u, 0x1a5422u, 0x1a5442u, 0x1a5442u,
    0x1a5446u, 0x1a544cu, 0x1a5453u, 0x1a545bu, 0x1a547bu,
    0x1a547bu, 0x1a5480u, 0x1a5490u, 0x1a5496u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::table_value_write) + 1u);

template<class State, class Dispatch> struct Adapter : Port<State> {
    Dispatch &dispatch_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch_child(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void push_saved_and_size1(std::uint32_t alloc_obj) {
        this->push(0x1a5418u, this->gp[ebx]);
        this->push(0x1a5419u, this->gp[esi]);
        this->push(0x1a541au, this->gp[edi]);
        this->push(0x1a541bu, logic::pool_1_alloc_bytes);
        this->gp[edi] = alloc_obj;
    }

    std::uint32_t call_alloc_1(std::uint32_t target) {
        this->call(0x1a5422u, 0x1a5424u, target,
                   [&](State &st) { dispatch_child(st, target, 0x1a5422u, false); });
        this->gp[esi] = this->gp[eax];
        return this->gp[esi];
    }

    bool test_nonzero(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }

    void call_init_pool_1(std::uint32_t alloc_obj, std::uint32_t pool1) {
        auto &gp = this->gp;
        this->push(0x1a542au, alloc_obj);
        this->push(0x1a542bu, logic::pool_1_name_addr);
        this->push(0x1a5430u, pool1);
        gp[ecx] = this->flags.logic(gp[ecx] ^ gp[ecx], 4);
        gp[edx] = logic::pool_element_size;
        gp[ebx] = logic::pool_1_max_count;
        this->call(0x1a543du, 0x1a5442u, logic::datum_array_init_target,
                   [&](State &st) { dispatch_child(st, logic::datum_array_init_target, 0x1a543du, false); });
    }

    std::uint32_t or_init_bit(std::uint32_t fl) {
        return this->flags.logic((fl & 0xffu) | logic::pool_initialized_bit, 1);
    }

    void push_size2() { this->push(0x1a544eu, logic::pool_2_alloc_bytes); }
    void save_alloc2_obj(std::uint32_t alloc_obj) { this->gp[edi] = alloc_obj; }

    std::uint32_t call_alloc_2(std::uint32_t target) {
        this->call(0x1a545bu, 0x1a545du, target,
                   [&](State &st) { dispatch_child(st, target, 0x1a545bu, false); });
        this->gp[esi] = this->gp[eax];
        return this->gp[esi];
    }

    void call_init_pool_2(std::uint32_t alloc_obj, std::uint32_t pool2) {
        auto &gp = this->gp;
        this->push(0x1a5463u, alloc_obj);
        this->push(0x1a5464u, logic::pool_2_name_addr);
        this->push(0x1a5469u, pool2);
        gp[ecx] = this->flags.logic(gp[ecx] ^ gp[ecx], 4);
        gp[edx] = logic::pool_element_size;
        gp[ebx] = logic::pool_2_max_count;
        this->call(0x1a5476u, 0x1a547bu, logic::datum_array_init_target,
                   [&](State &st) { dispatch_child(st, logic::datum_array_init_target, 0x1a5476u, false); });
    }

    void pop_edi() { this->gp[edi] = this->pop(0x1a547fu); }

    void prepare_table_reset() {
        auto &gp = this->gp;
        gp[esi] = this->pop(0x1a5486u);
        gp[edx] = this->flags.logic(gp[edx] ^ gp[edx], 4);
        gp[eax] = this->flags.logic(gp[eax] ^ gp[eax], 4);
        gp[ecx] = this->flags.logic(gp[ecx] | logic::invalid_handle, 4);
        gp[ebx] = this->pop(0x1a548eu);
    }

    std::uint32_t advance_table_offset(std::uint32_t off) {
        this->gp[eax] = this->flags.plus(off, logic::handle_entry_stride, 4);
        return this->gp[eax];
    }

    bool cmp_below_table_end(std::uint32_t off) {
        this->flags.minus(off, logic::handle_table_bytes, 4);
        return this->flags.cf;
    }

    void finish() {
        this->ret(0x1a54a6u, 0u);
        this->publish(0x1a54a6u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case alloc1_obj_read:
        case alloc2_obj_read:
            gp[ecx] = v;
            break;
        case alloc1_vtable_read:
            gp[eax] = v;
            break;
        case alloc2_vtable_read:
            gp[edx] = v;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::level_handles_startup::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch_child) {
    return run_owner(s, 0x1a5410u, 0x1a54a6u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>(v, c, t, dispatch_child); });
}
} // namespace halo2::native_level_handles_startup_detail
