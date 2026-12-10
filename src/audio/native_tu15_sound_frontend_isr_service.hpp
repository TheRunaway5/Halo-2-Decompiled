#pragma once
// Boundary adapter for sound frontend hardware ISR service, 3892D0
// (native_tu15_sound_frontend_isr_service_systems.hpp).
// ABI: ECX = frontend_ctx -> EAX = irq_was_active (0/1), RET 0.
// HALO2_REFERENCE_SOUND_FRONTEND_ISR_SERVICE=1 restores the translated body.
// HALO2_VERIFY_SOUND_FRONTEND_ISR_SERVICE=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_frontend_isr_service_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_frontend_isr_service_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_frontend_isr_service;
using Access = logic::sound_frontend_isr_service::Access;
using Outcome = logic::sound_frontend_isr_service::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_FRONTEND_ISR_SERVICE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_FRONTEND_ISR_SERVICE"); return v; }
enum Branch : unsigned {
    irq_inactive,
    irq_ack_only,
    irq_dispatched,
    branch_count,
};
static_assert(unsigned(Outcome::irq_dispatched) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound frontend ISR service"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x3892d1u, // mmio_irq_read
    0x3892e2u, // mmio_irq_ack_write
    0x389314u, // dpc_fn_ptr_read
    0x38931au, // mmio_irq_reread
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::mmio_irq_reread) + 1u);

template<class State, class Route, class PollNotify> struct Adapter : Port<State> {
    Route &route;
    PollNotify &poll_notify;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r, PollNotify &pn)
        : Port<State>(s, c, t, {}), route(r), poll_notify(pn) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void push_ebx() { this->push(0x3892d0u, this->gp[ebx]); }
    bool save_regs_and_is_active(std::uint32_t irq, std::uint32_t active_bit) {
        this->gp[ebx] = irq;
        this->push(0x3892d7u, this->gp[esi]);
        this->push(0x3892d8u, this->gp[edi]);
        this->gp[edi] = this->flags.logic(irq & active_bit, 4);
        this->gp[esi] = this->gp[ecx];
        return !this->flags.zf;
    }
    void rmw_or_pending_irqs(std::uint32_t off, std::uint32_t irq) {
        const std::uint32_t addr = this->gp[esi] + off;
        this->at(0x3892e8u);
        const std::uint32_t cur = this->read(0x3892e8u, addr, 4);
        const std::uint32_t res = this->flags.logic(cur | irq, 4);
        this->store(0x3892e8u, addr, 4, res);
    }
    bool test_irq_bit(std::uint32_t irq, std::uint8_t mask) {
        this->flags.logic(std::uint8_t(irq & 0xffu) & mask, 1);
        return !this->flags.zf;
    }
    void call_poll_notify() {
        this->call(0x3892f3u, 0x3892f8u, 0x3891b3u, poll_notify);
    }
    void call_dma_service(std::uint32_t target) {
        this->gp[ecx] = this->gp[esi];
        this->call_routed(route, 0x3892ffu, 0x389304u, target);
    }
    void push_dpc_args(std::uint32_t dpc_off) {
        this->push(0x389309u, 0u);
        this->push(0x38930bu, 0u);
        this->gp[esi] = this->flags.plus(this->gp[esi], dpc_off, 4);
        this->push(0x389313u, this->gp[esi]);
    }
    void call_dpc_queue(std::uint32_t fn) {
        this->call_routed(route, 0x389314u, 0x38931au, fn);
    }
    void finish() {
        this->gp[eax] = this->gp[edi];
        this->gp[edi] = this->pop(0x389321u);
        this->gp[esi] = this->pop(0x389322u);
        this->gp[ebx] = this->pop(0x389323u);
        this->ret(0x389324u, 0u);
        this->publish(0x389324u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::mmio_irq_reread) this->gp[eax] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_frontend_isr_service::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class PollNotify>
bool bridge(State &s, Reference reference, Route route, PollNotify poll_notify) {
    return run_owner(s, 0x3892d0u, 0x389324u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, PollNotify>(v, c, t, route, poll_notify);
        });
}
} // namespace halo2::native_sound_frontend_isr_service_detail
