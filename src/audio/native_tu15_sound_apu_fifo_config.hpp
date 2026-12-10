#pragma once
// Boundary adapter for sound APU FIFO/voice register configuration, 38E75B
// (native_tu15_sound_apu_fifo_config_systems.hpp).
// ABI: void(void) (RET 0).
// HALO2_REFERENCE_SOUND_APU_FIFO_CONFIG=1 restores the translated body.
// HALO2_VERIFY_SOUND_APU_FIFO_CONFIG=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_apu_fifo_config_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_apu_fifo_config_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_apu_fifo_config;
using Access = logic::sound_apu_fifo_config::Access;
using Outcome = logic::sound_apu_fifo_config::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_APU_FIFO_CONFIG"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_APU_FIFO_CONFIG"); return v; }
enum Branch : unsigned { first_init, cached_value, branch_count };
static_assert(unsigned(Outcome::cached_value) == Branch::cached_value);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound APU FIFO config"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38e75bu, 0x38e764u, 0x38e764u, 0x38e770u, 0x38e777u,
    0x38e77cu, 0x38e781u, 0x38e78bu, 0x38e794u, 0x38e79bu,
    0x38e7a0u, 0x38e7afu, 0x38e7bau, 0x38e7bfu, 0x38e7c4u, 0x38e7cau,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::reg_403c_write) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    bool test_guard_bit0(std::uint32_t b) {
        this->flags.logic((b & 0xffu) & 1u, 1);
        return !this->flags.zf;
    }

    std::uint32_t or_guard_bit0(std::uint32_t w) {
        return this->flags.logic(w | 1u, 4);
    }

    std::uint32_t set_default_limit() {
        this->gp[eax] = logic::default_voice_limit;
        return this->gp[eax];
    }

    std::uint32_t shr1_ecx(std::uint32_t limit) {
        this->gp[ecx] = this->flags.right(limit, 1u, 4, false);
        return this->gp[ecx];
    }

    std::uint32_t dec_eax(std::uint32_t limit) {
        this->gp[eax] = this->flags.increment(limit, 4, true);
        return this->gp[eax];
    }

    std::uint32_t load_ecx_600() {
        this->gp[ecx] = logic::apu_fifo_600;
        return this->gp[ecx];
    }

    std::uint32_t load_eax_100() {
        this->gp[eax] = logic::apu_fifo_100;
        return this->gp[eax];
    }

    void finish() {
        this->ret(0x38e7d4u, 0u);
        this->publish(0x38e7d4u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::voice_limit_read) this->gp[eax] = v;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_apu_fifo_config::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x38e75bu, 0x38e7d4u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_apu_fifo_config_detail
