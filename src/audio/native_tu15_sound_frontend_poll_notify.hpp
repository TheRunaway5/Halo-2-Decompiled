#pragma once
// Boundary adapter for sound frontend hardware notification poll, 3891B3
// (native_tu15_sound_frontend_poll_notify_systems.hpp).
// ABI: ECX = frontend_ctx -> polls MMIO notify + acks 0/1 via 38E5AB, RET 0.
// HALO2_REFERENCE_SOUND_FRONTEND_POLL_NOTIFY=1 restores the translated body.
// HALO2_VERIFY_SOUND_FRONTEND_POLL_NOTIFY=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_frontend_poll_notify_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_frontend_poll_notify_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_frontend_poll_notify;
using Access = logic::sound_frontend_poll_notify::Access;
using Outcome = logic::sound_frontend_poll_notify::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_FRONTEND_POLL_NOTIFY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_FRONTEND_POLL_NOTIFY"); return v; }
enum Branch : unsigned {
    no_notify_event,
    notify_event_dispatched,
    branch_count,
};
static_assert(unsigned(Outcome::notify_event_dispatched) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound frontend poll notify"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x3891b3u, // mmio_status_read
    0x3891c5u, // mmio_event_code_read
    0x3891cbu, // mmio_event_param_read
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::mmio_event_param_read) + 1u);

template<class State, class EventDispatch, class AckChannel> struct Adapter : Port<State> {
    EventDispatch &event_dispatch;
    AckChannel &ack_channel;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, EventDispatch &ed, AckChannel &ac)
        : Port<State>(s, c, t, {}), event_dispatch(ed), ack_channel(ac) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    bool prologue_and_check_status(std::uint32_t status, std::uint32_t mask) {
        this->gp[eax] = status;
        this->push(0x3891b8u, this->gp[esi]);
        this->gp[edx] = mask;
        this->push(0x3891beu, this->gp[edi]);
        this->gp[eax] = this->flags.logic(this->gp[eax] & this->gp[edx], 4);
        this->flags.minus(this->gp[eax], this->gp[edx], 4);
        this->gp[edi] = this->gp[ecx];
        return this->flags.zf;
    }
    void call_event_dispatch(std::uint32_t ev_code, std::uint32_t ev_param, std::uint32_t mask) {
        this->gp[ecx] = this->flags.logic(ev_code & mask, 4);
        this->push(0x3891d9u, ev_param);
        this->push(0x3891dau, this->gp[ecx]);
        this->gp[ecx] = this->gp[edi];
        this->call(0x3891ddu, 0x3891e2u, 0x389132u, event_dispatch);
    }
    void call_ack_channels(std::uint32_t off) {
        this->gp[esi] = off + this->gp[edi];
        this->push(0x3891e5u, 0u);
        this->gp[ecx] = this->gp[esi];
        this->call(0x3891e9u, 0x3891eeu, 0x38e5abu, ack_channel);
        this->push(0x3891eeu, 1u);
        this->gp[ecx] = this->gp[esi];
        this->call(0x3891f2u, 0x3891f7u, 0x38e5abu, ack_channel);
    }
    void finish() {
        this->gp[edi] = this->pop(0x3891f7u);
        this->gp[esi] = this->pop(0x3891f8u);
        this->ret(0x3891f9u, 0u);
        this->publish(0x3891f9u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::mmio_event_code_read) this->gp[ecx] = v;
        else if (a == Access::mmio_event_param_read) this->gp[esi] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_frontend_poll_notify::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class EventDispatch, class AckChannel>
bool bridge(State &s, Reference reference, EventDispatch event_dispatch, AckChannel ack_channel) {
    return run_owner(s, 0x3891b3u, 0x3891f9u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, EventDispatch, AckChannel>(v, c, t, event_dispatch, ack_channel);
        });
}
} // namespace halo2::native_sound_frontend_poll_notify_detail
