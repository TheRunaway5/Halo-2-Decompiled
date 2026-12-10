#pragma once
// Boundary adapter for DirectSound COM object AddRef, 383DEC
// (native_tu15_sound_frontend_dpc_com_add_ref_systems.hpp).
// ABI: stdcall (void *obj) -> uint32 new_ref_count, RET 4.
#include "audio/native_tu15_sound_frontend_dpc_com_add_ref_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_frontend_dpc_com_add_ref_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_frontend_dpc_com_add_ref;
using Access = logic::sound_frontend_dpc_com_add_ref::Access;
using Outcome = logic::sound_frontend_dpc_com_add_ref::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_FRONTEND_DPC_COM_ADD_REF"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_FRONTEND_DPC_COM_ADD_REF"); return v; }
enum Branch : unsigned { incremented, branch_count };
static_assert(unsigned(Outcome::incremented) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound frontend DPC COM AddRef"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x383decu, 0x383df0u, 0x383df0u, 0x383df3u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::ref_count_ret_r) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::arg_obj_r || a == Access::ref_count_ret_r) this->gp[eax] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t increment_ref(std::uint32_t v) { return this->flags.increment(v, 4, false); }
    void finish() {
        this->ret(0x383df6u, 4u);
        this->publish(0x383df6u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_frontend_dpc_com_add_ref::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x383decu, 0x383df6u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_frontend_dpc_com_add_ref_detail
