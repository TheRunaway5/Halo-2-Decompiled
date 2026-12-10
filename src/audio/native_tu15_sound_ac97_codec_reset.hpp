#pragma once
// Boundary adapter for AC97 codec soft-reset command, 38EDAD
// (native_tu15_sound_ac97_codec_reset_systems.hpp).
// ABI: void(void) -> EAX = HRESULT (0 / 0x80004005) (RET 0).
// Direct call: run_38ed90.
// HALO2_REFERENCE_SOUND_AC97_CODEC_RESET=1 restores the translated body.
// HALO2_VERIFY_SOUND_AC97_CODEC_RESET=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_ac97_codec_reset_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_ac97_codec_reset_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_ac97_codec_reset;
using Access = logic::sound_ac97_codec_reset::Access;
using Outcome = logic::sound_ac97_codec_reset::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_AC97_CODEC_RESET"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_AC97_CODEC_RESET"); return v; }
enum Branch : unsigned {
    reset_succeeded,
    reset_failed,
    branch_count,
};
static_assert(unsigned(Outcome::reset_failed) == Branch::reset_failed);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound AC97 codec reset"}; return v; }

template<class State, class WriteChild> struct Adapter : Port<State> {
    WriteChild &write_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, WriteChild &wc)
        : Port<State>(s, c, t, {}), write_child(wc) {}

    std::uint32_t instruction(Access, std::uint32_t) const { return 0u; }

    bool push_esi_and_write_reset_reg() {
        auto &gp = this->gp;
        this->push(0x38edadu, gp[esi]);
        gp[esi] = this->flags.logic(gp[esi] ^ gp[esi], 4);
        this->push(0x38edb0u, gp[esi]);
        this->push(0x38edb1u, logic::reset_register_index);
        this->call(0x38edb3u, 0x38edb8u, logic::codec_write_target, write_child);
        this->flags.logic(gp[eax] & gp[eax], 4);
        return !this->flags.zf;
    }

    void set_hresult_fail() { this->gp[esi] = logic::hresult_e_fail; }

    void finish() {
        auto &gp = this->gp;
        gp[eax] = gp[esi];
        gp[esi] = this->pop(0x38edc3u);
        this->ret(0x38edc4u, 0u);
        this->publish(0x38edc4u);
    }

    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_ac97_codec_reset::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class WriteChild>
bool bridge(State &s, Reference reference, WriteChild write_child) {
    return run_owner(s, 0x38edadu, 0x38edc4u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, WriteChild>(v, c, t, write_child);
        });
}
} // namespace halo2::native_sound_ac97_codec_reset_detail
