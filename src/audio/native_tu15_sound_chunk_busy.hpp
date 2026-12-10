#pragma once
// Boundary adapter for sound cache chunk busy/in-use predicate, 21F3B0
// (native_tu15_sound_chunk_busy_systems.hpp).
// ABI: [ESP+4]=chunk_datum (RET 4); returns bool in AL.
// HALO2_REFERENCE_SOUND_CHUNK_BUSY=1 restores the translated body.
// HALO2_VERIFY_SOUND_CHUNK_BUSY=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_chunk_busy_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_chunk_busy_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_chunk_busy;
using Access = logic::sound_chunk_busy::Access;
using Outcome = logic::sound_chunk_busy::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_CHUNK_BUSY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_CHUNK_BUSY"); return v; }
enum Branch : unsigned {
    pinned_nonzero,
    pending_nonzero,
    ready_available,
    not_ready_busy,
    branch_count
};
static_assert(unsigned(Outcome::not_ready_busy) == Branch::not_ready_busy);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound chunk busy"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x21f3b0u, 0x21f3b4u, 0x21f3b9u, 0x21f3c5u, 0x21f3cfu, 0x21f3d6u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::ready_flag_read) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }
    std::uint32_t esp_offset(std::uint32_t off) const { return this->gp[esp] + off; }

    std::uint32_t compute_slot_offset(std::uint32_t datum) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.logic(datum & 0xffffu, 4);
        gp[ecx] = this->flags.shift(gp[ecx], logic::entry_stride_shift, 4);
        return gp[ecx];
    }

    std::uint32_t add_entry_base(std::uint32_t slot_off, std::uint32_t data) {
        this->gp[ecx] = this->flags.plus(slot_off, data, 4);
        return this->gp[ecx];
    }

    bool test_byte_nonzero(std::uint32_t b) {
        const std::uint32_t v = b & 0xffu;
        this->flags.logic(v & v, 1);
        return !this->flags.zf;
    }

    bool clear_al_and_test_ready(std::uint32_t ready) {
        set_low_byte(this->gp[eax], this->flags.logic(0u, 1));
        const std::uint32_t dl = ready & 0xffu;
        this->flags.logic(dl & dl, 1);
        return !this->flags.zf;
    }

    void return_zero() {
        this->ret(0x21f3e1u, logic::stack_cleanup_bytes);
        this->publish(0x21f3e1u);
    }

    void return_one() {
        set_low_byte(this->gp[eax], 1u);
        this->ret(0x21f3e1u, logic::stack_cleanup_bytes);
        this->publish(0x21f3e1u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case datum_arg_read: gp[ecx] = v; break;
        case chunk_array_ptr: gp[eax] = v; break;
        case chunk_data_ptr: gp[edx] = v; break;
        case pin_count_read:
        case pending_flag_read:
            set_low_byte(gp[eax], v);
            break;
        case ready_flag_read:
            set_low_byte(gp[edx], v);
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_chunk_busy::check(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x21f3b0u, 0x21f3e1u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_chunk_busy_detail
