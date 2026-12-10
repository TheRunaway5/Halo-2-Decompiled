#pragma once
// Boundary adapter for effect spawn on object marker, 179700
// (native_tu15_effect_spawn_on_marker_systems.hpp).
// ABI: EAX = object_datum, EDX = optional_location_ptr, ESI = marker_name_id,
// XMM0 = primary_scale, 5 stack args (RET 20).
// HALO2_REFERENCE_EFFECT_SPAWN_ON_MARKER=1 restores the translated body.
// HALO2_VERIFY_EFFECT_SPAWN_ON_MARKER=1 records the native run and replays the
// unmodified translated body against it.
#include "campaign/scripting/native_tu15_effect_spawn_on_marker_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_effect_spawn_on_marker_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_effect_spawn_on_marker;
using Access = logic::effect_spawn_on_marker::Access;
using Outcome = logic::effect_spawn_on_marker::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_EFFECT_SPAWN_ON_MARKER"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_EFFECT_SPAWN_ON_MARKER"); return v; }
enum Branch : unsigned { without_location_override, with_location_override, branch_count };
static_assert(unsigned(Outcome::with_location_override) == Branch::with_location_override);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Effect spawn on marker"}; return v; }

inline void set_low_word(std::uint32_t &reg, std::uint32_t v) {
    reg = (reg & 0xffff0000u) | (v & 0xffffu);
}

inline constexpr std::uint32_t sites[]{
    0x179715u, 0x179717u, 0x17971eu, 0x179722u, 0x179726u,
    0x179730u, 0x179734u, 0x179738u, 0x179744u, 0x179748u,
    0x17974cu, 0x179751u, 0x179755u, 0x179759u, 0x17975fu,
    0x179761u, 0x179764u, 0x179767u, 0x17976bu, 0x17976fu,
    0x179773u, 0x17977au, 0x179782u, 0x17978cu, 0x179790u,
    0x179796u, 0x17979fu, 0x1797adu, 0x1797b2u, 0x1797b6u,
    0x1797bcu, 0x1797dau, 0x1797deu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::desc_mode_write) + 1u);

template<class State, class Route> struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    void open_frame(std::uint32_t object_datum) {
        auto &gp = this->gp;
        gp[esp] = this->flags.minus(gp[esp], logic::stack_frame_bytes, 4);
        this->push(0x179706u, gp[ebx]);
        this->push(0x179707u, gp[edi]);
        gp[ebx] = object_datum;
    }

    std::uint32_t begin_zero_fill() {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(0u, 4);
        gp[ecx] = logic::zero_fill_dwords;
        gp[edi] = gp[esp] + 0x8u;
        return gp[edi];
    }

    std::uint32_t zero_fill_step() const {
        return (this->s.other_flags & 0x400u) ? 0xfffffffcu : 4u;
    }

    std::uint32_t esp_offset(std::uint32_t off) const { return this->gp[esp] + off; }

    std::uint32_t set_ecx_sentinel() {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] | logic::invalid_datum, 4);
        return this->gp[ecx];
    }

    std::uint32_t set_ecx_tint() {
        this->gp[ecx] = logic::default_tint_argb;
        return this->gp[ecx];
    }

    std::uint32_t or_desc_flags(std::uint32_t initial_flags) {
        this->gp[edi] = this->flags.logic(initial_flags | logic::desc_flags_or_mask, 4);
        return this->gp[edi];
    }

    bool cmp_override_nonzero(std::uint32_t loc_ptr) {
        this->flags.minus(loc_ptr, this->gp[eax], 4);
        return !this->flags.zf;
    }

    void push_marker_args_prefix(std::uint32_t marker_name_id) {
        this->push(0x179789u, 1u);
        this->push(0x17978bu, marker_name_id);
    }

    std::uint32_t xmm0_bits() const {
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0]));
    }

    void push_marker_args_finish(std::uint32_t object_datum) {
        auto &gp = this->gp;
        this->push(0x1797a3u, object_datum);
        set_low_byte(gp[ecx], this->flags.logic(0u, 1));
        gp[ebx] = gp[esp] + 0xacu;
    }

    void call_marker_query() {
        this->call_routed(route, 0x1797c0u, 0x1797c5u, logic::marker_query_target);
    }

    std::uint32_t call_location_init() {
        auto &gp = this->gp;
        gp[eax] = gp[esp] + 0x68u;
        gp[ecx] = gp[esp] + 0x100u;
        this->call_routed(route, 0x1797d0u, 0x1797d5u, logic::location_init_target);
        return gp[eax];
    }

    void push_descriptor_arg() {
        this->gp[ecx] = this->gp[esp] + 0x8u;
        this->push(0x1797d9u, this->gp[ecx]);
    }

    void call_effect_submit() {
        this->call_routed(route, 0x1797e6u, 0x1797ebu, logic::effect_submit_target);
    }

    void close_frame() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x1797ebu);
        gp[ebx] = this->pop(0x1797ecu);
        gp[esp] = this->flags.plus(gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x1797f3u, 20u);
        this->publish(0x1797f3u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case desc_flags_read:
            gp[edi] = v;
            break;
        case arg_effect_tag:
        case loc_override_word1:
        case arg_param3:
            gp[ecx] = v;
            break;
        case loc_override_word0:
            gp[eax] = v;
            break;
        case loc_override_word2:
        case arg_param4:
            gp[edx] = v;
            break;
        case arg_variant_word:
            set_low_word(gp[eax], v);
            break;
        case arg_secondary_scale:
            this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(v));
            break;
        default:
            break;
        }
    }

    void stored(Access a, std::uint32_t, std::uint32_t) {
        if (a == Access::zero_fill) {
            this->gp[edi] += zero_fill_step();
            --this->gp[ecx];
        }
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::effect_spawn_on_marker::spawn(
            memory, *this, this->gp[eax], this->gp[edx], this->gp[esi]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x179700u, 0x1797f3u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_effect_spawn_on_marker_detail
