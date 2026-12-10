#pragma once
// Boundary adapter for render object category mask table initializer, 16780
// (native_tu15_render_object_init_category_masks_systems.hpp).
// ABI: void -> void, RET 0.
// HALO2_REFERENCE_RENDER_OBJECT_INIT_CATEGORY_MASKS=1 restores translated body.
// HALO2_VERIFY_RENDER_OBJECT_INIT_CATEGORY_MASKS=1 verifies against reference.
#include "rendering/renderer/native_tu15_render_object_init_category_masks_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_render_object_init_category_masks_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_render_object_init_category_masks;
using Access = logic::render_object_init_category_masks::Access;
using Outcome = logic::render_object_init_category_masks::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RENDER_OBJECT_INIT_CATEGORY_MASKS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RENDER_OBJECT_INIT_CATEGORY_MASKS"); return v; }
enum Branch : unsigned { populated_none_extra, populated_with_masks, branch_count };
static_assert(unsigned(Outcome::populated_with_masks) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Render object init category masks"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x16789u, 0x16791u, 0x16797u, 0x1679du, 0x167a3u, 0x167a9u,
    0x167afu, 0x167b5u, 0x167bbu, 0x167c1u, 0x167c7u, 0x167cdu,
    0x167d3u, 0x167d9u, 0x167dfu, 0x167e5u, 0x167ebu, 0x167f1u,
    0x167f7u, 0x167fdu,
    0x16803u, 0x16807u, 0x1680bu, 0x1680fu, 0x16813u,
    0x16817u, 0x1681cu, 0x16821u, 0x16826u, 0x1682bu,
    0x16830u, 0x16838u, 0x16840u, 0x16848u, 0x16850u,
    0x16858u, 0x16860u, 0x16868u, 0x16870u, 0x16878u,
    0x16880u, 0x16888u, 0x16890u, 0x16898u, 0x168a0u,
    0x168a8u, 0x168aeu,
    0x168c0u, 0x168c6u, 0x168c9u, 0x168d2u, 0x168e6u, 0x168e6u,
    0x168e8u, 0x168eeu, 0x168f1u, 0x168fau, 0x1690eu, 0x1690eu,
    0x16910u, 0x16916u, 0x16919u, 0x16922u, 0x16936u, 0x16936u,
    0x16938u, 0x1693eu, 0x16941u, 0x1694au, 0x1695eu, 0x1695eu,
    0x16960u, 0x16966u, 0x16969u, 0x16972u, 0x16986u, 0x16986u,
    0x16988u, 0x1698fu, 0x16995u, 0x169a7u, 0x169b7u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::ex_mask_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::b0_bit_r: case Access::b1_bit_r: case Access::b2_bit_r:
        case Access::b3_bit_r: case Access::b4_bit_r: case Access::ex_bit_r:
            this->gp[ecx] = std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(v))));
            break;
        case Access::b0_cat_r: case Access::b1_cat_r: case Access::b2_cat_r:
        case Access::b3_cat_r: case Access::b4_cat_r:
            this->gp[edx] = v & 0xffu;
            break;
        case Access::b0_ptr_r: case Access::b1_ptr_r: case Access::b2_ptr_r:
        case Access::b3_ptr_r: case Access::b4_ptr_r:
            this->gp[edx] = v;
            break;
        case Access::ex_flag_r:
            this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (v & 0xffu);
            break;
        case Access::ex_mask_r:
            this->gp[ecx] = v;
            break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void prolog() {
        this->gp[Register::esp] = this->flags.minus(this->gp[Register::esp], 0x50u, 4);
        this->push(0x16783u, this->gp[esi]);
        this->push(0x16784u, this->gp[edi]);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
    }
    void zero_edx() { this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4); }
    std::uint32_t begin_loop() {
        this->gp[eax] = logic::kDescriptorCursorStart;
        this->gp[esi] = logic::kDescriptorCount;
        return this->gp[eax];
    }
    bool test_flag(std::uint8_t fl, std::uint8_t mask) {
        this->flags.logic(fl & mask, 1);
        return !this->flags.zf;
    }
    std::uint32_t compute_table_offset(std::uint8_t, std::uint8_t) {
        this->gp[edi] = this->gp[ecx];
        this->gp[edx] = this->gp[edx] + this->gp[edx] * 4u;
        return this->gp[edx] * 4u;
    }
    std::uint32_t compute_bit_dest(std::uint32_t base_ptr) {
        this->gp[edi] = this->flags.right(this->gp[edi], 5u, 4, true);
        this->gp[edx] = base_ptr + this->gp[edi] * 4u;
        this->gp[ecx] = this->flags.logic(this->gp[ecx] & 0x1fu, 4);
        this->gp[edi] = this->flags.shift(1u, std::uint8_t(this->gp[ecx]), 4);
        return this->gp[edx];
    }
    std::uint32_t or_bit(std::uint32_t old_v) {
        return this->flags.logic(old_v | this->gp[edi], 4);
    }
    bool test_extra_flag(std::uint8_t fl) {
        this->flags.logic(fl & fl, 1);
        return !this->flags.zf;
    }
    bool check_cat_eq2(std::uint8_t cat) {
        this->flags.minus(cat, 2u, 1);
        return this->flags.zf;
    }
    std::uint32_t compute_extra_bit(std::uint8_t) {
        this->gp[edx] = this->gp[ecx];
        this->gp[ecx] = this->flags.logic(this->gp[ecx] & 0x1fu, 4);
        this->gp[edx] = this->flags.right(this->gp[edx], 5u, 4, true);
        this->gp[edi] = this->flags.shift(1u, std::uint8_t(this->gp[ecx]), 4);
        return this->gp[edx] * 4u;
    }
    std::uint32_t finalize_extra_or(std::uint32_t dst_addr, std::uint32_t old_v) {
        this->gp[edx] = dst_addr;
        this->gp[ecx] = this->flags.logic(old_v | this->gp[edi], 4);
        return this->gp[edx];
    }
    std::uint32_t extra_or_value() const { return this->gp[ecx]; }
    std::uint32_t advance_cursor() {
        this->gp[eax] = this->flags.plus(this->gp[eax], 0xcu, 4);
        this->gp[esi] = this->flags.increment(this->gp[esi], 4, true);
        return this->gp[eax];
    }
    void epilog() {
        this->gp[edi] = this->pop(0x169c3u);
        this->gp[esi] = this->pop(0x169c4u);
        this->gp[Register::esp] = this->flags.plus(this->gp[Register::esp], 0x50u, 4);
        this->ret(0x169c8u, 0u);
        this->publish(0x169c8u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::render_object_init_category_masks::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x16780u, 0x169c8u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State>(v, c, t);
        });
}
} // namespace halo2::native_render_object_init_category_masks_detail
