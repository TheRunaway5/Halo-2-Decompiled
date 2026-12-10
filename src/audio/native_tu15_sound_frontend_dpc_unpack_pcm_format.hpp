#pragma once
// Boundary adapter for DirectSound PCM WAVEFORMATEX unpacking, 387ACE
// (native_tu15_sound_frontend_dpc_unpack_pcm_format_systems.hpp).
// ABI: stdcall (dst, src) -> void, RET 8.
#include "audio/native_tu15_sound_frontend_dpc_unpack_pcm_format_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_frontend_dpc_unpack_pcm_format_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_frontend_dpc_unpack_pcm_format;
using Access = logic::sound_frontend_dpc_unpack_pcm_format::Access;
using Outcome = logic::sound_frontend_dpc_unpack_pcm_format::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_FRONTEND_DPC_UNPACK_PCM_FORMAT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_FRONTEND_DPC_UNPACK_PCM_FORMAT"); return v; }
enum Branch : unsigned { unpacked, branch_count };
static_assert(unsigned(Outcome::unpacked) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound frontend DPC unpack PCM format"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x387aceu, 0x387ad2u, 0x387ad6u, 0x387adbu, 0x387adeu, 0x387ae1u, 0x387ae4u, 0x387ae7u, 0x387aeau, 0x387aedu, 0x387af1u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::dst_align_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::arg_dst_r) this->gp[eax] = v;
        else if (a == Access::arg_src_r || a == Access::src_align_r) this->gp[ecx] = v;
        else if (a == Access::src_channels_r || a == Access::src_bits_r) set_low_byte(this->gp[edx], v);
        else if (a == Access::src_rate_r) this->gp[edx] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish() {
        this->ret(0x387af4u, 8u);
        this->publish(0x387af4u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_frontend_dpc_unpack_pcm_format::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x387aceu, 0x387af4u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_frontend_dpc_unpack_pcm_format_detail
