#pragma once
// Boundary adapter for sound channel chunk unbinder, 129470
// (native_tu15_sound_channel_unbind_systems.hpp).
// ABI: ECX = channel_ptr; RET 0.
// HALO2_REFERENCE_SOUND_CHANNEL_UNBIND=1 restores the translated body.
// HALO2_VERIFY_SOUND_CHANNEL_UNBIND=1 records the native run and replays the
// unmodified translated body against it.
#include "audio/native_tu15_sound_channel_unbind_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_channel_unbind_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_channel_unbind;
using Access = logic::sound_channel_unbind::Access;
using Outcome = logic::sound_channel_unbind::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_CHANNEL_UNBIND"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_CHANNEL_UNBIND"); return v; }
enum Branch : unsigned { not_bound, unbound, branch_count };
static_assert(unsigned(Outcome::unbound) == Branch::unbound);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound channel unbind"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x129470u, 0x129479u, 0x12947cu, 0x12948au, 0x12948eu,
    0x129492u, 0x12949bu, 0x1294a5u, 0x1294a8u, 0x1294adu,
    0x1294b6u, 0x1294b9u, 0x1294bfu, 0x1294c4u, 0x1294d0u,
    0x1294d4u, 0x1294dau, 0x1294e5u, 0x1294edu, 0x1294f0u,
    0x1294f0u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::channel_flags_rmw_write) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    bool test_bound_bit(std::uint32_t flags) {
        const std::uint32_t shifted = this->flags.right(flags & 0xffu, 1u, 1, false);
        set_low_byte(this->gp[eax], shifted);
        this->flags.logic(shifted & 1u, 1);
        return !this->flags.zf;
    }

    std::uint32_t tag_offset(std::uint32_t datum) {
        auto &gp = this->gp;
        gp[edx] = this->flags.logic(datum & 0xffffu, 4);
        gp[edx] = this->flags.shift(gp[edx], 4u, 4);
        return gp[edx];
    }

    std::uint32_t add_eax_edx(std::uint32_t a, std::uint32_t b) {
        this->gp[eax] = this->flags.plus(a, b, 4);
        return this->gp[eax];
    }

    std::uint32_t add_eax_esi(std::uint32_t a, std::uint32_t b) {
        this->gp[eax] = this->flags.plus(a, b, 4);
        return this->gp[eax];
    }

    std::uint32_t mul12_offset(std::uint32_t idx) {
        this->gp[eax] = idx + idx * 2u;
        return this->gp[eax] * 4u;
    }

    std::uint32_t shl4_offset(std::uint32_t idx) {
        this->gp[eax] = this->flags.shift(idx, 4u, 4);
        return this->gp[eax];
    }

    std::uint32_t cache_entry_offset(std::uint32_t datum) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(datum & 0xffffu, 4);
        gp[eax] = this->flags.shift(gp[eax], 4u, 4);
        return gp[eax];
    }

    std::uint32_t dec_refcount(std::uint32_t refc) {
        const std::uint32_t next = this->flags.increment(refc & 0xffu, 1, true);
        set_low_byte(this->gp[edx], next);
        return next;
    }

    std::uint32_t clear_bound_bit(std::uint32_t cur_flags) {
        return this->flags.logic((cur_flags & 0xffu) & logic::channel_clear_bound_mask, 1);
    }

    void push_esi() { this->push(0x1294a4u, this->gp[esi]); }
    void pop_esi() { this->gp[esi] = this->pop(0x1294f4u); }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case channel_flags_test:
            set_low_byte(gp[eax], v);
            break;
        case channel_sound_datum:
        case sound_def_ptr:
        case sound_gestalt_ptr:
        case chunks_ptr:
        case sound_cache_array_ptr:
            gp[edx] = v;
            break;
        case tag_instances_ptr:
        case cache_datum:
            gp[eax] = v;
            break;
        case first_pitch_range:
        case first_permutation:
        case first_chunk:
            gp[eax] = logic::widen16(v);
            break;
        case channel_pr_offset:
            gp[edx] = logic::widen8(v);
            break;
        case pitch_ranges_ptr:
        case permutations_ptr:
        case cache_data_base:
            gp[esi] = v;
            break;
        case channel_perm_offset:
            gp[esi] = logic::widen8(v);
            break;
        case channel_chunk_offset:
            gp[esi] = logic::widen16(v);
            break;
        case cache_refcount_read:
            set_low_byte(gp[edx], v);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_channel_unbind::unbind(memory, *this, this->gp[ecx]);
        this->reached(unsigned(outcome));
        this->ret(0x1294f5u, 0u);
        this->publish(0x1294f5u);
    }
};

template<class State, class Reference> bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x129470u, 0x1294f5u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_channel_unbind_detail
