#pragma once
// Boundary adapter for AC97 codec register write, 38ED90
// (native_tu15_sound_ac97_codec_write_systems.hpp).
// ABI: stdcall (uint32_t reg_index, uint16_t value) -> EAX = ready_bool (RET 8).
// Calls 0x38ECFF and performs codec action write (or normal write in ac97_output).
// HALO2_REFERENCE_SOUND_AC97_CODEC_WRITE=1 restores the translated body.
// HALO2_VERIFY_SOUND_AC97_CODEC_WRITE=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_ac97_codec_write_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_ac97_codec_write_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_ac97_codec_write;
using Access = logic::sound_ac97_codec_write::Access;
using Outcome = logic::sound_ac97_codec_write::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_AC97_CODEC_WRITE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_AC97_CODEC_WRITE"); return v; }
enum Branch : unsigned {
    codec_ready_written,
    codec_busy_skipped,
    branch_count,
};
static_assert(unsigned(Outcome::codec_busy_skipped) == Branch::codec_busy_skipped);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound AC97 codec write"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38ed99u, 0x38ed9eu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::reg_index_arg_read) + 1u);

template<class State, class WaitChild, class CodecWrite>
struct Adapter : Port<State> {
    WaitChild &wait_child;
    CodecWrite &codec_write;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, WaitChild &wc, CodecWrite &cw)
        : Port<State>(s, c, t, {}), wait_child(wc), codec_write(cw) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }

    bool call_wait_ready() {
        this->call(0x38ed90u, 0x38ed95u, logic::codec_wait_ready_target, wait_child);
        this->flags.logic(this->gp[eax] & this->gp[eax], 4);
        return !this->flags.zf;
    }

    void write_codec_reg(std::uint32_t addr, std::uint32_t val16) {
        this->at(0x38eda2u);
        codec_write(this->s, 0x38eda2u, addr, 2u, val16 & 0xffffu);
        if (this->trace) this->trace->events.push_back({1, 0x38eda2u, addr, 2u, val16 & 0xffffu});
    }

    void finish() {
        this->ret(0x38edaau, logic::stack_cleanup_bytes);
        this->publish(0x38edaau);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::value_arg_read) this->gp[ecx] = (this->gp[ecx] & ~0xffffu) | (v & 0xffffu);
        else if (a == Access::reg_index_arg_read) this->gp[edx] = v;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_ac97_codec_write::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class WaitChild, class CodecWrite>
bool bridge(State &s, Reference reference, WaitChild wait_child, CodecWrite codec_write) {
    return run_owner(s, 0x38ed90u, 0x38edaau, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, WaitChild, CodecWrite>(v, c, t, wait_child, codec_write);
        });
}
} // namespace halo2::native_sound_ac97_codec_write_detail
