#pragma once
// Boundary adapter for sound DSP image select EP program (38F544).
#include "audio/dsp/native_tu15_sound_dsp_image_select_ep_program_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <atomic>
#include <cstdint>

namespace halo2::native_sound_dsp_image_select_ep_program_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_sound_dsp_image_select_ep_program;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_DSP_IMAGE_SELECT_EP_PROGRAM"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_DSP_IMAGE_SELECT_EP_PROGRAM"); return v; }

enum Branch : unsigned { prog0, prog1, prog2, prog3, prog4, prog5, prog_default, branch_count };

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound DSP image select EP program"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38f547u,
    0x38f5ccu, 0x38f5cfu, 0x38f5d5u, 0x38f5d8u,
    0x38f5b8u, 0x38f5bbu, 0x38f5c1u, 0x38f5c4u,
    0x38f5a4u, 0x38f5a7u, 0x38f5adu, 0x38f5b0u,
    0x38f590u, 0x38f593u, 0x38f599u, 0x38f59cu,
    0x38f57cu, 0x38f57fu, 0x38f585u, 0x38f588u,
    0x38f55du,
    0x38f56bu, 0x38f571u, 0x38f574u,
    0x38f562u, 0x38f564u, 0x38f567u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::out_sz_d_write) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access, std::uint32_t, unsigned, std::uint32_t v) { this->gp[Register::eax] = v; }

    std::uint32_t ebp_off(std::uint32_t off) const { return this->gp[Register::ebp] + off; }
    void prologue() {
        this->push(0x38f544u, this->gp[Register::ebp]);
        this->gp[Register::ebp] = this->gp[Register::esp];
    }
    bool sub_zero_is_zero(std::uint32_t id) {
        auto &gp = this->gp;
        gp[Register::ecx] = this->flags.logic(gp[Register::ecx] ^ gp[Register::ecx], 4);
        gp[Register::eax] = this->flags.minus(id, gp[Register::ecx], 4);
        return this->flags.zf;
    }
    bool dec_is_zero() {
        this->gp[Register::eax] = this->flags.increment(this->gp[Register::eax], 4, true);
        return this->flags.zf;
    }
    void mark_prog(unsigned idx) { this->reached(idx); }
    void epilogue_and_return() {
        this->gp[Register::ebp] = this->pop(0x38f5deu);
        this->ret(0x38f5dfu, 12u);
        this->publish(0x38f5dfu);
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

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x38f544u, 0x38f5dfu, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}

} // namespace halo2::native_sound_dsp_image_select_ep_program_detail
