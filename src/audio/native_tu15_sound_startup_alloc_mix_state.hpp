#pragma once
// Boundary adapter for sound startup mix state bump allocation, 12EB50
// (native_tu15_sound_startup_alloc_mix_state_systems.hpp).
// ABI: void -> void, RET 0.
// HALO2_REFERENCE_SOUND_STARTUP_ALLOC_MIX_STATE=1 restores the translated body.
// HALO2_VERIFY_SOUND_STARTUP_ALLOC_MIX_STATE=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_startup_alloc_mix_state_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_startup_alloc_mix_state_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_startup_alloc_mix_state;
using Access = logic::sound_startup_alloc_mix_state::Access;
using Outcome = logic::sound_startup_alloc_mix_state::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_STARTUP_ALLOC_MIX_STATE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_STARTUP_ALLOC_MIX_STATE"); return v; }
enum Branch : unsigned {
    allocated,
    branch_count,
};
static_assert(unsigned(Outcome::allocated) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound startup alloc mix state"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x12eb51u, 0x12eb57u, 0x12eb72u, 0x12eb84u, 0x12eb90u, 0x12eb96u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::mix_state_ready_write) + 1u);

struct AllocResult {
    std::uint32_t aligned_ptr;
    std::uint32_t delta;
    std::uint32_t new_off;
};

template<class State, class Route> struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_val() const { return this->gp[esp]; }

    void push_ecx() {
        this->push(0x12eb50u, this->gp[ecx]);
    }
    AllocResult compute_aligned_alloc(std::uint32_t base, std::uint32_t cur_off,
                                      std::uint32_t pad, std::uint32_t mask, std::uint32_t size) {
        this->gp[ecx] = base + cur_off;
        this->push(0x12eb5fu, this->gp[esi]);
        this->gp[esi] = this->gp[ecx] + pad;
        this->gp[esi] = this->flags.logic(this->gp[esi] & mask, 4);
        this->gp[eax] = this->gp[esi];
        this->gp[eax] = this->flags.minus(this->gp[eax], this->gp[ecx], 4);
        this->gp[eax] = this->flags.plus(this->gp[eax], size, 4);
        this->push(0x12eb6fu, this->gp[edi]);
        this->gp[edx] = this->flags.plus(this->gp[edx], this->gp[eax], 4);
        return {this->gp[esi], this->gp[eax], this->gp[edx]};
    }
    void prepare_log_call(std::uint32_t arena_name, std::uint32_t tag, std::uint32_t arg_off) {
        this->push(0x12eb76u, arena_name);
        this->gp[edi] = tag;
        this->gp[eax] = this->gp[esp] + arg_off;
    }
    void call_log_alloc(std::uint32_t target) {
        this->call_routed(route, 0x12eb8au, 0x12eb8fu, target);
        this->gp[edi] = this->pop(0x12eb8fu);
    }
    void finish() {
        this->gp[esi] = this->pop(0x12eb9du);
        this->gp[ecx] = this->pop(0x12eb9eu);
        this->ret(0x12eb9fu, 0u);
        this->publish(0x12eb9fu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        if (a == arena_offset_read) this->gp[edx] = v;
        else if (a == arena_base_read) this->gp[eax] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_startup_alloc_mix_state::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x12eb50u, 0x12eb9fu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_startup_alloc_mix_state_detail
