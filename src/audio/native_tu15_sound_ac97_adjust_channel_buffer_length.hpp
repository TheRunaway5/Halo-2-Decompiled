#pragma once
// Boundary adapter for AC97 channel PICB remaining-samples programmer, 38EEB5
// (native_tu15_sound_ac97_adjust_channel_buffer_length_systems.hpp).
// ABI: thiscall(ecx=channel, byte_offset) -> void, RET 4.
// HALO2_REFERENCE_SOUND_AC97_ADJUST_CHANNEL_BUFFER_LENGTH=1 restores translated body.
// HALO2_VERIFY_SOUND_AC97_ADJUST_CHANNEL_BUFFER_LENGTH=1 verifies against reference.
#include "audio/native_tu15_sound_ac97_adjust_channel_buffer_length_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_ac97_adjust_channel_buffer_length_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_ac97_adjust_channel_buffer_length;
using Access = logic::sound_ac97_adjust_channel_buffer_length::Access;
using Outcome = logic::sound_ac97_adjust_channel_buffer_length::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_AC97_ADJUST_CHANNEL_BUFFER_LENGTH"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_AC97_ADJUST_CHANNEL_BUFFER_LENGTH"); return v; }
enum Branch : unsigned { adjusted, branch_count };
static_assert(unsigned(Outcome::adjusted) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound AC97 adjust channel buffer length"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38eeb5u, 0x38eeb9u, 0x38eebcu, 0x38eec1u, 0x38eec3u,
    0x38eecbu, 0x38eed4u, 0x38eedbu, 0x38eedbu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::pending_clr_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    std::uint32_t entry_channel() const { return this->gp[ecx]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::civ_r: this->gp[eax] = v & 0xffu; break;
        case Access::prd_base_r: case Access::type_r: case Access::mmio_off_r: this->gp[edx] = v; break;
        case Access::prd_len_r: this->gp[eax] = (this->gp[eax] & ~0xffffu) | (v & 0xffffu); break;
        case Access::byte_offset_r: this->gp[esi] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}
    void save_esi() { this->push(0x38eecau, this->gp[esi]); }
    std::uint16_t compute_remaining(std::uint16_t prd_len, std::uint32_t byte_off) {
        this->gp[esi] = this->flags.right(byte_off, 1u, 4, false);
        const std::uint32_t rem = this->flags.minus(prd_len, this->gp[esi] & 0xffffu, 2);
        this->gp[eax] = (this->gp[eax] & ~0xffffu) | (rem & 0xffffu);
        return std::uint16_t(rem);
    }
    std::uint32_t zero_with_and(std::uint32_t v) { return this->flags.logic(v & 0u, 4); }
    void finish() {
        this->gp[esi] = this->pop(0x38eedfu);
        this->ret(0x38eee0u, 4u);
        this->publish(0x38eee0u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::sound_ac97_adjust_channel_buffer_length::run(memory, *this)));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x38eeb5u, 0x38eee0u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_ac97_adjust_channel_buffer_length_detail
