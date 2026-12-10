#pragma once
// Boundary adapter for DirectSound free-block allocator constructor, 38A57D
// (native_tu15_sound_allocator_init_systems.hpp).
// ABI: ECX = this -> EAX = this (RET 0).
// HALO2_REFERENCE_SOUND_ALLOCATOR_INIT=1 restores the translated body.
// HALO2_VERIFY_SOUND_ALLOCATOR_INIT=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_allocator_init_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_allocator_init_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_allocator_init;
using Access = logic::sound_allocator_init::Access;
using Outcome = logic::sound_allocator_init::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_ALLOCATOR_INIT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_ALLOCATOR_INIT"); return v; }
enum Branch : unsigned { constructed, branch_count };
static_assert(unsigned(Outcome::constructed) == Branch::constructed);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound allocator init"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38a582u, 0x38a589u, 0x38a58fu, 0x38a594u, 0x38a597u, 0x38a59cu, 0x38a59fu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::list_b_flink_write) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    std::uint32_t setup_list_a(std::uint32_t self) {
        this->gp[eax] = self;
        this->gp[ecx] = self + offsetof(logic::SoundAllocatorLayout, list_a_flink);
        return this->gp[ecx];
    }

    std::uint32_t setup_list_b(std::uint32_t self) {
        this->gp[ecx] = self + offsetof(logic::SoundAllocatorLayout, list_b_flink);
        return this->gp[ecx];
    }

    void finish() {
        this->ret(0x38a5a1u, 0u);
        this->publish(0x38a5a1u);
    }

    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_allocator_init::run(memory, *this, this->gp[ecx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x38a57du, 0x38a5a1u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_allocator_init_detail
