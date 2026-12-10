#pragma once
// Boundary adapter for sound codec shutdown notification thunk, 38F443
// (native_tu15_sound_codec_shutdown_thunk_systems.hpp).
// ABI: stdcall (HAL_SHUTDOWN_REGISTRATION*) -> void (RET 4); calls direct run_38f3d4.
// HALO2_REFERENCE_SOUND_CODEC_SHUTDOWN_THUNK=1 restores the translated body.
// HALO2_VERIFY_SOUND_CODEC_SHUTDOWN_THUNK=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_codec_shutdown_thunk_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_codec_shutdown_thunk_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_codec_shutdown_thunk;
using Access = logic::sound_codec_shutdown_thunk::Access;
using Outcome = logic::sound_codec_shutdown_thunk::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_CODEC_SHUTDOWN_THUNK"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_CODEC_SHUTDOWN_THUNK"); return v; }
enum Branch : unsigned { forwarded_shutdown, branch_count };
static_assert(unsigned(Outcome::forwarded_shutdown) == Branch::forwarded_shutdown);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound codec shutdown thunk"}; return v; }

template<class State, class ShutdownChild> struct Adapter : Port<State> {
    ShutdownChild &shutdown_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, ShutdownChild &sc)
        : Port<State>(s, c, t, {}), shutdown_child(sc) {}

    std::uint32_t instruction(Access, std::uint32_t) const { return 0x38f443u; }
    std::uint32_t reg_arg_addr() const { return this->gp[esp] + logic::reg_arg_offset; }

    void adjust_this_and_call(std::uint32_t reg_ptr) {
        this->gp[ecx] = this->flags.plus(reg_ptr, logic::container_adjust, 4);
        this->call(0x38f44au, 0x38f44fu, logic::codec_shutdown_target, shutdown_child);
    }

    void finish() {
        this->ret(0x38f44fu, logic::stack_cleanup_bytes);
        this->publish(0x38f44fu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::registration_arg_read) this->gp[ecx] = v;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_codec_shutdown_thunk::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class ShutdownChild>
bool bridge(State &s, Reference reference, ShutdownChild shutdown_child) {
    return run_owner(s, 0x38f443u, 0x38f44fu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, ShutdownChild>(v, c, t, shutdown_child);
        });
}
} // namespace halo2::native_sound_codec_shutdown_thunk_detail
