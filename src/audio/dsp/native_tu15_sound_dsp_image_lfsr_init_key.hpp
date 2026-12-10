#pragma once
// Boundary adapter for sound DSP image LFSR init key (38DFD2).
#include "audio/dsp/native_tu15_sound_dsp_image_lfsr_init_key_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <atomic>
#include <cstdint>

namespace halo2::native_sound_dsp_image_lfsr_init_key_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_sound_dsp_image_lfsr_init_key;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_DSP_IMAGE_LFSR_INIT_KEY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_DSP_IMAGE_LFSR_INIT_KEY"); return v; }

enum Branch : unsigned { warmed_up, branch_count };

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound DSP image LFSR init key"}; return v; }

inline constexpr std::uint32_t sites[]{ 0x38dfebu };
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::key_out_arg_read) + 1u);

template<class State, class StepChild>
struct Adapter : Port<State> {
    StepChild &step_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, StepChild &sc) : Port<State>(s, c, t, {}), step_child(sc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }

    void seed_lfsr_and_init_counter() {
        auto &gp = this->gp;
        this->push(0x38dfd2u, gp[Register::esi]);
        this->push(0x38dfd3u, 0u);
        this->push(0x38dfd5u, 0u);
        this->push(0x38dfd7u, logic::seed_hi);
        this->push(0x38dfdcu, logic::seed_lo);
        this->call(0x38dfe1u, 0x38dfe6u, logic::lfsr_step_target, step_child);
        this->push(0x38dfe6u, logic::warmup_steps);
        gp[Register::esi] = this->pop(0x38dfe8u);
    }
    void push_len_8() { this->push(0x38dfe9u, 8u); }
    void step_once(std::uint32_t out) {
        this->push(0x38dfebu, out);
        this->push(0x38dfefu, 0u);
        this->push(0x38dff1u, 0u);
        this->call(0x38dff3u, 0x38dff8u, logic::lfsr_step_target, step_child);
    }
    bool dec_counter() {
        this->gp[Register::esi] = this->flags.increment(this->gp[Register::esi], 4, true);
        return !this->flags.zf;
    }
    void epilogue_and_return() {
        this->reached(Branch::warmed_up);
        this->gp[Register::esi] = this->pop(0x38dffbu);
        this->ret(0x38dffcu, 4u);
        this->publish(0x38dffcu);
    }
    using Port<State>::read;
    template<unsigned N, class A>
    std::uint32_t read(A a, std::uint32_t addr) {
        const auto v = Port<State>::read(this->instruction(a, addr), addr, N);
        if constexpr (requires(Adapter &self) { self.loaded(a, addr, N, v); }) this->loaded(a, addr, N, v);
        return v;
    }
    template<unsigned N, class A>
    void write(A a, std::uint32_t addr, std::uint32_t val) {
        Port<State>::store(this->instruction(a, addr), addr, N, val);
    }
    void run() {
        logic::Runtime::run(*this);
    }
};

template<class State, class Reference, class StepChild>
bool bridge(State &s, Reference reference, StepChild step_child) {
    return run_owner(s, 0x38dfd2u, 0x38dffcu, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, StepChild>(v, c, t, step_child); });
}

} // namespace halo2::native_sound_dsp_image_lfsr_init_key_detail
