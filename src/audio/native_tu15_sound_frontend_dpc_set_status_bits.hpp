#pragma once
// Boundary adapter for DirectSound voice status bitmask OR helper, 38A99E
// (native_tu15_sound_frontend_dpc_set_status_bits_systems.hpp).
// ABI: fastcall (ECX = uint16* status, DX = bits) -> void, RET 0.
#include "audio/native_tu15_sound_frontend_dpc_set_status_bits_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_frontend_dpc_set_status_bits_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_frontend_dpc_set_status_bits;
using Access = logic::sound_frontend_dpc_set_status_bits::Access;
using Outcome = logic::sound_frontend_dpc_set_status_bits::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_FRONTEND_DPC_SET_STATUS_BITS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_FRONTEND_DPC_SET_STATUS_BITS"); return v; }
enum Branch : unsigned { updated, branch_count };
static_assert(unsigned(Outcome::updated) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound frontend DPC set status bits"}; return v; }

inline constexpr std::uint32_t sites[]{0x38a99eu, 0x38a99eu};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::status_rmw_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t status_addr() const { return this->gp[ecx]; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t or16_mask(std::uint32_t cur) {
        return this->flags.logic((cur & 0xffffu) | (this->gp[edx] & 0xffffu), 2);
    }
    void finish() {
        this->ret(0x38a9a1u, 0u);
        this->publish(0x38a9a1u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_frontend_dpc_set_status_bits::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x38a99eu, 0x38a9a1u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_frontend_dpc_set_status_bits_detail
