#pragma once
// Boundary adapter for DirectSound COM GetCaps interface thunk, 38568E
// (native_tu15_sound_sdk_com_get_caps_systems.hpp).
// ABI: stdcall (iface, caps_out) -> HRESULT (adjusts non-null iface by -8, forwards to 3842B0), RET 8.
#include "audio/native_tu15_sound_sdk_com_get_caps_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_sdk_com_get_caps_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_sdk_com_get_caps;
using Access = logic::sound_sdk_com_get_caps::Access;
using Outcome = logic::sound_sdk_com_get_caps::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_SDK_COM_GET_CAPS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_SDK_COM_GET_CAPS"); return v; }
enum Branch : unsigned { forwarded, branch_count };
static_assert(unsigned(Outcome::forwarded) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound SDK COM GetCaps"}; return v; }

inline constexpr std::uint32_t sites[]{0x38568eu, 0x385692u};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::arg_caps_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::arg_iface_r) this->gp[eax] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void adjust_and_forward(std::uint32_t iface, std::uint32_t caps) {
        this->push(0x385692u, caps);
        this->gp[ecx] = iface;
        this->gp[eax] = this->flags.plus(iface, 0xfffffff8u, 4);
        this->gp[ecx] = this->flags.minus(0u, this->gp[ecx], 4);
        this->gp[ecx] = this->flags.borrow(this->gp[ecx], this->gp[ecx], 4);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] & this->gp[eax], 4);
        this->push(0x3856a1u, this->gp[ecx]);
        this->call_routed(route, 0x3856a2u, 0x3856a7u, logic::kGetCapsTarget);
    }
    void finish() {
        this->ret(0x3856a7u, 8u);
        this->publish(0x3856a7u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_sdk_com_get_caps::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x38568eu, 0x3856a7u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_sdk_com_get_caps_detail
