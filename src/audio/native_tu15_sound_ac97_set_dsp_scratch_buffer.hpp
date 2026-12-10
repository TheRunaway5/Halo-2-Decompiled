#pragma once
// Boundary adapter for AC97 DSP scratch buffer descriptor writer, 38F692
// (native_tu15_sound_ac97_set_dsp_scratch_buffer_systems.hpp).
// ABI: thiscall(ecx=mgr, offset, size_bytes) -> void, RET 8.
// HALO2_REFERENCE_SOUND_AC97_SET_DSP_SCRATCH_BUFFER=1 restores translated body.
// HALO2_VERIFY_SOUND_AC97_SET_DSP_SCRATCH_BUFFER=1 verifies against reference.
#include "audio/native_tu15_sound_ac97_set_dsp_scratch_buffer_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_ac97_set_dsp_scratch_buffer_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_ac97_set_dsp_scratch_buffer;
using Access = logic::sound_ac97_set_dsp_scratch_buffer::Access;
using Outcome = logic::sound_ac97_set_dsp_scratch_buffer::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_AC97_SET_DSP_SCRATCH_BUFFER"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_AC97_SET_DSP_SCRATCH_BUFFER"); return v; }
enum Branch : unsigned { configured, branch_count };
static_assert(unsigned(Outcome::configured) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound AC97 set DSP scratch buffer"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38f692u, 0x38f694u, 0x38f697u, 0x38f699u, 0x38f69du,
    0x38f6a3u, 0x38f6a5u, 0x38f6a8u, 0x38f6adu,
    0x38f6b3u, 0x38f6b5u, 0x38f6b8u, 0x38f6bau,
    0x38f6c0u, 0x38f6c2u, 0x38f6c5u, 0x38f6c9u, 0x38f6ceu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::scratch_size_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    std::uint32_t entry_mgr() const { return this->gp[ecx]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::img1_r: case Access::ring1_r: case Access::base1_r:
        case Access::img2_r: case Access::ring2_r: case Access::size_arg_r:
            this->gp[eax] = v; break;
        case Access::offset_arg_r: case Access::base2_r:
        case Access::img3_r: case Access::ring3_r: case Access::base3_r:
            this->gp[edx] = v; break;
        case Access::img4_r: case Access::ring4_r: case Access::base4_r:
            this->gp[ecx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}
    std::uint32_t make_one_eax() {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, false);
        return this->gp[eax];
    }
    std::uint32_t shr2_eax(std::uint32_t v) {
        this->gp[eax] = this->flags.right(v, 2u, 4, false);
        return this->gp[eax];
    }
    void finish() { this->ret(0x38f6d4u, 8u); this->publish(0x38f6d4u); }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::sound_ac97_set_dsp_scratch_buffer::run(memory, *this)));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x38f692u, 0x38f6d4u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_ac97_set_dsp_scratch_buffer_detail
