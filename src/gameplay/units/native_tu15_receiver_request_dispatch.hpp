#pragma once
// Boundary adapter for receiver render-queue callback trampoline, 48E30
// (native_tu15_receiver_request_dispatch_systems.hpp).
// ABI: [ESP+4] = payload_ptr (RET 4); dispatches 0x16AF0 and indirect [payload+8].
// HALO2_REFERENCE_RECEIVER_REQUEST_DISPATCH=1 restores the translated body.
// HALO2_VERIFY_RECEIVER_REQUEST_DISPATCH=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/units/native_tu15_receiver_request_dispatch_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_receiver_request_dispatch_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_receiver_request_dispatch;
using Access = logic::receiver_request_dispatch::Access;
using Outcome = logic::receiver_request_dispatch::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RECEIVER_REQUEST_DISPATCH"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RECEIVER_REQUEST_DISPATCH"); return v; }
enum Branch : unsigned { dispatched, branch_count };
static_assert(unsigned(Outcome::dispatched) == Branch::dispatched);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Receiver request dispatch"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x48e36u, 0x48e42u, 0x48e46u, 0x48e49u, 0x48e4du,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::payload_callback_read) + 1u);

template<class State, class Dispatch> struct Adapter : Port<State> {
    Dispatch &dispatch;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    void prepare_renderer_state() {
        this->push(0x48e30u, this->gp[esi]);
        this->gp[esi] = logic::global_renderer_state_addr;
    }

    void call_renderer_reset() {
        auto child = [&](State &v) { dispatch(v, logic::renderer_state_reset_target, 0x48e3du, false); };
        this->call(0x48e3du, 0x48e42u, logic::renderer_state_reset_target, child);
    }

    std::uint32_t payload_arg_addr() const { return this->gp[esp] + 0x8u; }

    void push_callback_args(std::uint32_t arg0, std::uint32_t arg1) {
        this->push(0x48e4bu, arg1);
        this->push(0x48e4cu, arg0);
    }

    void call_indirect_callback(std::uint32_t target) {
        auto child = [&](State &v) { dispatch(v, target, 0x48e4du, false); };
        this->call(0x48e4du, 0x48e50u, target, child);
    }

    void close_frame() {
        this->gp[esi] = this->pop(0x48e50u);
        this->ret(0x48e51u, 4u);
        this->publish(0x48e51u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case payload_ptr_arg:
            this->gp[eax] = v;
            break;
        case payload_arg1_read:
            this->gp[ecx] = v;
            break;
        case payload_arg0_read:
            this->gp[edx] = v;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::receiver_request_dispatch::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch) {
    return run_owner(s, 0x48e30u, 0x48e51u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>(v, c, t, dispatch); });
}
} // namespace halo2::native_receiver_request_dispatch_detail
