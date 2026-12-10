#pragma once
// Boundary adapter for sound AC97 channel reset helper, 38F05C
// (native_tu15_sound_ac97_channel_reset_systems.hpp).
// ABI: ECX = Ac97Channel*, [ESP+4] = reset_cursors -> void (RET 4).
// HALO2_REFERENCE_SOUND_AC97_CHANNEL_RESET=1 restores the translated body.
// HALO2_VERIFY_SOUND_AC97_CHANNEL_RESET=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_ac97_channel_reset_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_ac97_channel_reset_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_ac97_channel_reset;
using Access = logic::sound_ac97_channel_reset::Access;
using Outcome = logic::sound_ac97_channel_reset::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_AC97_CHANNEL_RESET"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_AC97_CHANNEL_RESET"); return v; }
enum Branch : unsigned { reset_keep_cursors, reset_clear_cursors, branch_count };
static_assert(unsigned(Outcome::reset_clear_cursors) == Branch::reset_clear_cursors);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound AC97 channel reset"}; return v; }

template<class State, class Route, class DmaStop> struct Adapter : Port<State> {
    Route route;
    DmaStop dma_stop;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route r, DmaStop ds)
        : Port<State>(s, c, t, {}), route(r), dma_stop(ds) {}

    std::uint32_t ebp_off(std::int32_t off) const { return this->gp[ebp] + static_cast<std::uint32_t>(off); }

    std::uint32_t instruction(Access a, std::uint32_t) const {
        switch (a) {
        case Access::irql_guard_zero_write: return 0x38f06au;
        case Access::state_flags_read: return 0x38f08du;
        case Access::state_flags_write: return 0x38f08du;
        case Access::reset_flag_arg_read: return 0x38f091u;
        case Access::write_cursor_zero_write: return 0x38f096u;
        case Access::read_cursor_zero_write: return 0x38f099u;
        }
        return 0x38f05cu;
    }

    void prologue_save(std::uint32_t channel) {
        this->push(0x38f05cu, this->gp[ebp]);
        this->gp[ebp] = this->gp[esp];
        this->push(0x38f05fu, this->gp[ecx]);
        this->push(0x38f060u, this->gp[ecx]);
        this->push(0x38f061u, this->gp[esi]);
        this->push(0x38f062u, this->gp[edi]);
        this->gp[esi] = channel;
        this->gp[edi] = this->flags.logic(this->gp[edi] ^ this->gp[edi], 4);
        this->gp[ecx] = ebp_off(-8);
    }

    void raise_stop_and_reset_hw(std::uint32_t channel, std::uint32_t raise_t,
                                 std::uint32_t stop_t, std::uint32_t hw_t, std::uint32_t ring_t) {
        this->call_routed(route, 0x38f06du, 0x38f072u, raise_t);
        this->gp[ecx] = channel;
        this->call(0x38f074u, 0x38f079u, stop_t, dma_stop);
        this->gp[ecx] = channel;
        this->call_routed(route, 0x38f07bu, 0x38f080u, hw_t);
        this->push(0x38f080u, 1u);
        this->push(0x38f082u, 1u);
        this->push(0x38f084u, this->gp[edi]);
        this->push(0x38f085u, this->gp[edi]);
        this->gp[ecx] = channel;
        this->call_routed(route, 0x38f088u, 0x38f08du, ring_t);
    }

    std::uint32_t clear_active_bit(std::uint32_t flags, std::uint32_t mask) {
        return this->flags.logic(flags & mask, 4);
    }

    bool arg_is_nonzero(std::uint32_t arg) {
        this->flags.minus(arg, this->gp[edi], 4);
        return !this->flags.zf;
    }

    void lower_and_finish(std::uint32_t lower_target, std::uint32_t cleanup_bytes) {
        this->gp[ecx] = ebp_off(-8);
        this->call_routed(route, 0x38f09fu, 0x38f0a4u, lower_target);
        this->gp[edi] = this->pop(0x38f0a4u);
        this->gp[esi] = this->pop(0x38f0a5u);
        this->gp[esp] = this->gp[ebp];
        this->gp[ebp] = this->pop(0x38f0a6u);
        this->ret(0x38f0a7u, cleanup_bytes);
        this->publish(0x38f0a7u);
    }

    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_ac97_channel_reset::run(memory, *this, this->gp[ecx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class DmaStop>
bool bridge(State &s, Reference reference, Route route, DmaStop dma_stop) {
    return run_owner(s, 0x38f05cu, 0x38f0a7u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, DmaStop>(v, c, t, route, dma_stop);
        });
}
} // namespace halo2::native_sound_ac97_channel_reset_detail
