#pragma once
// Boundary adapter for sound frontend voice-completion event filter, 389132
// (native_tu15_sound_frontend_event_dispatch_systems.hpp).
// ABI: ECX = frontend_ctx, [ESP+4] = event_code, [ESP+8] = voice_id -> RET 8.
// HALO2_REFERENCE_SOUND_FRONTEND_EVENT_DISPATCH=1 restores the translated body.
// HALO2_VERIFY_SOUND_FRONTEND_EVENT_DISPATCH=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_frontend_event_dispatch_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_frontend_event_dispatch_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_frontend_event_dispatch;
using Access = logic::sound_frontend_event_dispatch::Access;
using Outcome = logic::sound_frontend_event_dispatch::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_FRONTEND_EVENT_DISPATCH"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_FRONTEND_EVENT_DISPATCH"); return v; }
enum Branch : unsigned {
    event_ignored,
    voice_event_dispatched,
    branch_count,
};
static_assert(unsigned(Outcome::voice_event_dispatched) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound frontend event dispatch"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x389132u, // arg_event_code_read
    0x38913cu, // arg_voice_id_read
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::arg_voice_id_read) + 1u);

template<class State, class VoiceComplete> struct Adapter : Port<State> {
    VoiceComplete &voice_complete;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, VoiceComplete &vc)
        : Port<State>(s, c, t, {}), voice_complete(vc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }

    bool is_voice_complete_event(std::uint32_t code, std::uint32_t expected) {
        this->flags.minus(code, expected, 4);
        return this->flags.zf;
    }
    void call_voice_complete(std::uint32_t vid) {
        this->push(0x38913cu, vid);
        this->call(0x389140u, 0x389145u, 0x388b72u, voice_complete);
    }
    void finish(std::uint32_t pop_bytes) {
        this->ret(0x389145u, pop_bytes);
        this->publish(0x389145u);
    }

    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_frontend_event_dispatch::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class VoiceComplete>
bool bridge(State &s, Reference reference, VoiceComplete voice_complete) {
    return run_owner(s, 0x389132u, 0x389145u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, VoiceComplete>(v, c, t, voice_complete); });
}
} // namespace halo2::native_sound_frontend_event_dispatch_detail
