#pragma once
// Boundary adapter for DirectSound voice notifier status check, 3894E7
// (native_tu15_sound_frontend_dpc_check_notifier_event_systems.hpp).
// ABI: thiscall (ECX = notifier_table, [ESP+4] = index) -> uint32 (1 if byte == 1 else 0), RET 4.
#include "audio/native_tu15_sound_frontend_dpc_check_notifier_event_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_frontend_dpc_check_notifier_event_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_frontend_dpc_check_notifier_event;
using Access = logic::sound_frontend_dpc_check_notifier_event::Access;
using Outcome = logic::sound_frontend_dpc_check_notifier_event::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_FRONTEND_DPC_CHECK_NOTIFIER_EVENT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_FRONTEND_DPC_CHECK_NOTIFIER_EVENT"); return v; }
enum Branch : unsigned { signaled, not_signaled, branch_count };
static_assert(unsigned(Outcome::not_signaled) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound frontend DPC check notifier event"}; return v; }

inline constexpr std::uint32_t sites[]{0x3894e7u, 0x3894ebu, 0x3894f0u};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::status_byte_r) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    std::uint32_t table_ptr() const { return this->gp[ecx]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::arg_index_r || a == Access::status_byte_r) this->gp[eax] = v;
        else if (a == Access::entries_ptr_r) this->gp[ecx] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t scale_index(std::uint32_t index) {
        this->gp[eax] = this->flags.shift(index, 4u, 4);
        return this->gp[eax];
    }
    bool dec_is_signaled(std::uint32_t status) {
        this->gp[eax] = this->flags.increment(status, 4, true);
        return this->flags.zf;
    }
    void return_one() {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, false);
        this->ret(0x389502u, 4u);
        this->publish(0x389502u);
    }
    void return_zero() {
        this->gp[eax] = this->flags.minus(this->gp[eax], 0x7fu, 4);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->ret(0x389502u, 4u);
        this->publish(0x389502u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_frontend_dpc_check_notifier_event::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x3894e7u, 0x389502u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_frontend_dpc_check_notifier_event_detail
