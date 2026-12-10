#pragma once
// Boundary adapter for Xbox audio IRQL lock lower, 383D92
// (native_tu15_sound_irql_lower_systems.hpp).
// ABI: thiscall ECX = SoundIrqlLockLayout* (RET 0); indirect call via IAT 0x41B6FC.
// HALO2_REFERENCE_SOUND_IRQL_LOWER=1 restores the translated body.
// HALO2_VERIFY_SOUND_IRQL_LOWER=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_irql_lower_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_irql_lower_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_irql_lower;
using Access = logic::sound_irql_lower::Access;
using Outcome = logic::sound_irql_lower::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_IRQL_LOWER"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_IRQL_LOWER"); return v; }
enum Branch : unsigned { not_raised, lowered_irql, branch_count };
static_assert(unsigned(Outcome::lowered_irql) == Branch::lowered_irql);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound IRQL lower"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x383d95u, 0x383d9bu, 0x383d9du, 0x383da3u, 0x383da3u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::raised_clear_write) + 1u);

template<class State, class Dispatch> struct Adapter : Port<State> {
    Dispatch &dispatch_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &dc)
        : Port<State>(s, c, t, {}), dispatch_child(dc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void prologue(std::uint32_t lock_ptr) {
        this->push(0x383d92u, this->gp[esi]);
        this->gp[esi] = lock_ptr;
    }

    bool is_raised(std::uint32_t raised) {
        this->flags.minus(raised, 0u, 4);
        return !this->flags.zf;
    }

    void call_kf_lower_irql(std::uint32_t target) {
        this->push(0x383d9du, 0x383da3u);
        this->enter(target, [&](State &st) { dispatch_child(st, target, 0x383d9du, false); });
    }

    std::uint32_t clear_raised_flag(std::uint32_t old_val) {
        return this->flags.logic(old_val & 0u, 4);
    }

    void finish() {
        this->gp[esi] = this->pop(0x383da7u);
        this->ret(0x383da8u, 0u);
        this->publish(0x383da8u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::saved_irql_read) set_low_byte(this->gp[ecx], v);
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_irql_lower::run(memory, *this, this->gp[ecx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch_child) {
    return run_owner(s, 0x383d92u, 0x383da8u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Dispatch>(v, c, t, dispatch_child);
        });
}
} // namespace halo2::native_sound_irql_lower_detail
