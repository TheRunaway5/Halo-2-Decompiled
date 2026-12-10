#pragma once
// Boundary adapter for startup no-op callback, 31D400
// (native_tu15_render_object_noop_callback_systems.hpp).
// ABI: void -> void, RET 0.
// HALO2_REFERENCE_RENDER_OBJECT_NOOP_CALLBACK=1 restores translated body.
// HALO2_VERIFY_RENDER_OBJECT_NOOP_CALLBACK=1 verifies against reference.
#include "rendering/renderer/native_tu15_render_object_noop_callback_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_render_object_noop_callback_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_render_object_noop_callback;
using Outcome = logic::render_object_noop_callback::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RENDER_OBJECT_NOOP_CALLBACK"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RENDER_OBJECT_NOOP_CALLBACK"); return v; }
enum Branch : unsigned { returned, branch_count };
static_assert(unsigned(Outcome::returned) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Render object noop callback"}; return v; }

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    void finish() {
        this->ret(0x31d400u, 0u);
        this->publish(0x31d400u);
    }

    void run() {
        const auto outcome = logic::render_object_noop_callback::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x31d400u, 0x31d400u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State>(v, c, t);
        });
}
} // namespace halo2::native_render_object_noop_callback_detail
