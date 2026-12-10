#pragma once
// Boundary adapter for script effect spawn for object, 2AA360
// (native_tu15_script_effect_spawn_systems.hpp).
// ABI: EAX = marker_name_id, EDI = object_datum, [ESP+4] = effect_tag_datum (RET 4).
// HALO2_REFERENCE_SCRIPT_EFFECT_SPAWN=1 restores the translated body.
// HALO2_VERIFY_SCRIPT_EFFECT_SPAWN=1 records the native run and replays the
// unmodified translated body against it.
#include "campaign/scripting/native_tu15_script_effect_spawn_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_script_effect_spawn_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_script_effect_spawn;
using Access = logic::script_effect_spawn::Access;
using Outcome = logic::script_effect_spawn::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SCRIPT_EFFECT_SPAWN"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SCRIPT_EFFECT_SPAWN"); return v; }
enum Branch : unsigned { invalid_effect_tag, invalid_object, marker_not_found, spawned, branch_count };
static_assert(unsigned(Outcome::spawned) == Branch::spawned);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Script effect spawn"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x2aa364u, 0x2aa38bu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::default_scale_load) + 1u);

template<class State, class Dispatch, class SpawnChild> struct Adapter : Port<State> {
    Dispatch &dispatch;
    SpawnChild &spawn_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d, SpawnChild &sc)
        : Port<State>(s, c, t, {}), dispatch(d), spawn_child(sc) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    void open_frame_prefix() {
        auto &gp = this->gp;
        gp[esp] = this->flags.minus(gp[esp], logic::stack_frame_bytes, 4);
        this->push(0x2aa363u, gp[ebp]);
    }

    std::uint32_t effect_tag_arg_addr() const { return this->gp[esp] + 0x78u; }

    bool cmp_tag_invalid_and_save_esi(std::uint32_t effect_tag, std::uint32_t marker_name_id) {
        auto &gp = this->gp;
        this->flags.minus(effect_tag, logic::invalid_datum, 4);
        this->push(0x2aa36bu, gp[esi]);
        gp[esi] = marker_name_id;
        return this->flags.zf != 0;
    }

    bool cmp_object_invalid(std::uint32_t object_datum) {
        this->flags.minus(object_datum, logic::invalid_datum, 4);
        return this->flags.zf != 0;
    }

    bool call_marker_query(std::uint32_t marker_name_id, std::uint32_t object_datum) {
        auto &gp = this->gp;
        this->push(0x2aa375u, gp[ebx]);
        this->push(0x2aa376u, 1u);
        this->push(0x2aa378u, marker_name_id);
        this->push(0x2aa379u, object_datum);
        set_low_byte(gp[ecx], this->flags.logic(0u, 1));
        gp[ebx] = gp[esp] + 0x18u;
        auto child = [&](State &v) { dispatch(v, logic::marker_query_target, 0x2aa380u, false); };
        this->call(0x2aa380u, 0x2aa385u, logic::marker_query_target, child);
        this->flags.logic((gp[eax] & 0xffffu) & (gp[eax] & 0xffffu), 2);
        gp[ebx] = this->pop(0x2aa388u);
        return !this->flags.zf;
    }

    void call_spawn_on_marker(std::uint32_t effect_tag, std::uint32_t object_datum) {
        auto &gp = this->gp;
        this->push(0x2aa393u, 0u);
        this->push(0x2aa395u, 0u);
        this->push(0x2aa397u, logic::secondary_scale_one_bits);
        this->push(0x2aa39cu, logic::invalid_datum);
        this->push(0x2aa39eu, effect_tag);
        gp[eax] = object_datum;
        gp[edx] = this->flags.logic(0u, 4);
        this->call(0x2aa3a3u, 0x2aa3a8u, logic::spawn_on_marker_target, spawn_child);
    }

    void close_frame() {
        auto &gp = this->gp;
        gp[esi] = this->pop(0x2aa3a8u);
        gp[ebp] = this->pop(0x2aa3a9u);
        gp[esp] = this->flags.plus(gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x2aa3adu, 4u);
        this->publish(0x2aa3adu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::effect_tag_arg) this->gp[ebp] = v;
        else if (a == Access::default_scale_load) this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(v));
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::script_effect_spawn::run(memory, *this, this->gp[eax], this->gp[edi]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch, class SpawnChild>
bool bridge(State &s, Reference reference, Dispatch dispatch, SpawnChild spawn_child) {
    return run_owner(s, 0x2aa360u, 0x2aa3adu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Dispatch, SpawnChild>(v, c, t, dispatch, spawn_child);
        });
}
} // namespace halo2::native_script_effect_spawn_detail
