#pragma once
// Boundary adapter for Xbox audio IRQL lock raise, 383D70
// (native_tu15_sound_irql_raise_systems.hpp).
// ABI: thiscall ECX = SoundIrqlLockLayout* (RET 0); indirect call via IAT 0x41B7AC.
// HALO2_REFERENCE_SOUND_IRQL_RAISE=1 restores the translated body.
// HALO2_VERIFY_SOUND_IRQL_RAISE=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_irql_raise_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_irql_raise_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_irql_raise;
using Access = logic::sound_irql_raise::Access;
using Outcome = logic::sound_irql_raise::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_IRQL_RAISE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_IRQL_RAISE"); return v; }
enum Branch : unsigned { already_at_dispatch_level, raised_to_dispatch_level, branch_count };
static_assert(unsigned(Outcome::raised_to_dispatch_level) == Branch::raised_to_dispatch_level);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound IRQL raise"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x383d73u, 0x383d83u, 0x383d88u, 0x383d8eu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::saved_irql_write) + 1u);

template<class State, class Dispatch> struct Adapter : Port<State> {
    Dispatch &dispatch_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &dc)
        : Port<State>(s, c, t, {}), dispatch_child(dc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void prologue(std::uint32_t lock_ptr) {
        this->push(0x383d70u, this->gp[esi]);
        this->gp[esi] = lock_ptr;
    }

    std::uint32_t kpcr_irql_addr() const { return this->s.fs_base + logic::kpcr_irql_offset; }

    std::uint32_t check_below_dispatch(std::uint32_t cur_irql) {
        auto &gp = this->gp;
        set_low_byte(gp[ecx], logic::dispatch_irql_level);
        this->flags.minus(cur_irql & 0xffu, logic::dispatch_irql_level, 1);
        gp[eax] = this->flags.borrow(gp[eax], gp[eax], 4);
        gp[eax] = this->flags.minus(0u, gp[eax], 4);
        return gp[eax];
    }

    std::uint32_t call_kf_raise_irql(std::uint32_t target) {
        this->push(0x383d88u, 0x383d8eu);
        this->enter(target, [&](State &st) { dispatch_child(st, target, 0x383d88u, false); });
        return this->gp[eax] & 0xffu;
    }

    void finish() {
        this->gp[esi] = this->pop(0x383d90u);
        this->ret(0x383d91u, 0u);
        this->publish(0x383d91u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::kpcr_irql_read) this->gp[eax] = v & 0xffu;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_irql_raise::run(memory, *this, this->gp[ecx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch_child) {
    return run_owner(s, 0x383d70u, 0x383d91u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Dispatch>(v, c, t, dispatch_child);
        });
}
} // namespace halo2::native_sound_irql_raise_detail
