#pragma once
// Boundary adapter for sound scatter-gather buffer entry flag reset, 38A9C4
// (native_tu15_sound_sg_buffer_reset_flags_systems.hpp).
// ABI: ECX = SgBufferList* -> resets +0xF byte of each entry to 0x80, RET 0.
// HALO2_REFERENCE_SOUND_SG_BUFFER_RESET_FLAGS=1 restores the translated body.
// HALO2_VERIFY_SOUND_SG_BUFFER_RESET_FLAGS=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_sg_buffer_reset_flags_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_sg_buffer_reset_flags_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_sg_buffer_reset_flags;
using Access = logic::sound_sg_buffer_reset_flags::Access;
using Outcome = logic::sound_sg_buffer_reset_flags::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_SG_BUFFER_RESET_FLAGS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_SG_BUFFER_RESET_FLAGS"); return v; }
enum Branch : unsigned {
    empty_entries,
    reset_entries,
    branch_count,
};
static_assert(unsigned(Outcome::reset_entries) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound SG buffer reset flags"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38a9c8u, // count_init_read
    0x38a9ceu, // entries_ptr_read
    0x38a9d0u, // entry_flag_write
    0x38a9d9u, // count_loop_read
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::count_loop_read) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t ecx_val() const { return this->gp[ecx]; }
    std::uint32_t edx_val() const { return this->gp[edx]; }

    void zero_counters() {
        this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
    }
    bool has_entries(std::uint32_t count) {
        this->flags.minus(count, this->gp[edx], 4);
        return !this->flags.cf && !this->flags.zf;
    }
    void push_esi() { this->push(0x38a9cdu, this->gp[esi]); }
    void advance_entry(std::uint32_t stride) {
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, false);
        this->gp[edx] = this->flags.plus(this->gp[edx], stride, 4);
    }
    bool more_entries(std::uint32_t lim) {
        this->flags.minus(this->gp[eax], lim, 4);
        return this->flags.cf;
    }
    void finish_no_esi() {
        this->ret(0x38a9dfu, 0u);
        this->publish(0x38a9dfu);
    }
    void finish_with_esi() {
        this->gp[esi] = this->pop(0x38a9deu);
        this->ret(0x38a9dfu, 0u);
        this->publish(0x38a9dfu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::entries_ptr_read) this->gp[esi] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_sg_buffer_reset_flags::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x38a9c4u, 0x38a9dfu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_sg_buffer_reset_flags_detail
