#pragma once
// Boundary adapter for texture camera pop frame (13C00).
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/world/native_tu15_texture_camera_pop_frame_systems.hpp"
#include <array>
#include <atomic>
#include <cstdint>

namespace halo2::native_texture_camera_pop_frame_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_texture_camera_pop_frame;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_TEXTURE_CAMERA_POP_FRAME"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_TEXTURE_CAMERA_POP_FRAME"); return v; }

enum Branch : unsigned {
    stage_cleared,
    stage_kept,
    stack_underflow,
    stack_restored,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Texture camera pop frame"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x13c00u, 0x13c24u, 0x13c2au, 0x13c45u, 0x13c50u, 0x13c57u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::view_type_write) + 1u);

template<class State, class Dispatch>
struct Adapter : Port<State> {
    Dispatch &dispatch;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, unsigned, std::uint32_t v) {
        if (a == Access::stage_depth_read || a == Access::stack_top_read || a == Access::stack_top_reload)
            this->gp[Register::eax] = v;
    }

    void alloc_frame(std::uint32_t bytes) {
        this->gp[Register::esp] = this->flags.minus(this->gp[Register::esp], bytes, 4);
    }
    bool stage_exceeds_one(std::uint32_t depth) {
        this->flags.minus(depth, 1u, 4);
        return !(this->flags.zf || (this->flags.sf != this->flags.of));
    }
    void mark_stage_cleared() { this->reached(Branch::stage_cleared); }
    void mark_stage_kept() { this->reached(Branch::stage_kept); }
    void clear_stage_surface() {
        this->push(0x13c0du, 0u);
        this->push(0x13c0fu, 0x3f800000u);
        this->push(0x13c14u, 0u);
        this->push(0x13c16u, 0x80u);
        this->push(0x13c1bu, 0u);
        this->push(0x13c1du, 0u);
        this->call(0x13c1fu, 0x13c24u, logic::clear_surface_target,
                   [&](State &v) { dispatch(v, logic::clear_surface_target, 0x13c1fu, false); });
    }
    std::uint32_t decrement_top(std::uint32_t raw) {
        this->gp[Register::eax] = this->flags.increment(raw, 4, true);
        return this->gp[Register::eax];
    }
    bool top_negative() const { return this->flags.sf; }
    void mark_stack_underflow() { this->reached(Branch::stack_underflow); }
    void mark_stack_restored() { this->reached(Branch::stack_restored); }
    std::uint32_t prepare_pop_hook(std::uint32_t top) {
        auto &gp = this->gp;
        gp[Register::eax] = this->flags.product(top, logic::slot_stride);
        this->push(0x13c37u, gp[Register::ebx]);
        this->push(0x13c38u, gp[Register::esi]);
        this->push(0x13c39u, gp[Register::edi]);
        gp[Register::eax] = this->flags.plus(gp[Register::eax], logic::camera_stack_base_addr, 4);
        return gp[Register::eax];
    }
    void call_pop_hook(std::uint32_t slot_addr) {
        this->push(0x13c3fu, slot_addr);
        this->call(0x13c40u, 0x13c45u, logic::pop_camera_hook_target,
                   [&](State &v) { dispatch(v, logic::pop_camera_hook_target, 0x13c40u, false); });
    }
    std::uint32_t multiply_slot_offset(std::uint32_t top) {
        this->gp[Register::eax] = this->flags.product(top, logic::slot_stride);
        return this->gp[Register::eax];
    }
    std::uint32_t sign_extend_view(std::uint32_t word) {
        const auto ext = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(word & 0xffffu)));
        this->gp[Register::ecx] = ext;
        return ext;
    }
    void rep_movsd(std::uint32_t pc, std::uint32_t src, std::uint32_t dst, std::uint32_t count) {
        auto &gp = this->gp;
        gp[Register::esi] = src;
        gp[Register::ecx] = count;
        gp[Register::edi] = dst;
        const std::uint32_t delta = (this->s.other_flags & 1024u) ? 4294967292u : 4u;
        while (gp[Register::ecx]) {
            const auto x = this->read(pc, gp[Register::esi], 4);
            this->store(pc, gp[Register::edi], 4, x);
            gp[Register::esi] += delta;
            gp[Register::edi] += delta;
            --gp[Register::ecx];
        }
    }
    void copy_render_state(std::uint32_t src) {
        rep_movsd(0x13c6du, src, logic::active_render_state_addr, logic::render_state_dwords);
    }
    void copy_camera_block(std::uint32_t src) {
        rep_movsd(0x13c7fu, src, logic::active_camera_addr, logic::camera_dwords);
    }
    void call_rebuild_frustum_and_projection() {
        auto &gp = this->gp;
        gp[Register::esi] = gp[Register::esp] + 0xcu;
        gp[Register::eax] = logic::active_camera_addr;
        this->call(0x13c8au, 0x13c8fu, logic::compute_frustum_target,
                   [&](State &v) { v.required(0x13c8au, logic::compute_frustum_target, false); });
        gp[Register::edx] = gp[Register::esi];
        gp[Register::ebx] = logic::active_frustum_addr;
        gp[Register::esi] = logic::active_camera_addr;
        this->call(0x13c9bu, 0x13ca0u, logic::build_projection_target,
                   [&](State &v) { v.required(0x13c9bu, logic::build_projection_target, false); });
    }
    void restore_saved_regs() {
        auto &gp = this->gp;
        gp[Register::edi] = this->pop(0x13ca0u);
        gp[Register::esi] = this->pop(0x13ca1u);
        gp[Register::ebx] = this->pop(0x13ca2u);
    }
    void free_frame_and_return() {
        this->gp[Register::esp] = this->flags.plus(this->gp[Register::esp], logic::frame_bytes, 4);
        this->ret(0x13ca6u, 0u);
        this->publish(0x13ca6u);
    }
    using Port<State>::read;
    template<unsigned N, class A>
    std::uint32_t read(A a, std::uint32_t addr) {
        const auto v = Port<State>::read(this->instruction(a, addr), addr, N);
        if constexpr (requires(Adapter &self) { self.loaded(a, addr, N, v); }) this->loaded(a, addr, N, v);
        return v;
    }
    template<unsigned N, class A>
    void write(A a, std::uint32_t addr, std::uint32_t val) {
        Port<State>::store(this->instruction(a, addr), addr, N, val);
    }
    void run() {
        logic::Runtime::run(*this);
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch) {
    return run_owner(s, 0x13c00u, 0x13ca6u, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>(v, c, t, dispatch); });
}

} // namespace halo2::native_texture_camera_pop_frame_detail
