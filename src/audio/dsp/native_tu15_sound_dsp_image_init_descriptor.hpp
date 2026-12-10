#pragma once
// Boundary adapter for sound DSP image init descriptor (388275).
#include "audio/dsp/native_tu15_sound_dsp_image_init_descriptor_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <atomic>
#include <cstdint>

namespace halo2::native_sound_dsp_image_init_descriptor_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_sound_dsp_image_init_descriptor;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_DSP_IMAGE_INIT_DESCRIPTOR"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_DSP_IMAGE_INIT_DESCRIPTOR"); return v; }

enum Branch : unsigned { constructed, branch_count };

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound DSP image init descriptor"}; return v; }

inline constexpr std::uint32_t sites[]{ 0x388279u, 0x38827cu, 0x38827fu, 0x388286u, 0x388289u, 0x388290u };
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::f1c_write) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t take_this_and_zero_ecx() {
        auto &gp = this->gp;
        gp[Register::eax] = gp[Register::ecx];
        gp[Register::ecx] = this->flags.logic(gp[Register::ecx] ^ gp[Register::ecx], 4);
        return gp[Register::eax];
    }
    void return_self() {
        this->reached(Branch::constructed);
        this->ret(0x388293u, 0u);
        this->publish(0x388293u);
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
    return run_owner(s, 0x388275u, 0x388293u, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}

} // namespace halo2::native_sound_dsp_image_init_descriptor_detail
