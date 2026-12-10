#pragma once
// Boundary adapter for bitmap descriptor & pixel allocator, 1383C0
// (native_tu15_bitmap_data_allocate_systems.hpp).
// ABI: AX = width, stdcall (height, mips, format, flags) -> EAX = BitmapDataLayout* (RET 16).
// Direct call: 33B3AC; dispatches 2DBC2E, 138F70.
// HALO2_REFERENCE_BITMAP_DATA_ALLOCATE=1 restores the translated body.
// HALO2_VERIFY_BITMAP_DATA_ALLOCATE=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/renderer/native_tu15_bitmap_data_allocate_systems.hpp"

namespace halo2::native_bitmap_data_allocate_detail {
using native_object_tick_detail::Trace;
using native_object_tick_detail::sx16;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_bitmap_data_allocate;
using Access = logic::bitmap_data_allocate::Access;
using Outcome = logic::bitmap_data_allocate::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_BITMAP_DATA_ALLOCATE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_BITMAP_DATA_ALLOCATE"); return v; }
enum Branch : unsigned {
    header_alloc_failed,
    skip_pixels_pow2_uncomp,
    pixels_allocated_dxt,
    pixels_allocated_palettized,
    pixel_alloc_failed_non_pow2,
    backward_zero_fill,
    branch_count,
};
static_assert(unsigned(Outcome::backward_zero_fill) == Branch::backward_zero_fill);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Bitmap data allocate"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1383c2u, 0x1383eeu, 0x1383fdu, 0x1383ffu, 0x138404u, 0x138408u, 0x13840fu,
    0x138413u, 0x138423u, 0x138429u, 0x13842du, 0x138431u, 0x138435u, 0x138448u,
    0x138458u, 0x138458u, 0x138462u, 0x138462u, 0x13846cu, 0x138496u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::field_pixels_alloc_write) + 1u);

template<class State, class Dispatch, class CallAlloc> struct Adapter : Port<State> {
    Dispatch dispatch_child;
    CallAlloc call_alloc;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch dc, CallAlloc ca)
        : Port<State>(s, c, t, {}), dispatch_child(dc), call_alloc(ca) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }
    bool direction_backward() const { return (this->s.other_flags & 1024u) != 0u; }
    bool last_zf() const { return this->flags.zf; }

    void dispatch_at(std::uint32_t target, std::uint32_t site, std::uint32_t ret_pc) {
        this->push(site, ret_pc);
        this->enter(target, [&](State &st) { dispatch_child(st, target, site, false); });
    }

    void push_ebx_ebp() {
        this->push(0x1383c0u, this->gp[ebx]);
        this->push(0x1383c1u, this->gp[ebp]);
    }

    std::uint32_t alloc_header_struct(std::uint32_t) {
        auto &gp = this->gp;
        this->push(0x1383c7u, gp[esi]);
        this->push(0x1383c8u, logic::alloc_alignment);
        this->push(0x1383cau, logic::alloc_flags);
        this->push(0x1383cfu, logic::bitmap_struct_bytes);
        this->push(0x1383d1u, 0u);
        gp[ebx] = (gp[ebx] & ~0xffffu) | (gp[eax] & 0xffffu);
        this->push(0x1383d6u, 0x1383dbu);
        this->enter(0x33b3acu, [&](State &st) { call_alloc(st); });
        gp[esi] = gp[eax];
        return gp[esi];
    }

    bool test_nonnull_esi(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }

    void call_fail_log_and_finish_null() {
        dispatch_at(logic::alloc_fail_log_target, 0x1383e1u, 0x1383e6u);
        auto &gp = this->gp;
        gp[eax] = gp[esi];
        gp[esi] = this->pop(0x1383e8u);
        gp[ebp] = this->pop(0x1383e9u);
        gp[ebx] = this->pop(0x1383eau);
        this->ret(0x1383ebu, logic::stack_cleanup_bytes);
        this->publish(0x1383ebu);
    }

    std::uint32_t begin_struct_zero(std::uint32_t bmp) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(gp[eax] ^ gp[eax], 4);
        this->push(0x1383f5u, gp[edi]);
        gp[ecx] = logic::bitmap_struct_dwords;
        gp[edi] = bmp;
        return bmp;
    }

    void step_stosd(std::uint32_t next_edi, std::uint32_t rem) {
        this->gp[edi] = next_edi;
        this->gp[ecx] = rem;
    }

    std::uint32_t widen_width_ecx() {
        this->gp[ecx] = sx16(this->gp[ebx]);
        return this->gp[ebx] & 0xffffu;
    }

    std::uint32_t or_base_flag_and_test_width_pow2(std::uint32_t flags_in) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(flags_in | logic::base_bitmap_flag, 4);
        gp[ebx] = gp[ecx] - 1u;
        this->flags.logic(gp[ecx] & gp[ebx], 4);
        return gp[eax];
    }

    bool test_height_pow2(std::uint32_t) {
        auto &gp = this->gp;
        gp[ecx] = sx16(gp[ebp]);
        gp[ebx] = gp[ecx] - 1u;
        this->flags.logic(gp[ecx] & gp[ebx], 4);
        return this->flags.zf;
    }

    std::uint32_t or_pow2_flag() {
        this->gp[eax] = this->flags.logic(this->gp[eax] | 1u, 4);
        return this->gp[eax];
    }

    bool is_dxt_format(std::uint32_t fmt) {
        this->flags.minus(fmt & 0xffffu, logic::dxt_format_min, 2);
        if (this->flags.sf != this->flags.of) return false;
        this->flags.minus(fmt & 0xffffu, logic::dxt_format_max, 2);
        return this->flags.zf || (this->flags.sf != this->flags.of);
    }

    bool is_palettized_format(std::uint32_t fmt) {
        this->flags.minus(fmt & 0xffffu, logic::palettized_format, 2);
        return this->flags.zf;
    }

    std::uint32_t or_flag_byte(std::uint32_t cur_lo, std::uint32_t bit) {
        return this->flags.logic((cur_lo & 0xffu) | bit, 1) & 0xffu;
    }

    bool test_skip_pixels_flag(std::uint32_t flags_in) {
        this->flags.logic(flags_in & logic::skip_pixels_flag_bit, 4);
        return !this->flags.zf;
    }

    void set_eax_bmp(std::uint32_t bmp) { this->gp[eax] = bmp; }

    std::uint32_t alloc_pixel_buffer() {
        auto &gp = this->gp;
        dispatch_at(logic::pixel_size_target, 0x138477u, 0x13847cu);
        this->push(0x13847cu, logic::alloc_alignment);
        this->push(0x13847eu, logic::alloc_flags);
        this->push(0x138483u, gp[eax]);
        this->push(0x138484u, 0u);
        this->push(0x138486u, 0x13848bu);
        this->enter(0x33b3acu, [&](State &st) { call_alloc(st); });
        gp[edi] = gp[eax];
        return gp[edi];
    }

    bool test_nonnull_edi(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }

    void call_fail_log_pixels() {
        dispatch_at(logic::alloc_fail_log_target, 0x138491u, 0x138496u);
    }

    void finish_allocated() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x13849bu);
        gp[esi] = this->pop(0x13849cu);
        gp[ebp] = this->pop(0x13849du);
        gp[ebx] = this->pop(0x13849eu);
        this->ret(0x13849fu, logic::stack_cleanup_bytes);
        this->publish(0x13849fu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        if (a == arg_height_read) this->gp[ebp] = (this->gp[ebp] & ~0xffffu) | (v & 0xffffu);
        else if (a == arg_format_read) this->gp[edx] = (this->gp[edx] & ~0xffffu) | (v & 0xffffu);
        else if (a == arg_mips_read) this->gp[ecx] = (this->gp[ecx] & ~0xffffu) | (v & 0xffffu);
        else if (a == arg_flags_read) this->gp[edi] = v;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::bitmap_data_allocate::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch, class CallAlloc>
bool bridge(State &s, Reference reference, Dispatch dispatch_child, CallAlloc call_alloc) {
    return run_owner(s, 0x1383c0u, 0x13849fu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Dispatch, CallAlloc>(v, c, t, dispatch_child, call_alloc);
        });
}
} // namespace halo2::native_bitmap_data_allocate_detail
