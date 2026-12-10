#pragma once
// Boundary adapter for DirectSound WAVEFORMATEX tag dispatcher, 387B67
// (native_tu15_sound_frontend_dpc_unpack_wave_format_systems.hpp).
// ABI: stdcall (dst, src) -> uint32 channel_mask (0 for PCM/ADPCM/unsupported), RET 8.
#include "audio/native_tu15_sound_frontend_dpc_unpack_wave_format_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_frontend_dpc_unpack_wave_format_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_frontend_dpc_unpack_wave_format;
using Access = logic::sound_frontend_dpc_unpack_wave_format::Access;
using Outcome = logic::sound_frontend_dpc_unpack_wave_format::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_FRONTEND_DPC_UNPACK_WAVE_FORMAT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_FRONTEND_DPC_UNPACK_WAVE_FORMAT"); return v; }
enum Branch : unsigned { pcm_format, adpcm_format, extensible_format, unsupported_format, branch_count };
static_assert(unsigned(Outcome::unsupported_format) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound frontend DPC unpack wave format"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x387b67u, 0x387b6bu, 0x387b9bu, 0x387b8fu, 0x387b81u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::dst_ext_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::arg_src_r) this->gp[ecx] = v;
        else if (a == Access::format_tag_r) this->gp[eax] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void prolog() {
        this->push(0x387b6eu, this->gp[esi]);
        this->gp[esi] = this->flags.logic(this->gp[esi] ^ this->gp[esi], 4);
    }
    bool dec_is_pcm(std::uint32_t tag) {
        this->gp[eax] = this->flags.increment(tag, 4, true);
        return this->flags.zf;
    }
    bool sub_is_adpcm() {
        this->gp[eax] = this->flags.minus(this->gp[eax], 0x68u, 4);
        return this->flags.zf;
    }
    bool sub_is_extensible() {
        this->gp[eax] = this->flags.minus(this->gp[eax], 0xff95u, 4);
        return this->flags.zf;
    }
    void push_src(std::uint32_t pc, std::uint32_t src) { this->push(pc, src); }
    void call_pcm(std::uint32_t dst) {
        this->push(0x387b9bu, dst);
        this->call_routed(route, 0x387b9fu, 0x387ba4u, logic::kUnpackPcmTarget);
    }
    void call_adpcm(std::uint32_t dst) {
        this->push(0x387b8fu, dst);
        this->call_routed(route, 0x387b93u, 0x387b98u, logic::kUnpackAdpcmTarget);
    }
    void call_extensible(std::uint32_t dst) {
        this->push(0x387b81u, dst);
        this->call_routed(route, 0x387b85u, 0x387b8au, logic::kUnpackExtensibleTarget);
        this->gp[esi] = this->gp[eax];
    }
    void finish() {
        this->gp[eax] = this->gp[esi];
        this->gp[esi] = this->pop(0x387ba6u);
        this->ret(0x387ba7u, 8u);
        this->publish(0x387ba7u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_frontend_dpc_unpack_wave_format::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x387b67u, 0x387ba7u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_frontend_dpc_unpack_wave_format_detail
