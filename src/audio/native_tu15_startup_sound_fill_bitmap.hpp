#pragma once
// Boundary adapter for startup sound bitmap fill helper, 12DAD0
// (native_tu15_startup_sound_fill_bitmap_systems.hpp).
// ABI: al=fill_byte, ecx=bit_count, edx=dest -> void, RET 0.
// HALO2_REFERENCE_STARTUP_SOUND_FILL_BITMAP=1 restores the translated body.
// HALO2_VERIFY_STARTUP_SOUND_FILL_BITMAP=1 records and replays against reference.
#include "audio/native_tu15_startup_sound_fill_bitmap_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_startup_sound_fill_bitmap_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_startup_sound_fill_bitmap;
using Access = logic::startup_sound_fill_bitmap::Access;
using Outcome = logic::startup_sound_fill_bitmap::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_STARTUP_SOUND_FILL_BITMAP"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_STARTUP_SOUND_FILL_BITMAP"); return v; }
enum Branch : unsigned { empty_bitmap, filled_bitmap, branch_count };
static_assert(unsigned(Outcome::filled_bitmap) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Startup sound fill bitmap"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x12daf1u, 0x12daf8u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::byte_fill_write) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    bool df_set() const { return (this->s.other_flags & 0x400u) != 0u; }

    void prepare_fill(std::uint32_t &dest, std::uint32_t &fill_dword, std::uint32_t &dwords, std::uint32_t &total_bytes) {
        const std::uint32_t fill_byte = this->gp[eax] & 0xffu;
        this->gp[eax] = fill_byte;
        this->push(0x12dad3u, this->gp[ebx]);
        this->gp[ebx] = (this->gp[ebx] & ~0xffu) | fill_byte;
        this->gp[ebx] = (this->gp[ebx] & ~0xff00u) | (fill_byte << 8u);
        this->gp[ecx] = this->flags.plus(this->gp[ecx], 0x1fu, 4);
        this->gp[ecx] = this->flags.right(this->gp[ecx], 5u, 4, true);
        this->gp[ecx] = this->flags.shift(this->gp[ecx], 2u, 4);
        this->push(0x12dae1u, this->gp[edi]);
        this->gp[edi] = this->gp[edx];
        this->gp[edx] = this->gp[ecx];
        this->gp[eax] = this->gp[ebx];
        this->gp[eax] = this->flags.shift(this->gp[eax], 0x10u, 4);
        this->gp[eax] = (this->gp[eax] & ~0xffffu) | (this->gp[ebx] & 0xffffu);
        this->gp[ecx] = this->flags.right(this->gp[ecx], 2u, 4, false);
        dest = this->gp[edi];
        fill_dword = this->gp[eax];
        dwords = this->gp[ecx];
        total_bytes = this->gp[edx];
    }
    std::uint32_t step_stosd(std::uint32_t dest, std::uint32_t step) {
        this->gp[edi] = dest + step;
        --this->gp[ecx];
        return this->gp[edi];
    }
    std::uint32_t compute_tail_bytes(std::uint32_t total_bytes) {
        this->gp[ecx] = this->flags.logic(total_bytes & 3u, 4);
        return this->gp[ecx];
    }
    std::uint32_t step_stosb(std::uint32_t dest, std::uint32_t step) {
        this->gp[edi] = dest + step;
        --this->gp[ecx];
        return this->gp[edi];
    }
    void finish() {
        this->gp[edi] = this->pop(0x12dafau);
        this->gp[ebx] = this->pop(0x12dafbu);
        this->ret(0x12dafcu, 0u);
        this->publish(0x12dafcu);
    }

    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::startup_sound_fill_bitmap::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x12dad0u, 0x12dafcu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State>(v, c, t);
        });
}
} // namespace halo2::native_startup_sound_fill_bitmap_detail
