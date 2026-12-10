#pragma once
// Boundary adapter for D3D render-target and depth-stencil binder, 1CD10
// (native_tu15_render_target_bind_systems.hpp).
// ABI: EAX = depth_stencil, ESI = color_surface, [ESP+4] = flag_byte (RET 4); returns AL = 1.
// Dispatches 0x401C10 (fast) or 0x401950 (full).
// HALO2_REFERENCE_RENDER_TARGET_BIND=1 restores the translated body.
// HALO2_VERIFY_RENDER_TARGET_BIND=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/effects/native_tu15_render_target_bind_systems.hpp"

namespace halo2::native_render_target_bind_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_render_target_bind;
using Access = logic::render_target_bind::Access;
using Outcome = logic::render_target_bind::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RENDER_TARGET_BIND"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RENDER_TARGET_BIND"); return v; }
enum Branch : unsigned {
    already_bound,
    fast_rebind_compatible,
    full_rebind_null_surface,
    full_rebind_mismatch,
    branch_count
};
static_assert(unsigned(Outcome::full_rebind_mismatch) == Branch::full_rebind_mismatch);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Render target bind"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1cd13u, 0x1cd1cu, 0x1cd2cu, 0x1cd2eu, 0x1cd32u, 0x1cd35u,
    0x1cd3au, 0x1cd3du, 0x1cd51u, 0x1cd55u, 0x1cd5bu, 0x1cd61u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::cached_flag_write) + 1u);

template<class State, class Dispatch> struct Adapter : Port<State> {
    Dispatch &dispatch_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch_child(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void prologue(std::uint32_t depth_surface) {
        this->push(0x1cd10u, this->gp[ebx]);
        this->gp[ebx] = depth_surface;
    }

    bool cmp_equal(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        return this->flags.zf;
    }

    bool test_nonzero(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }

    void call_fast_rebind(std::uint32_t color_surface) {
        this->push(0x1cd42u, color_surface);
        this->call(0x1cd43u, 0x1cd48u, logic::fast_rebind_target,
            [&](State &st) { dispatch_child(st, logic::fast_rebind_target, 0x1cd43u, false); });
    }

    void call_full_rebind(std::uint32_t depth_surface, std::uint32_t color_surface) {
        this->push(0x1cd4au, depth_surface);
        this->push(0x1cd4bu, color_surface);
        this->call(0x1cd4cu, 0x1cd51u, logic::full_rebind_target,
            [&](State &st) { dispatch_child(st, logic::full_rebind_target, 0x1cd4cu, false); });
    }

    std::uint32_t flag_arg_addr() const { return this->gp[esp] + 8u; }

    void finish() {
        set_low_byte(this->gp[eax], 1u);
        this->gp[ebx] = this->pop(0x1cd69u);
        this->ret(0x1cd6au, logic::stack_cleanup_bytes);
        this->publish(0x1cd6au);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case cached_color_read:
            this->gp[eax] = v;
            break;
        case new_common_read:
        case new_size_read:
            this->gp[ecx] = v;
            break;
        case new_format_read:
            this->gp[edx] = v;
            break;
        case flag_arg_read:
            set_low_byte(this->gp[edx], v);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::render_target_bind::run(memory, *this, this->gp[eax], this->gp[esi]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch_child) {
    return run_owner(s, 0x1cd10u, 0x1cd6au, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>(v, c, t, dispatch_child); });
}
} // namespace halo2::native_render_target_bind_detail
