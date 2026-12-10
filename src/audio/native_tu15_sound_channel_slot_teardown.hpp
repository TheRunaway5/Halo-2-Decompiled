#pragma once
// Boundary adapter for MCPX channel slot teardown, 38F395
// (native_tu15_sound_channel_slot_teardown_systems.hpp).
// ABI: thiscall ECX = ChannelTable*, stdcall (uint32_t index) -> void (RET 4).
// Calls 0x383D70, 0x38F1A6, 0x387A9A, 0x383D92 (direct or dispatched by unit).
// HALO2_REFERENCE_SOUND_CHANNEL_SLOT_TEARDOWN=1 restores the translated body.
// HALO2_VERIFY_SOUND_CHANNEL_SLOT_TEARDOWN=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_channel_slot_teardown_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_channel_slot_teardown_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_channel_slot_teardown;
using Access = logic::sound_channel_slot_teardown::Access;
using Outcome = logic::sound_channel_slot_teardown::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_CHANNEL_SLOT_TEARDOWN"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_CHANNEL_SLOT_TEARDOWN"); return v; }
enum Branch : unsigned {
    slot_empty,
    slot_torn_down,
    branch_count,
};
static_assert(unsigned(Outcome::slot_torn_down) == Branch::slot_torn_down);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound channel slot teardown"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38f39au, 0x38f39au, 0x38f3aau, 0x38f3b0u, 0x38f3c3u, 0x38f3c3u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::slot_clear_write) + 1u);

template<class State, class RaiseChild, class StopChild, class FreeChild, class LowerChild>
struct Adapter : Port<State> {
    RaiseChild &raise_child;
    StopChild &stop_child;
    FreeChild &free_child;
    LowerChild &lower_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, RaiseChild &rc, StopChild &sc, FreeChild &fc, LowerChild &lc)
        : Port<State>(s, c, t, {}), raise_child(rc), stop_child(sc), free_child(fc), lower_child(lc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t ebp_off(std::uint32_t off) const { return this->gp[ebp] + off; }

    void prologue_begin() {
        auto &gp = this->gp;
        this->push(0x38f395u, gp[ebp]);
        gp[ebp] = gp[esp];
        this->push(0x38f398u, gp[ecx]);
        this->push(0x38f399u, gp[ecx]);
    }

    std::uint32_t clear_lock_flag(std::uint32_t old_val) { return this->flags.logic(old_val & 0u, 4); }

    void save_regs_and_raise(std::uint32_t table_this) {
        auto &gp = this->gp;
        this->push(0x38f39eu, gp[esi]);
        gp[esi] = table_this;
        this->push(0x38f3a1u, gp[edi]);
        gp[ecx] = gp[ebp] + 0xfffffff8u;
        this->call(0x38f3a5u, 0x38f3aau, logic::irql_raise_target, raise_child);
    }

    std::uint32_t compute_slot_addr(std::uint32_t table_this, std::uint32_t idx) {
        this->gp[esi] = table_this + idx * 4u;
        return this->gp[esi];
    }

    bool test_nonnull(std::uint32_t ptr) {
        this->flags.logic(ptr & ptr, 4);
        return !this->flags.zf;
    }

    void call_stop_and_free(std::uint32_t chan_ptr) {
        this->gp[ecx] = chan_ptr;
        this->call(0x38f3b8u, 0x38f3bdu, logic::channel_stop_target, stop_child);
        this->push(0x38f3bdu, chan_ptr);
        this->call(0x38f3beu, 0x38f3c3u, logic::channel_free_target, free_child);
    }

    std::uint32_t clear_slot_val(std::uint32_t cur_slot) { return this->flags.logic(cur_slot & 0u, 4); }

    void call_irql_lower_and_finish() {
        auto &gp = this->gp;
        gp[ecx] = gp[ebp] + 0xfffffff8u;
        this->call(0x38f3c9u, 0x38f3ceu, logic::irql_lower_target, lower_child);
        gp[edi] = this->pop(0x38f3ceu);
        gp[esi] = this->pop(0x38f3cfu);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x38f3d0u);
        this->ret(0x38f3d1u, logic::stack_cleanup_bytes);
        this->publish(0x38f3d1u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::index_arg_read) this->gp[eax] = v;
        else if (a == Access::slot_ptr_read) this->gp[edi] = v;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_channel_slot_teardown::run(memory, *this, this->gp[ecx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class RaiseChild, class StopChild, class FreeChild, class LowerChild>
bool bridge(State &s, Reference reference, RaiseChild raise_child, StopChild stop_child,
            FreeChild free_child, LowerChild lower_child) {
    return run_owner(s, 0x38f395u, 0x38f3d1u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, RaiseChild, StopChild, FreeChild, LowerChild>(
                v, c, t, raise_child, stop_child, free_child, lower_child);
        });
}
} // namespace halo2::native_sound_channel_slot_teardown_detail
