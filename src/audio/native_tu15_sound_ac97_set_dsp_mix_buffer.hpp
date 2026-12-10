#pragma once
// Boundary adapter for AC97 DSP mix buffer descriptor writer, 38F66A
// (native_tu15_sound_ac97_set_dsp_mix_buffer_systems.hpp).
// ABI: thiscall(ecx=mgr, offset, size_bytes) -> void, RET 8.
// HALO2_REFERENCE_SOUND_AC97_SET_DSP_MIX_BUFFER=1 restores translated body.
// HALO2_VERIFY_SOUND_AC97_SET_DSP_MIX_BUFFER=1 verifies against reference.
#include "audio/native_tu15_sound_ac97_set_dsp_mix_buffer_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_ac97_set_dsp_mix_buffer_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_ac97_set_dsp_mix_buffer;
using Access = logic::sound_ac97_set_dsp_mix_buffer::Access;
using Outcome = logic::sound_ac97_set_dsp_mix_buffer::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_AC97_SET_DSP_MIX_BUFFER"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_AC97_SET_DSP_MIX_BUFFER"); return v; }
enum Branch : unsigned { configured, branch_count };
static_assert(unsigned(Outcome::configured) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound AC97 set DSP mix buffer"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38f66au, 0x38f66cu, 0x38f66fu, 0x38f671u, 0x38f675u,
    0x38f67bu, 0x38f67du, 0x38f680u, 0x38f684u, 0x38f689u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::mix_size_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    std::uint32_t entry_mgr() const { return this->gp[ecx]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::img1_r: case Access::ring1_r: case Access::base1_r: case Access::size_arg_r:
            this->gp[eax] = v; break;
        case Access::offset_arg_r: this->gp[edx] = v; break;
        case Access::img2_r: case Access::ring2_r: case Access::base2_r:
            this->gp[ecx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}
    std::uint32_t shr2_eax(std::uint32_t v) {
        this->gp[eax] = this->flags.right(v, 2u, 4, false);
        return this->gp[eax];
    }
    void finish() { this->ret(0x38f68fu, 8u); this->publish(0x38f68fu); }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::sound_ac97_set_dsp_mix_buffer::run(memory, *this)));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x38f66au, 0x38f68fu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_ac97_set_dsp_mix_buffer_detail
