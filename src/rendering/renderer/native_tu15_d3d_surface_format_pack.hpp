#pragma once
// Boundary adapter for Xbox D3D surface format descriptor packer, 1D6D0
// (native_tu15_d3d_surface_format_pack_systems.hpp).
// ABI: EAX = hi, CL = variant_flag, DL = is_linear, stdcall (uint32_t width, uint32_t height) -> EAX (RET 8).
// HALO2_REFERENCE_D3D_SURFACE_FORMAT_PACK=1 restores the translated body.
// HALO2_VERIFY_D3D_SURFACE_FORMAT_PACK=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/renderer/native_tu15_d3d_surface_format_pack_systems.hpp"

namespace halo2::native_d3d_surface_format_pack_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_d3d_surface_format_pack;
using Access = logic::d3d_surface_format_pack::Access;
using Outcome = logic::d3d_surface_format_pack::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_D3D_SURFACE_FORMAT_PACK"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_D3D_SURFACE_FORMAT_PACK"); return v; }
enum Branch : unsigned {
    linear_format,
    swizzled_small,
    swizzled_scaled_w_only,
    swizzled_scaled_h_only,
    swizzled_scaled_both,
    branch_count,
};
static_assert(unsigned(Outcome::swizzled_scaled_both) == Branch::swizzled_scaled_both);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"D3D surface format pack"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1d6d3u, 0x1d6d8u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::width_arg_read) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }

    bool test_linear_and_push_ebx() {
        const std::uint32_t dl = this->gp[edx] & 0xffu;
        this->flags.logic(dl & dl, 1);
        this->push(0x1d6d2u, this->gp[ebx]);
        return !this->flags.zf;
    }

    void push_edi() { this->push(0x1d6d7u, this->gp[edi]); }

    void compute_linear_fmt_byte() {
        auto &gp = this->gp;
        set_low_byte(gp[ecx], this->flags.minus(0u, gp[ecx] & 0xffu, 1));
        gp[ecx] = this->flags.borrow(gp[ecx], gp[ecx], 4);
        gp[ecx] = this->flags.logic(gp[ecx] & logic::linear_variant_delta, 4);
        gp[ecx] = this->flags.plus(gp[ecx], logic::linear_base_format, 4);
    }

    void compute_swizzled_fmt_byte() {
        auto &gp = this->gp;
        set_low_byte(gp[ecx], this->flags.minus(0u, gp[ecx] & 0xffu, 1));
        gp[ecx] = this->flags.borrow(gp[ecx], gp[ecx], 4);
        gp[ecx] = this->flags.logic(gp[ecx] & logic::swizzled_variant_delta, 4);
        gp[ecx] = this->flags.plus(gp[ecx], logic::swizzled_base_format, 4);
    }

    void pack_base_format() {
        auto &gp = this->gp;
        gp[eax] = this->flags.shift(gp[eax], 8u, 4);
        gp[eax] = this->flags.logic(gp[eax] | gp[ecx], 4);
        gp[eax] = this->flags.shift(gp[eax], 8u, 4);
        gp[eax] = this->flags.logic(gp[eax] | logic::surface_descriptor_low_byte, 4);
    }

    bool retest_linear() {
        const std::uint32_t dl = this->gp[edx] & 0xffu;
        this->flags.logic(dl & dl, 1);
        return !this->flags.zf;
    }

    void finish_linear() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x1d73eu);
        gp[ebx] = this->pop(0x1d73fu);
        this->ret(0x1d740u, logic::stack_cleanup_bytes);
        this->publish(0x1d740u);
    }

    bool begin_swizzle_dim_log2(std::uint32_t width) {
        auto &gp = this->gp;
        this->flags.minus(width, 2u, 4);
        this->push(0x1d706u, gp[esi]);
        gp[esi] = 1u;
        gp[edx] = gp[esi];
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }

    void compute_log2_width(std::uint32_t width) {
        auto &gp = this->gp;
        this->push(0x1d710u, gp[ebp]);
        for (;;) {
            gp[esi] = this->flags.increment(gp[esi], 4, false);
            gp[ebp] = 1u;
            gp[ecx] = gp[esi];
            gp[ebp] = this->flags.shift(gp[ebp], gp[ecx] & 0xffu, 4);
            this->flags.minus(gp[ebp], width, 4);
            if (this->flags.sf == this->flags.of) break;
        }
        gp[ebp] = this->pop(0x1d71fu);
    }

    bool needs_log2_height(std::uint32_t height) {
        this->flags.minus(height, 2u, 4);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }

    void compute_log2_height(std::uint32_t height) {
        auto &gp = this->gp;
        for (;;) {
            gp[edx] = this->flags.increment(gp[edx], 4, false);
            gp[edi] = 1u;
            gp[ecx] = gp[edx];
            gp[edi] = this->flags.shift(gp[edi], gp[ecx] & 0xffu, 4);
            this->flags.minus(gp[edi], height, 4);
            if (this->flags.sf == this->flags.of) break;
        }
    }

    void finish_swizzled() {
        auto &gp = this->gp;
        gp[edx] = this->flags.shift(gp[edx], 4u, 4);
        gp[edx] = this->flags.logic(gp[edx] | gp[esi], 4);
        gp[edx] = this->flags.shift(gp[edx], 0x14u, 4);
        gp[eax] = this->flags.logic(gp[eax] | gp[edx], 4);
        gp[esi] = this->pop(0x1d73du);
        gp[edi] = this->pop(0x1d73eu);
        gp[ebx] = this->pop(0x1d73fu);
        this->ret(0x1d740u, logic::stack_cleanup_bytes);
        this->publish(0x1d740u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::height_arg_read) this->gp[ebx] = v;
        else if (a == Access::width_arg_read) this->gp[edi] = v;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::d3d_surface_format_pack::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x1d6d0u, 0x1d740u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_d3d_surface_format_pack_detail
