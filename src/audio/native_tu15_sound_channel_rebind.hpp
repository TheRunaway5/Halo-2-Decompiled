#pragma once
// Boundary adapter for sound channel rebind helper, 12B1C0
// (native_tu15_sound_channel_rebind_systems.hpp).
// ABI: EAX = channel_datum, 4 stack args (RET 16); direct child run_129470.
// HALO2_REFERENCE_SOUND_CHANNEL_REBIND=1 restores the translated body.
// HALO2_VERIFY_SOUND_CHANNEL_REBIND=1 records the native run and replays the
// unmodified translated body against it.
#include "audio/native_tu15_sound_channel_rebind_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_channel_rebind_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_channel_rebind;
using Access = logic::sound_channel_rebind::Access;
using Outcome = logic::sound_channel_rebind::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_CHANNEL_REBIND"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_CHANNEL_REBIND"); return v; }
enum Branch : unsigned { rebound, branch_count };
static_assert(unsigned(Outcome::rebound) == Branch::rebound);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound channel rebind"}; return v; }

inline void set_low_word(std::uint32_t &reg, std::uint32_t v) {
    reg = (reg & 0xffff0000u) | (v & 0xffffu);
}

inline constexpr std::uint32_t sites[]{
    0x12b1c0u, 0x12b1c6u, 0x12b1ddu, 0x12b1e1u, 0x12b1e5u,
    0x12b1e8u, 0x12b1ecu, 0x12b1f2u, 0x12b1f7u, 0x12b1fdu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::store_chunk) + 1u);

template<class State, class Unbind> struct Adapter : Port<State> {
    Unbind &unbind_fn;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Unbind &u)
        : Port<State>(s, c, t, {}), unbind_fn(u) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    std::uint32_t compute_channel_ptr(std::uint32_t datum, std::uint32_t base) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(datum & 0xffffu, 4);
        gp[eax] = this->flags.product(gp[eax], logic::sound_channel_stride);
        gp[eax] = this->flags.plus(gp[eax], base, 4);
        gp[ecx] = gp[eax];
        return gp[ecx];
    }

    std::uint32_t call_unbind(std::uint32_t) {
        this->call(0x12b1d8u, 0x12b1ddu, logic::channel_unbind_target, unbind_fn);
        return this->gp[ecx];
    }

    std::uint32_t arg_addr(std::uint32_t off) const { return this->gp[esp] + off; }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case channels_array_ptr:
            gp[ecx] = v;
            break;
        case channels_data_base:
        case arg_sound_tag:
            gp[edx] = v;
            break;
        case arg_pitch_range:
            set_low_byte(gp[eax], v);
            break;
        case arg_permutation:
            set_low_byte(gp[edx], v);
            break;
        case arg_chunk:
            set_low_word(gp[eax], v);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_channel_rebind::rebind(memory, *this, this->gp[eax]);
        this->reached(unsigned(outcome));
        this->ret(0x12b204u, 16u);
        this->publish(0x12b204u);
    }
};

template<class State, class Reference, class Unbind>
bool bridge(State &s, Reference reference, Unbind unbind_fn) {
    return run_owner(s, 0x12b1c0u, 0x12b204u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Unbind>(v, c, t, unbind_fn); });
}
} // namespace halo2::native_sound_channel_rebind_detail
