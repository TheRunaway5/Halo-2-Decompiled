#pragma once
// Boundary adapter for sound DSP image free pool (3879B3).
#include "audio/dsp/native_tu15_sound_dsp_image_free_pool_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <atomic>
#include <cstdint>

namespace halo2::native_sound_dsp_image_free_pool_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_sound_dsp_image_free_pool;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_DSP_IMAGE_FREE_POOL"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_DSP_IMAGE_FREE_POOL"); return v; }

enum Branch : unsigned { freed, branch_count };

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound DSP image free pool"}; return v; }

inline constexpr std::uint32_t sites[]{ 0x3879b3u, 0x3879b7u, 0x3879bdu, 0x3879c3u, 0x3879c3u, 0x3879c5u };
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::free_fn_read) + 1u);

template<class State, class Dispatch>
struct Adapter : Port<State> {
    Dispatch &dispatch;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d) : Port<State>(s, c, t, {}), dispatch(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, unsigned, std::uint32_t v) {
        if (a == Access::counter_ptr_read) this->gp[Register::ecx] = v;
    }

    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    void push_arg(std::uint32_t v) { this->push(0x3879b3u, v); }
    std::uint32_t call_query_size(std::uint32_t fn) {
        this->call(0x3879b7u, 0x3879bdu, fn, [&](State &v) { dispatch(v, fn, 0x3879b7u, false); });
        return this->gp[Register::eax];
    }
    std::uint32_t sub_bytes(std::uint32_t cur, std::uint32_t freed) { return this->flags.minus(cur, freed, 4); }
    void tail_call_free(std::uint32_t fn) {
        this->reached(Branch::freed);
        this->at(0x3879c5u);
        this->enter(fn, [&](State &v) { dispatch(v, fn, 0x3879c5u, true); });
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

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch) {
    return run_owner(s, 0x3879b3u, 0x3879c5u, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>(v, c, t, dispatch); });
}

} // namespace halo2::native_sound_dsp_image_free_pool_detail
