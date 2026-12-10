#pragma once
// Boundary adapter for unit emotion name lookup and apply wrapper, 111080
// (native_tu15_unit_emotion_set_by_name_systems.hpp).
// ABI: EAX = unit_datum, ECX = emotion_string_id, [ESP+4] = weight, [ESP+8] = blend_time (RET 8).
// Calls direct run_1110d0.
// HALO2_REFERENCE_UNIT_EMOTION_SET_BY_NAME=1 restores the translated body.
// HALO2_VERIFY_UNIT_EMOTION_SET_BY_NAME=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/native_tu15_unit_emotion_set_by_name_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_unit_emotion_set_by_name_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_unit_emotion_set_by_name;
namespace fp_math = halo2::physics_step_detail;
using Access = logic::unit_emotion_set_by_name::Access;
using Outcome = logic::unit_emotion_set_by_name::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UNIT_EMOTION_SET_BY_NAME"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UNIT_EMOTION_SET_BY_NAME"); return v; }
enum Branch : unsigned { sentinel_none, table_miss, table_hit, branch_count };
static_assert(unsigned(Outcome::table_hit) == Branch::table_hit);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Unit emotion set by name"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x111090u, 0x11109fu, 0x1110a3u, 0x1110b6u, 0x1110bau,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::hit_weight_arg_read) + 1u);

template<class State, class ApplyChild> struct Adapter : Port<State> {
    ApplyChild &apply_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, ApplyChild &ac)
        : Port<State>(s, c, t, {}), apply_child(ac) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    bool cmp_sentinel_and_push_esi(std::uint32_t emotion_id) {
        this->flags.minus(emotion_id, logic::emotion_none_string_id, 4);
        this->push(0x111086u, this->gp[esi]);
        return this->flags.zf;
    }

    std::uint32_t zero_esi() {
        this->gp[esi] = this->flags.logic(this->gp[esi] ^ this->gp[esi], 4);
        return this->gp[esi];
    }

    bool cmp_emotion(std::uint32_t emotion_id, std::uint32_t entry) {
        this->flags.minus(emotion_id, entry, 4);
        return this->flags.zf;
    }

    std::uint32_t inc_esi(std::uint32_t idx) {
        this->gp[esi] = this->flags.increment(idx, 4, false);
        return this->gp[esi];
    }

    bool cmp_below_count(std::uint32_t idx) {
        this->flags.minus(idx, logic::emotion_table_count, 4);
        return this->flags.sf != this->flags.of;
    }

    std::uint32_t time_arg_addr() const { return this->gp[esp] + 0xcu; }
    std::uint32_t weight_arg_addr() const { return this->gp[esp] + 0x8u; }

    void call_apply_miss(std::uint32_t blend_time) {
        this->gp[esi] = this->flags.logic(this->gp[esi] | logic::invalid_emotion_index, 4);
        this->push(0x1110acu, blend_time);
        this->call(0x1110adu, 0x1110b2u, logic::emotion_apply_target, apply_child);
        this->gp[esi] = this->pop(0x1110b2u);
        this->ret(0x1110b3u, 8u);
        this->publish(0x1110b3u);
    }

    void call_apply_hit(std::uint32_t blend_time) {
        this->push(0x1110c0u, blend_time);
        this->call(0x1110c1u, 0x1110c6u, logic::emotion_apply_target, apply_child);
        this->gp[esi] = this->pop(0x1110c6u);
        this->ret(0x1110c7u, 8u);
        this->publish(0x1110c7u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        if (a == miss_time_arg_read) this->gp[ecx] = v;
        else if (a == hit_time_arg_read) this->gp[edx] = v;
        else if (a == miss_weight_arg_read || a == hit_weight_arg_read) this->s.xmm[0] = _mm_set_ss(fp_math::f(v));
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::unit_emotion_set_by_name::run(memory, *this, this->gp[ecx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class ApplyChild>
bool bridge(State &s, Reference reference, ApplyChild apply_child) {
    return run_owner(s, 0x111080u, 0x1110c7u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, ApplyChild>(v, c, t, apply_child); });
}
} // namespace halo2::native_unit_emotion_set_by_name_detail
