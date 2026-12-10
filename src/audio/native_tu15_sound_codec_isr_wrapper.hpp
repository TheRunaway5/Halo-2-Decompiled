#pragma once
// Boundary adapter for sound codec ISR wrapper, 38F378
// (native_tu15_sound_codec_isr_wrapper_systems.hpp).
// ABI: stdcall (KINTERRUPT*, ServiceContext) -> AL = handled (RET 8); calls direct run_38f24b.
// HALO2_REFERENCE_SOUND_CODEC_ISR_WRAPPER=1 restores the translated body.
// HALO2_VERIFY_SOUND_CODEC_ISR_WRAPPER=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_codec_isr_wrapper_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_codec_isr_wrapper_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_codec_isr_wrapper;
using Access = logic::sound_codec_isr_wrapper::Access;
using Outcome = logic::sound_codec_isr_wrapper::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_CODEC_ISR_WRAPPER"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_CODEC_ISR_WRAPPER"); return v; }
enum Branch : unsigned { handled_interrupt, unhandled_interrupt, branch_count };
static_assert(unsigned(Outcome::unhandled_interrupt) == Branch::unhandled_interrupt);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound codec ISR wrapper"}; return v; }

template<class State, class IsrChild> struct Adapter : Port<State> {
    IsrChild &isr_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, IsrChild &ic)
        : Port<State>(s, c, t, {}), isr_child(ic) {}

    std::uint32_t instruction(Access, std::uint32_t) const { return 0x38f378u; }
    std::uint32_t context_arg_addr() const { return this->gp[esp] + logic::context_arg_offset; }

    std::uint32_t call_codec_isr() {
        this->call(0x38f37cu, 0x38f381u, logic::codec_isr_target, isr_child);
        return this->gp[eax];
    }

    bool normalize_bool_result(std::uint32_t result) {
        this->flags.logic(result & result, 4);
        const bool handled = !this->flags.zf;
        set_low_byte(this->gp[eax], handled ? 1u : 0u);
        return handled;
    }

    void finish() {
        this->ret(0x38f386u, logic::stack_cleanup_bytes);
        this->publish(0x38f386u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::context_arg_read) this->gp[ecx] = v;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_codec_isr_wrapper::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class IsrChild>
bool bridge(State &s, Reference reference, IsrChild isr_child) {
    return run_owner(s, 0x38f378u, 0x38f386u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, IsrChild>(v, c, t, isr_child);
        });
}
} // namespace halo2::native_sound_codec_isr_wrapper_detail
