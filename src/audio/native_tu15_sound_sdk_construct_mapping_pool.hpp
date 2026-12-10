#pragma once
// Boundary adapter for DirectSound SGE mapping pool constructor, 38A33A
// (native_tu15_sound_sdk_construct_mapping_pool_systems.hpp).
// ABI: thiscall (ECX = pool) -> pool*, RET 0.
#include "audio/native_tu15_sound_sdk_construct_mapping_pool_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_sdk_construct_mapping_pool_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_sdk_construct_mapping_pool;
using Access = logic::sound_sdk_construct_mapping_pool::Access;
using Outcome = logic::sound_sdk_construct_mapping_pool::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_SDK_CONSTRUCT_MAPPING_POOL"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_SDK_CONSTRUCT_MAPPING_POOL"); return v; }
enum Branch : unsigned { constructed, branch_count };
static_assert(unsigned(Outcome::constructed) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound SDK construct mapping pool"}; return v; }

inline constexpr std::uint32_t sites[]{0x38a33fu, 0x38a342u, 0x38a347u, 0x38a34du, 0x38a354u, 0x38a357u};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::free_flink_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t capture_this() { this->gp[eax] = this->gp[ecx]; return this->gp[eax]; }
    std::uint32_t set_ecx(std::uint32_t v) { this->gp[ecx] = v; return v; }
    void finish() {
        this->ret(0x38a359u, 0u);
        this->publish(0x38a359u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_sdk_construct_mapping_pool::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x38a33au, 0x38a359u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_sdk_construct_mapping_pool_detail
