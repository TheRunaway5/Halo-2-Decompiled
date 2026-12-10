#pragma once
// Boundary adapter for DirectSound core settings constructor, 386D4A
// (native_tu15_sound_sdk_construct_core_settings_systems.hpp).
// ABI: thiscall (ECX = core_settings) -> core_settings*, RET 0.
#include "audio/native_tu15_sound_sdk_construct_core_settings_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_sdk_construct_core_settings_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_sdk_construct_core_settings;
using Access = logic::sound_sdk_construct_core_settings::Access;
using Outcome = logic::sound_sdk_construct_core_settings::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_SDK_CONSTRUCT_CORE_SETTINGS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_SDK_CONSTRUCT_CORE_SETTINGS"); return v; }
enum Branch : unsigned { used_override_config, queried_nv_config, branch_count };
static_assert(unsigned(Outcome::queried_nv_config) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound SDK construct core settings"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x386d56u, 0x386d5du, 0x386d7au, 0x386d7du, 0x386d8du, 0x386d90u, 0x386d92u, 0x386db0u, 0x386dc9u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::last_headroom_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::override_cfg_r) this->gp[eax] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t prolog() {
        this->push(0x386d4au, this->gp[ebx]);
        this->push(0x386d4bu, this->gp[ebp]);
        this->push(0x386d4cu, this->gp[esi]);
        this->push(0x386d4du, this->gp[edi]);
        this->gp[ebx] = this->gp[ecx];
        this->push(0x386d50u, 0xfu);
        this->gp[ecx] = this->pop(0x386d52u);
        this->push(0x386d53u, 0x3fu);
        this->gp[ebp] = this->pop(0x386d55u);
        return this->gp[ebx];
    }
    void rep_movsd(std::uint32_t pc) {
        const std::uint32_t delta = (this->s.other_flags & 1024u) ? 4294967292u : 4u;
        while (this->gp[ecx]) {
            const auto x = this->read(pc, this->gp[esi], 4);
            this->store(pc, this->gp[edi], 4, x);
            this->gp[esi] += delta;
            this->gp[edi] += delta;
            --this->gp[ecx];
        }
    }
    void copy_listener_defaults(std::uint32_t dst, std::uint32_t src) {
        this->gp[edi] = dst;
        this->gp[esi] = src;
        rep_movsd(0x386d6bu);
    }
    std::uint32_t setup_dirty_constants(std::uint32_t obj) {
        this->gp[eax] = obj + 0x80u;
        this->gp[edx] = 0xfffu;
        this->push(0x386d78u, 0xcu);
        return this->gp[eax];
    }
    void copy_i3dl2_defaults(std::uint32_t dst, std::uint32_t src) {
        this->gp[edi] = dst;
        this->gp[ecx] = this->pop(0x386d85u);
        this->gp[esi] = src;
        rep_movsd(0x386d8bu);
    }
    bool needs_nv_query(std::uint32_t cfg) {
        this->gp[ecx] = cfg;
        this->gp[ecx] = this->flags.logic(this->gp[ecx] & 0xffffu, 4);
        this->flags.minus(this->gp[ecx], 2u, 4);
        if (!this->flags.cf && !this->flags.zf) return true;
        this->flags.logic(cfg & 0xfffc0000u, 4);
        return !this->flags.zf;
    }
    std::uint32_t call_query_surround() {
        this->call_routed(route, 0x386dabu, 0x386db0u, logic::kQuerySurroundCapsTarget);
        return this->gp[eax];
    }
    void fill_default_headrooms(std::uint32_t dst) {
        this->push(0x386db5u, 7u);
        this->gp[ecx] = this->pop(0x386db7u);
        this->gp[edi] = dst;
        this->gp[eax] = 0x01010101u;
        const bool df = (this->s.other_flags & 1024u) != 0u;
        while (this->gp[ecx]) {
            this->store(0x386dc0u, this->gp[edi], 4, this->gp[eax]);
            this->gp[edi] += df ? 4294967292u : 4u;
            --this->gp[ecx];
        }
        this->store(0x386dc2u, this->gp[edi], 2, this->gp[eax]);
        this->gp[edi] += df ? 4294967294u : 2u;
        this->store(0x386dc4u, this->gp[edi], 1, this->gp[eax]);
        this->gp[edi] += df ? 4294967295u : 1u;
    }
    void prepare_set_3d_pair(std::uint32_t obj) {
        this->push(0x386dc5u, 0u);
        this->gp[ecx] = obj;
    }
    void call_set_3d_pair_and_finish(std::uint32_t obj) {
        this->call_routed(route, 0x386dcdu, 0x386dd2u, logic::kSet3dPairTarget);
        this->gp[edi] = this->pop(0x386dd2u);
        this->gp[esi] = this->pop(0x386dd3u);
        this->gp[ebp] = this->pop(0x386dd4u);
        this->gp[eax] = obj;
        this->gp[ebx] = this->pop(0x386dd7u);
        this->ret(0x386dd8u, 0u);
        this->publish(0x386dd8u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_sdk_construct_core_settings::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x386d4au, 0x386dd8u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_sdk_construct_core_settings_detail
