#pragma once
// Boundary adapter for AC97 DSP memory write forwarder, 38851E
// (native_tu15_sound_ac97_write_dsp_memory_systems.hpp).
// ABI: thiscall(ecx=dev, offset, size) -> forward to 38DE07, RET 8.
// HALO2_REFERENCE_SOUND_AC97_WRITE_DSP_MEMORY=1 restores translated body.
// HALO2_VERIFY_SOUND_AC97_WRITE_DSP_MEMORY=1 verifies against reference.
#include "audio/native_tu15_sound_ac97_write_dsp_memory_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_ac97_write_dsp_memory_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_ac97_write_dsp_memory;
using Access = logic::sound_ac97_write_dsp_memory::Access;
using Outcome = logic::sound_ac97_write_dsp_memory::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_AC97_WRITE_DSP_MEMORY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_AC97_WRITE_DSP_MEMORY"); return v; }
enum Branch : unsigned { forwarded, branch_count };
static_assert(unsigned(Outcome::forwarded) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound AC97 write DSP memory"}; return v; }

inline constexpr std::uint32_t sites[]{0x388521u, 0x388525u, 0x388529u};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::offset_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    std::uint32_t entry_device() const { return this->gp[ecx]; }
    std::uint32_t compute_base_ptr(std::uint32_t dev) {
        this->gp[eax] = dev + 4u;
        return this->gp[eax];
    }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::iface_r) this->gp[ecx] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}
    void push_base_ptr(std::uint32_t p) { this->push(0x388524u, p); }
    void push_size(std::uint32_t v) { this->push(0x388525u, v); }
    void push_offset(std::uint32_t v) { this->push(0x388529u, v); }
    void call_write() { this->call_routed(route, 0x38852du, 0x388532u, logic::kWriteDspTarget); }
    void finish() { this->ret(0x388532u, 8u); this->publish(0x388532u); }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::sound_ac97_write_dsp_memory::run(memory, *this)));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x38851eu, 0x388532u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_ac97_write_dsp_memory_detail
