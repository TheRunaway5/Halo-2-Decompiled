#pragma once
// Boundary adapter for sound minimum distance scalar query, 127B20
// (native_tu15_sound_scalar_query_systems.hpp).
// ABI: EAX = sound_datum, ECX = override_ptr; direct child run_228220; returns XMM0.
// HALO2_REFERENCE_SOUND_SCALAR_QUERY=1 restores the translated body.
// HALO2_VERIFY_SOUND_SCALAR_QUERY=1 records the native run and replays the
// unmodified translated body against it.
#include "audio/native_tu15_sound_scalar_query_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_sound_scalar_query_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_scalar_query;
using Access = logic::sound_scalar_query::Access;
using Outcome = logic::sound_scalar_query::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_SCALAR_QUERY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_SCALAR_QUERY"); return v; }
enum Branch : unsigned { channel_override, class_default, gestalt_scale, branch_count };
static_assert(unsigned(Outcome::gestalt_scale) == Branch::gestalt_scale);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound scalar query"}; return v; }

inline void set_low_word(std::uint32_t &reg, std::uint32_t v) {
    reg = (reg & 0xffff0000u) | (v & 0xffffu);
}

inline constexpr std::uint32_t sites[]{
    0x127b20u, 0x127b2au, 0x127b30u, 0x127b3eu, 0x127b42u,
    0x127b48u, 0x127b53u, 0x127b59u, 0x127b5du, 0x127b66u, 0x127b69u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::scale_scalar) + 1u);

template<class State, class ClassLookup> struct Adapter : Port<State> {
    ClassLookup &class_lookup;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, ClassLookup &l)
        : Port<State>(s, c, t, {}), class_lookup(l) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    bool test_override_bit(std::uint32_t ov_flags) {
        const std::uint32_t shifted = this->flags.right(ov_flags & 0xffu, 3u, 1, false);
        set_low_byte(this->gp[edx], shifted);
        this->flags.logic(shifted & 1u, 1);
        return !this->flags.zf;
    }

    std::uint32_t tag_offset(std::uint32_t datum) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(datum & 0xffffu, 4);
        gp[eax] = this->flags.shift(gp[eax], 4u, 4);
        return gp[eax];
    }

    bool test_class_default_bit(std::uint32_t sflags) {
        this->flags.logic((sflags & 0xffu) & 8u, 1);
        return !this->flags.zf;
    }

    std::uint32_t call_sound_class_lookup() {
        this->push(0x127b4du, this->gp[edx]);
        this->call(0x127b4eu, 0x127b53u, logic::sound_class_lookup_target, class_lookup);
        return this->gp[eax];
    }

    std::uint32_t scale_offset(std::uint32_t idx) {
        this->gp[eax] = this->flags.product(idx, logic::scale_entry_stride);
        return this->gp[eax];
    }

    void load_xmm0(std::uint32_t bits) {
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(bits));
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case override_flags:
            set_low_byte(gp[edx], v);
            break;
        case tag_instances_ptr:
        case sound_gestalt_ptr:
            gp[ecx] = v;
            break;
        case sound_def_ptr:
            gp[eax] = v;
            break;
        case sound_class_byte:
            set_low_word(gp[edx], logic::widen8(v));
            break;
        case scale_index_word:
            gp[eax] = logic::widen16(v);
            break;
        case scales_base_ptr:
            gp[edx] = v;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_scalar_query::min_distance(memory, *this, this->gp[eax], this->gp[ecx]);
        this->reached(unsigned(outcome));
        const std::uint32_t exit = (outcome == Outcome::channel_override) ? 0x127b2fu
                                 : (outcome == Outcome::class_default) ? 0x127b58u
                                 : 0x127b6fu;
        this->ret(exit, 0u);
        this->publish(exit);
    }
};

template<class State, class Reference, class ClassLookup>
bool bridge(State &s, Reference reference, ClassLookup class_lookup) {
    return run_owner(s, 0x127b20u, 0x127b6fu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, ClassLookup>(v, c, t, class_lookup); });
}
} // namespace halo2::native_sound_scalar_query_detail
