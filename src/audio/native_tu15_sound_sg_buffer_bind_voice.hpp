#pragma once
// Boundary adapter for sound scatter-gather buffer voice bind, 38BB72
// (native_tu15_sound_sg_buffer_bind_voice_systems.hpp).
// ABI: ECX = SgBufferList*, [ESP+4] = voice_id (u16) -> calls 38BB54, RET 4.
// HALO2_REFERENCE_SOUND_SG_BUFFER_BIND_VOICE=1 restores the translated body.
// HALO2_VERIFY_SOUND_SG_BUFFER_BIND_VOICE=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_sg_buffer_bind_voice_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_sg_buffer_bind_voice_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_sg_buffer_bind_voice;
using Access = logic::sound_sg_buffer_bind_voice::Access;
using Outcome = logic::sound_sg_buffer_bind_voice::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_SG_BUFFER_BIND_VOICE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_SG_BUFFER_BIND_VOICE"); return v; }
enum Branch : unsigned {
    bound_voice,
    branch_count,
};
static_assert(unsigned(Outcome::bound_voice) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound SG buffer bind voice"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38bb72u, // arg_voice_id_read
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::arg_voice_id_read) + 1u);

template<class State, class BindRange> struct Adapter : Port<State> {
    BindRange &bind_range;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, BindRange &br)
        : Port<State>(s, c, t, {}), bind_range(br) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }

    void call_bind_range(std::uint16_t vid, std::uint32_t count, std::uint32_t bias) {
        this->gp[eax] = std::uint32_t(vid);
        this->push(0x38bb77u, count);
        this->gp[eax] = bias + this->gp[eax] * 4u;
        this->push(0x38bb80u, this->gp[eax]);
        this->call(0x38bb81u, 0x38bb86u, 0x38bb54u, bind_range);
    }
    void finish(std::uint32_t pop_bytes) {
        this->ret(0x38bb86u, pop_bytes);
        this->publish(0x38bb86u);
    }

    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_sg_buffer_bind_voice::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class BindRange>
bool bridge(State &s, Reference reference, BindRange bind_range) {
    return run_owner(s, 0x38bb72u, 0x38bb86u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, BindRange>(v, c, t, bind_range); });
}
} // namespace halo2::native_sound_sg_buffer_bind_voice_detail
