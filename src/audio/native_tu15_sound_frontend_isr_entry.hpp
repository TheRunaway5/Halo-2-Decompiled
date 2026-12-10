#pragma once
// Boundary adapter for sound frontend ISR entry thunk, 38936C
// (native_tu15_sound_frontend_isr_entry_systems.hpp).
// ABI: [ESP+8] = frontend_ctx -> calls 3892D0 with ECX = ctx, RET 8.
// HALO2_REFERENCE_SOUND_FRONTEND_ISR_ENTRY=1 restores the translated body.
// HALO2_VERIFY_SOUND_FRONTEND_ISR_ENTRY=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_frontend_isr_entry_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_frontend_isr_entry_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_frontend_isr_entry;
using Access = logic::sound_frontend_isr_entry::Access;
using Outcome = logic::sound_frontend_isr_entry::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_FRONTEND_ISR_ENTRY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_FRONTEND_ISR_ENTRY"); return v; }
enum Branch : unsigned {
    isr_dispatched,
    branch_count,
};
static_assert(unsigned(Outcome::isr_dispatched) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound frontend ISR entry"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38936cu, // arg_ctx_read
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::arg_ctx_read) + 1u);

template<class State, class IsrService> struct Adapter : Port<State> {
    IsrService &isr_service;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, IsrService &svc)
        : Port<State>(s, c, t, {}), isr_service(svc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }

    void call_isr_service(std::uint32_t ctx) {
        this->gp[ecx] = ctx;
        this->call(0x389370u, 0x389375u, 0x3892d0u, isr_service);
    }
    void finish(std::uint32_t pop_bytes) {
        this->ret(0x389375u, pop_bytes);
        this->publish(0x389375u);
    }

    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_frontend_isr_entry::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class IsrService>
bool bridge(State &s, Reference reference, IsrService isr_service) {
    return run_owner(s, 0x38936cu, 0x389375u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, IsrService>(v, c, t, isr_service); });
}
} // namespace halo2::native_sound_frontend_isr_entry_detail
