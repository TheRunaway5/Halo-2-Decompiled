#pragma once
// Boundary adapter for resource cache entry eviction callback, 126400
// (native_tu15_resource_cache_evict_systems.hpp).
// ABI: [ESP+4] = datum (RET 4); dispatches 0x1236A0, 0x2DBF74, 0x16E8A0.
// HALO2_REFERENCE_RESOURCE_CACHE_EVICT=1 restores the translated body.
// HALO2_VERIFY_RESOURCE_CACHE_EVICT=1 records the native run and replays the
// unmodified translated body against it.
#include "assets/native_tu15_resource_cache_evict_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_resource_cache_evict_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_resource_cache_evict;
using Access = logic::resource_cache_evict::Access;
using Outcome = logic::resource_cache_evict::Outcome;
using Kept = logic::resource_cache_evict::Kept;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RESOURCE_CACHE_EVICT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RESOURCE_CACHE_EVICT"); return v; }
enum Branch : unsigned {
    already_unallocated,
    ready_immediately,
    ready_after_flush,
    ready_after_recheck,
    ready_after_spin,
    branch_count
};
static_assert(unsigned(Outcome::ready_after_spin) == Branch::ready_after_spin);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Resource cache evict"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x126400u, 0x126405u, 0x126409u, 0x12641au, 0x126425u,
    0x126433u, 0x12643au, 0x126446u, 0x12644du, 0x126454u,
    0x126457u, 0x12645fu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::owner_slot_clear) + 1u);

template<class State, class Dispatch> struct Adapter : Port<State> {
    Dispatch &dispatch;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    void push_ebx() { this->push(0x126408u, this->gp[ebx]); }
    std::uint32_t datum_arg_addr() const { return this->gp[esp] + 0x8u; }

    std::uint32_t save_regs_and_slot_offset(std::uint32_t datum) {
        auto &gp = this->gp;
        this->push(0x12640du, gp[esi]);
        this->push(0x12640eu, gp[edi]);
        gp[edi] = this->flags.logic(datum & 0xffffu, 4);
        gp[edi] = this->flags.shift(gp[edi], logic::entry_stride_shift, 4);
        return gp[edi];
    }

    std::uint32_t add_entry_base(std::uint32_t slot_off, std::uint32_t data_base) {
        this->gp[edi] = this->flags.plus(slot_off, data_base, 4);
        return this->gp[edi];
    }

    bool is_invalid_state(std::uint32_t state) {
        this->flags.minus(state, logic::invalid_handle, 4);
        return this->flags.zf != 0;
    }

    bool test_byte_nonzero(std::uint32_t b) {
        this->flags.logic((b & 0xffu) & (b & 0xffu), 1);
        return !this->flags.zf;
    }

    void call_flush_io(Kept &kept) {
        this->push(0x12642cu, logic::flush_flags_arg);
        auto child = [&](State &v) { dispatch(v, logic::flush_io_target, 0x12642eu, false); };
        this->call(0x12642eu, 0x126433u, logic::flush_io_target, child);
        kept = {this->gp[ebx], this->gp[edi]};
    }

    void call_yield_spin(Kept &kept) {
        auto child = [&](State &v) { dispatch(v, logic::yield_spin_target, 0x126441u, false); };
        this->call(0x126441u, 0x126446u, logic::yield_spin_target, child);
        kept = {this->gp[ebx], this->gp[edi]};
    }

    void prepare_delete_eax(std::uint32_t datum) { this->gp[eax] = datum; }

    void call_datum_delete() {
        auto child = [&](State &v) { dispatch(v, logic::datum_delete_target, 0x126466u, false); };
        this->call(0x126466u, 0x12646bu, logic::datum_delete_target, child);
    }

    void close_frame() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x12646bu);
        gp[esi] = this->pop(0x12646cu);
        gp[ebx] = this->pop(0x12646du);
        this->ret(0x12646eu, 4u);
        this->publish(0x12646eu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case cache_array_ptr:
            gp[eax] = v;
            break;
        case cache_data_ptr:
        case entry_owner_read:
            gp[ecx] = v;
            break;
        case datum_arg:
            gp[ebx] = v;
            break;
        case entry_state_read:
            gp[esi] = v;
            break;
        case entry_ready_check0:
        case entry_ready_check1:
        case entry_ready_check2:
        case entry_ready_spin:
            set_low_byte(gp[eax], v);
            break;
        case cache_array_reload:
            gp[edx] = v;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::resource_cache_evict::evict(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch) {
    return run_owner(s, 0x126400u, 0x12646eu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>(v, c, t, dispatch); });
}
} // namespace halo2::native_resource_cache_evict_detail
