#pragma once
// Boundary adapter for renderer state reset, 16AF0
// (native_tu15_renderer_state_reset_systems.hpp).
// ABI: ESI = renderer_state_ptr (RET 0).
// HALO2_REFERENCE_RENDERER_STATE_RESET=1 restores the translated body.
// HALO2_VERIFY_RENDERER_STATE_RESET=1 records the native run and replays the
// unmodified translated body against it.
#include "rendering/renderer/native_tu15_renderer_state_reset_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_renderer_state_reset_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_renderer_state_reset;
using Access = logic::renderer_state_reset::Access;
using Outcome = logic::renderer_state_reset::Outcome;
using Kept = logic::renderer_state_reset::Kept;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RENDERER_STATE_RESET"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RENDERER_STATE_RESET"); return v; }
enum Branch : unsigned { no_active_shader, released_active_shader, branch_count };
static_assert(unsigned(Outcome::released_active_shader) == Branch::released_active_shader);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Renderer state reset"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x16af0u, 0x16b06u, 0x16b0eu, 0x16b11u, 0x16b14u,
    0x16b17u, 0x16b1au, 0x16b1du, 0x16b20u, 0x16b26u,
    0x16b28u, 0x16b2bu, 0x16b31u, 0x16b39u, 0x16b3fu,
    0x16b47u, 0x16b4du, 0x16b55u, 0x16b5bu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::stage3_param_write) + 1u);

template<class State, class Dispatch> struct Adapter : Port<State> {
    Dispatch &dispatch;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    std::uint32_t save_and_zero_edi() {
        auto &gp = this->gp;
        this->push(0x16af3u, gp[edi]);
        gp[edi] = this->flags.logic(0u, 4);
        return gp[edi];
    }

    bool cmp_shader_nonzero(std::uint32_t active_shader, std::uint32_t zero_val) {
        this->flags.minus(active_shader, zero_val, 4);
        return !this->flags.zf;
    }

    void call_shader_release(std::uint32_t active_shader, Kept &kept) {
        auto &gp = this->gp;
        gp[eax] = this->flags.plus(active_shader, logic::shader_release_offset, 4);
        this->push(0x16affu, gp[eax]);
        this->push(0x16b00u, kept.state_ptr);
        auto child = [&](State &v) { dispatch(v, logic::shader_release_target, 0x16b01u, false); };
        this->call(0x16b01u, 0x16b06u, logic::shader_release_target, child);
        kept = {gp[esi], gp[edi]};
    }

    std::uint32_t set_eax_invalid() {
        this->gp[eax] = this->flags.logic(this->gp[eax] | logic::invalid_handle, 4);
        return this->gp[eax];
    }

    void close_frame() {
        this->gp[edi] = this->pop(0x16b63u);
        this->ret(0x16b64u, 0u);
        this->publish(0x16b64u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::active_shader_read) this->gp[eax] = v;
        else if (a == Access::stage_default_float_read) this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(v));
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::renderer_state_reset::reset(memory, *this, this->gp[esi]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch) {
    return run_owner(s, 0x16af0u, 0x16b64u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>(v, c, t, dispatch); });
}
} // namespace halo2::native_renderer_state_reset_detail
