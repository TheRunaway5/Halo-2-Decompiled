#pragma once
// Boundary adapter for sound DSP image append scratch pages (38850A).
#include "audio/dsp/native_tu15_sound_dsp_image_append_scratch_pages_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <atomic>
#include <cstdint>

namespace halo2::native_sound_dsp_image_append_scratch_pages_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_sound_dsp_image_append_scratch_pages;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_DSP_IMAGE_APPEND_SCRATCH_PAGES"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_DSP_IMAGE_APPEND_SCRATCH_PAGES"); return v; }

enum Branch : unsigned { appended, branch_count };

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound DSP image append scratch pages"}; return v; }

inline constexpr std::uint32_t sites[]{ 0x38850bu, 0x38850fu, 0x388512u };
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::arg1_read) + 1u);

template<class State, class MapChild>
struct Adapter : Port<State> {
    MapChild &map_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, MapChild &mc) : Port<State>(s, c, t, {}), map_child(mc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, unsigned, std::uint32_t v) {
        if (a == Access::scratch_tbl_read) this->gp[Register::ecx] = v;
    }

    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    std::uint32_t push_this() {
        this->push(0x38850au, this->gp[Register::ecx]);
        return this->gp[Register::ecx];
    }
    void push_arg(std::uint32_t pc, std::uint32_t v) { this->push(pc, v); }
    void call_map_and_return() {
        this->reached(Branch::appended);
        this->call(0x388516u, 0x38851bu, logic::map_pages_target, map_child);
        this->ret(0x38851bu, 8u);
        this->publish(0x38851bu);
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

template<class State, class Reference, class MapChild>
bool bridge(State &s, Reference reference, MapChild map_child) {
    return run_owner(s, 0x38850au, 0x38851bu, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, MapChild>(v, c, t, map_child); });
}

} // namespace halo2::native_sound_dsp_image_append_scratch_pages_detail
