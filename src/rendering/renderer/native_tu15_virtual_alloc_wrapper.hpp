#pragma once
// Boundary adapter for Xbox VirtualAlloc wrapper, 33B3AC
// (native_tu15_virtual_alloc_wrapper_systems.hpp).
// ABI: [ESP+4]=base_io, [ESP+8]=size_io, [ESP+12]=alloc_type, [ESP+16]=protect (RET 16).
// HALO2_REFERENCE_VIRTUAL_ALLOC_WRAPPER=1 restores the translated body.
// HALO2_VERIFY_VIRTUAL_ALLOC_WRAPPER=1 records the native run and replays
// the unmodified translated body against it.
#include "rendering/renderer/native_tu15_virtual_alloc_wrapper_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_virtual_alloc_wrapper_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_virtual_alloc_wrapper;
using Access = logic::virtual_alloc_wrapper::Access;
using Outcome = logic::virtual_alloc_wrapper::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_VIRTUAL_ALLOC_WRAPPER"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_VIRTUAL_ALLOC_WRAPPER"); return v; }
enum Branch : unsigned { allocated, failed, branch_count };
static_assert(unsigned(Outcome::failed) == Branch::failed);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Virtual alloc wrapper"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x33b3afu, 0x33b3b5u, 0x33b3bfu, 0x33b3c9u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::base_out_read) + 1u);

template<class State, class Dispatch> struct Adapter : Port<State> {
    Dispatch &dispatch;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }
    std::uint32_t ebp_offset(std::uint32_t off) const { return this->gp[ebp] + off; }

    void enter_frame() {
        this->push(0x33b3acu, this->gp[ebp]);
        this->gp[ebp] = this->gp[esp];
    }

    void push_protect_and_size_ptr(std::uint32_t protect) {
        this->push(0x33b3afu, protect);
        this->gp[eax] = this->gp[ebp] + 0xcu;
    }

    void push_type_and_base_ptr(std::uint32_t alloc_type) {
        this->push(0x33b3b5u, alloc_type);
        this->push(0x33b3b8u, this->gp[eax]);
        this->push(0x33b3b9u, logic::zero_bits_arg);
        this->gp[eax] = this->gp[ebp] + 0x8u;
        this->push(0x33b3beu, this->gp[eax]);
    }

    std::uint32_t call_nt_alloc(std::uint32_t target) {
        auto child = [&](State &v) { dispatch(v, target, 0x33b3bfu, false); };
        this->call(0x33b3bfu, 0x33b3c5u, target, child);
        return this->gp[eax];
    }

    bool status_failed(std::uint32_t status) {
        this->flags.logic(status & status, 4);
        return this->flags.sf != this->flags.of;
    }

    void call_set_last_error(std::uint32_t status) {
        this->push(0x33b3ceu, status);
        auto child = [&](State &v) { dispatch(v, logic::set_last_ntstatus_target, 0x33b3cfu, false); };
        this->call(0x33b3cfu, 0x33b3d4u, logic::set_last_ntstatus_target, child);
        this->gp[eax] = this->flags.logic(0u, 4);
    }

    void leave_frame() {
        this->gp[ebp] = this->pop(0x33b3d6u);
        this->ret(0x33b3d7u, logic::stack_cleanup_bytes);
        this->publish(0x33b3d7u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::base_out_read) this->gp[eax] = v;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::virtual_alloc_wrapper::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch) {
    return run_owner(s, 0x33b3acu, 0x33b3d7u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>(v, c, t, dispatch); });
}
} // namespace halo2::native_virtual_alloc_wrapper_detail
