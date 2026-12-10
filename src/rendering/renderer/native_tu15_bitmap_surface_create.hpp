#pragma once
// Boundary adapter for D3D bitmap surface header builder, 1CFE0
// (native_tu15_bitmap_surface_create_systems.hpp).
// ABI: ESI = BitmapSurfaceLayout* -> AL = success bool (RET 0).
// Direct call: 359D0; dispatches 158D0, 15A40, 15990.
// HALO2_REFERENCE_BITMAP_SURFACE_CREATE=1 restores the translated body.
// HALO2_VERIFY_BITMAP_SURFACE_CREATE=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/renderer/native_tu15_bitmap_surface_create_systems.hpp"

namespace halo2::native_bitmap_surface_create_detail {
using native_object_tick_detail::Trace;
using native_object_tick_detail::sx8;
using native_object_tick_detail::sx16;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_bitmap_surface_create;
using Access = logic::bitmap_surface_create::Access;
using Outcome = logic::bitmap_surface_create::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_BITMAP_SURFACE_CREATE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_BITMAP_SURFACE_CREATE"); return v; }
enum Branch : unsigned {
    device_not_ready_ok,
    created_2d_surface,
    created_3d_volume,
    created_cubemap_surface,
    branch_count,
};
static_assert(unsigned(Outcome::created_cubemap_surface) == Branch::created_cubemap_surface);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Bitmap surface create"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1cfe3u, 0x1cfe7u, 0x1cfeau, 0x1cfeeu, 0x1cff2u, 0x1cff8u, 0x1d001u, 0x1d008u, 0x1d00cu,
    0x1d013u, 0x1d01fu, 0x1d02cu, 0x1d030u, 0x1d03au, 0x1d05fu, 0x1d064u, 0x1d085u, 0x1d095u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::type0_linear_read) + 1u);

template<class State, class Dispatch, class CallMips> struct Adapter : Port<State> {
    Dispatch dispatch_child;
    CallMips call_mips;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch dc, CallMips cm)
        : Port<State>(s, c, t, {}), dispatch_child(dc), call_mips(cm) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }

    void dispatch_at(std::uint32_t target, std::uint32_t site, std::uint32_t ret_pc) {
        this->push(site, ret_pc);
        this->enter(target, [&](State &st) { dispatch_child(st, target, site, false); });
    }

    std::uint32_t sub_stack_and_get_esi() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::stack_frame_bytes, 4);
        return this->gp[esi];
    }

    void push_ebx() { this->push(0x1cfedu, this->gp[ebx]); }
    void push_ebp() { this->push(0x1cff7u, this->gp[ebp]); }

    void shift_linear_flag_and_zero_edx(std::uint32_t flags_lo) {
        auto &gp = this->gp;
        const std::uint32_t s = this->flags.right(flags_lo & 0xffu, 4u, 1, false);
        gp[eax] = (gp[eax] & ~0xffu) | (s & 0xffu);
        gp[edx] = this->flags.logic(gp[edx] ^ gp[edx], 4);
    }

    std::uint32_t mask_linear_and_push_edi() {
        auto &gp = this->gp;
        const std::uint32_t b = this->flags.logic((gp[eax] & 0xffu) & 1u, 1);
        gp[eax] = (gp[eax] & ~0xffu) | (b & 0xffu);
        this->push(0x1d007u, gp[edi]);
        return b;
    }

    std::uint32_t set_edi_d3d_header(std::uint32_t bmp) {
        this->gp[edi] = bmp + 0x50u;
        return this->gp[edi];
    }

    void push_mips_and_linear_args(std::uint32_t max_mips, std::uint32_t depth) {
        auto &gp = this->gp;
        this->push(0x1d019u, max_mips);
        this->push(0x1d01au, gp[eax]);
        const std::uint32_t d16 = sx8(depth) & 0xffffu;
        gp[eax] = (gp[eax] & ~0xffffu) | d16;
    }

    std::uint32_t call_mipmap_count(std::uint32_t h_arg) {
        auto &gp = this->gp;
        this->push(0x1d023u, gp[ebp]);
        this->push(0x1d024u, h_arg);
        gp[ecx] = gp[ebx];
        this->push(0x1d027u, 0x1d02cu);
        this->enter(0x359d0u, [&](State &st) { call_mips(st); });
        return gp[eax];
    }

    bool test_nonzero32(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }

    void finish_not_ready() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x1d0a9u);
        gp[ebp] = this->pop(0x1d0aau);
        gp[eax] = (gp[eax] & ~0xffu) | 1u;
        gp[ebx] = this->pop(0x1d0adu);
        gp[esp] = this->flags.plus(gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x1d0b1u, 0u);
        this->publish(0x1d0b1u);
    }

    int classify_bitmap_type(std::uint32_t btype) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.minus(sx16(btype), 0u, 4);
        if (this->flags.zf) return 0;
        gp[ecx] = this->flags.increment(gp[ecx], 4, true);
        return this->flags.zf ? 1 : 2;
    }

    void push_2d_args(std::uint32_t h16, std::uint32_t mips) {
        auto &gp = this->gp;
        gp[edx] = sx16(h16);
        gp[ecx] = sx16(mips);
        this->push(0x1d08du, 0u);
        this->push(0x1d08fu, gp[ecx]);
        gp[eax] = sx16(gp[ebx]);
        this->push(0x1d093u, gp[edx]);
        this->push(0x1d094u, gp[eax]);
    }

    void call_create_2d_and_finish() {
        auto &gp = this->gp;
        gp[ebx] = gp[edi];
        gp[ecx] = gp[ebp];
        dispatch_at(logic::create_2d_target, 0x1d09du, 0x1d0a2u);
        gp[edi] = this->pop(0x1d0a2u);
        gp[ebp] = this->pop(0x1d0a3u);
        gp[ebx] = this->pop(0x1d0a4u);
        gp[esp] = this->flags.plus(gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x1d0a8u, 0u);
        this->publish(0x1d0a8u);
    }

    void call_create_3d_and_finish(std::uint32_t d8, std::uint32_t h16, std::uint32_t mips) {
        auto &gp = this->gp;
        gp[ecx] = sx8(d8);
        gp[edx] = sx16(h16);
        gp[eax] = sx16(mips);
        this->push(0x1d06cu, gp[eax]);
        this->push(0x1d06du, gp[ecx]);
        gp[eax] = sx16(gp[ebx]);
        this->push(0x1d071u, gp[edx]);
        this->push(0x1d072u, gp[eax]);
        gp[ebx] = gp[edi];
        gp[eax] = gp[ebp];
        gp[ecx] = this->flags.logic(gp[ecx] ^ gp[ecx], 4);
        dispatch_at(logic::create_3d_target, 0x1d079u, 0x1d07eu);
        gp[edi] = this->pop(0x1d07eu);
        gp[ebp] = this->pop(0x1d07fu);
        gp[ebx] = this->pop(0x1d080u);
        gp[esp] = this->flags.plus(gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x1d084u, 0u);
        this->publish(0x1d084u);
    }

    void call_create_cube_and_finish(std::uint32_t mips) {
        auto &gp = this->gp;
        gp[edx] = sx16(mips);
        this->push(0x1d049u, 0u);
        gp[eax] = sx16(gp[ebx]);
        this->push(0x1d04eu, gp[edx]);
        gp[ebx] = gp[edi];
        gp[ecx] = gp[ebp];
        dispatch_at(logic::create_cube_target, 0x1d053u, 0x1d058u);
        gp[edi] = this->pop(0x1d058u);
        gp[ebp] = this->pop(0x1d059u);
        gp[ebx] = this->pop(0x1d05au);
        gp[esp] = this->flags.plus(gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x1d05eu, 0u);
        this->publish(0x1d05eu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        if (a == height_read) this->gp[edx] = (this->gp[edx] & ~0xffffu) | (v & 0xffffu);
        else if (a == flags_lo_read) this->gp[eax] = (this->gp[eax] & ~0xffu) | (v & 0xffu);
        else if (a == depth_read) this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (v & 0xffu);
        else if (a == width_read) this->gp[ebx] = (this->gp[ebx] & ~0xffffu) | (v & 0xffffu);
        else if (a == format_read) this->gp[ebp] = (this->gp[ebp] & ~0xffffu) | (v & 0xffffu);
        else if (a == max_mips_read) this->gp[edx] = (this->gp[edx] & ~0xffffu) | (v & 0xffffu);
        else if (a == local_height_arg_read) this->gp[ecx] = v;
        else if (a == d3d_ready_read) this->gp[ecx] = v;
        else if (a == type0_linear_read) this->gp[eax] = (this->gp[eax] & ~0xffu) | (v & 0xffu);
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::bitmap_surface_create::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch, class CallMips>
bool bridge(State &s, Reference reference, Dispatch dispatch_child, CallMips call_mips) {
    return run_owner(s, 0x1cfe0u, 0x1d0b1u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Dispatch, CallMips>(v, c, t, dispatch_child, call_mips);
        });
}
} // namespace halo2::native_bitmap_surface_create_detail
