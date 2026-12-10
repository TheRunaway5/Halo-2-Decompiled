#pragma once
// Boundary adapter for sound scatter-gather buffer range bind, 38BB54
// (native_tu15_sound_sg_buffer_bind_range_systems.hpp).
// ABI: ECX = SgBufferList*, [ESP+4] = start_idx, [ESP+8] = count -> RET 8.
// HALO2_REFERENCE_SOUND_SG_BUFFER_BIND_RANGE=1 restores the translated body.
// HALO2_VERIFY_SOUND_SG_BUFFER_BIND_RANGE=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_sg_buffer_bind_range_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_sg_buffer_bind_range_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_sg_buffer_bind_range;
using Access = logic::sound_sg_buffer_bind_range::Access;
using Outcome = logic::sound_sg_buffer_bind_range::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_SG_BUFFER_BIND_RANGE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_SG_BUFFER_BIND_RANGE"); return v; }
enum Branch : unsigned {
    bound_range,
    branch_count,
};
static_assert(unsigned(Outcome::bound_range) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound SG buffer bind range"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38bb54u, 0x38bb5bu, 0x38bb61u, 0x38bb63u, 0x38bb67u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::entry_count_write) + 1u);

template<class State, class ResetFlags> struct Adapter : Port<State> {
    ResetFlags &reset_flags;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, ResetFlags &rf)
        : Port<State>(s, c, t, {}), reset_flags(rf) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }
    std::uint32_t ecx_val() const { return this->gp[ecx]; }

    std::uint32_t shift_start(std::uint32_t v, std::uint32_t sh) {
        this->gp[eax] = this->flags.shift(v, sh, 4);
        return this->gp[eax];
    }
    std::uint32_t add_base(std::uint32_t off, std::uint32_t base) {
        this->gp[eax] = this->flags.plus(off, base, 4);
        return this->gp[eax];
    }
    void call_reset_flags() {
        this->call(0x38bb6au, 0x38bb6fu, 0x38a9c4u, reset_flags);
    }
    void finish(std::uint32_t pop_bytes) {
        this->ret(0x38bb6fu, pop_bytes);
        this->publish(0x38bb6fu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::arg_start_idx_read || a == Access::arg_count_read) this->gp[eax] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_sg_buffer_bind_range::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class ResetFlags>
bool bridge(State &s, Reference reference, ResetFlags reset_flags) {
    return run_owner(s, 0x38bb54u, 0x38bb6fu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, ResetFlags>(v, c, t, reset_flags); });
}
} // namespace halo2::native_sound_sg_buffer_bind_range_detail
