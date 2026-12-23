#pragma once
// Boundary adapter for object loop audio stop-looping-sound (220640).
// ABI: custom(handle=EAX, arg=[ESP+4]), RET 4.
#include "audio/native_tu15_object_loop_audio_stop_looping_sound_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>

namespace halo2::native_object_loop_audio_stop_looping_sound_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_object_loop_audio_stop_looping_sound;
using Outcome = logic::object_loop_audio_stop_looping_sound::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_OBJECT_LOOP_AUDIO_STOP_LOOPING_SOUND");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_OBJECT_LOOP_AUDIO_STOP_LOOPING_SOUND");
    return v;
}
enum Branch : unsigned {
    audio_disabled_or_null,
    channel_unresolved,
    voice_missing,
    voice_released,
    branch_count,
};
static_assert(unsigned(Outcome::voice_released) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Object loop audio stop looping sound"}; return v; }

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    bool check_audio_enabled_and_handle() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        this->push(0x220640u, gp[ebx]);
        this->push(0x220641u, gp[esi]);
        gp[esi] = this->read(0x220642u, logic::globals::kSoundStatePtr, 4);
        gp[ebx] = gp[eax];
        set_low_byte(gp[eax], this->read(0x22064au, gp[esi] + logic::kEnabledFlag0Off, 1));
        flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
        if (flags.zf) return false;
        set_low_byte(gp[eax], this->read(0x220651u, gp[esi] + logic::kEnabledFlag1Off, 1));
        flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
        if (flags.zf) return false;
        set_low_byte(gp[eax], this->read(0x220658u, gp[esi] + logic::kEnabledFlag2Off, 1));
        flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
        if (flags.zf) return false;
        flags.minus(gp[ebx], 0xffffffffu, 4);
        return !flags.zf;
    }

    bool resolve_channel() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        this->call_routed(route, 0x220664u, 0x220669u, logic::kResolveChannelTarget);
        flags.minus(gp[eax], 0xffffffffu, 4);
        return !flags.zf;
    }

    bool lookup_and_release_voice() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        this->push(0x22066eu, gp[edi]);
        this->call_routed(route, 0x22066fu, 0x220674u, logic::kLookupVoiceTarget);
        gp[edi] = gp[eax];
        flags.logic(gp[edi] & gp[edi], 4);
        bool released = false;
        if (!flags.zf) {
            released = true;
            set_low_byte(gp[eax], this->read(0x22067au, gp[esi] + logic::kModeFlagsOff, 1));
            gp[ecx] = this->read(0x22067du, gp[esp] + 0x10u, 4);
            set_low_byte(gp[eax], flags.logic((gp[eax] & 0xffu) & 1u, 1));
            this->push(0x220683u, gp[ecx]);
            this->call_routed(route, 0x220684u, 0x220689u, logic::kReleaseVoiceTarget);
        }
        gp[edi] = this->pop(0x220689u);
        return released;
    }

    void finish_outer() {
        auto &gp = this->gp;
        gp[esi] = this->pop(0x22068au);
        gp[ebx] = this->pop(0x22068bu);
        this->ret(0x22068cu, 4u);
        this->publish(0x22068cu);
    }

    void run() {
        const auto outcome = logic::object_loop_audio_stop_looping_sound::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
inline bool bridge(State &s, Reference reference, Route route) {
    return run_owner(
        s, 0x220640u, 0x22068cu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>{v, c, t, route}; });
}
} // namespace halo2::native_object_loop_audio_stop_looping_sound_detail
