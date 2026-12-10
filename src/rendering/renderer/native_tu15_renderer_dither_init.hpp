#pragma once
// Boundary adapter for renderer dither pattern table initializer, 1C190
// (native_tu15_renderer_dither_init_systems.hpp).
// ABI: void (RET 0); initializes 0x493AA8..0x4942A8 from 0x449248/0x44924A.
// HALO2_REFERENCE_RENDERER_DITHER_INIT=1 restores the translated body.
// HALO2_VERIFY_RENDERER_DITHER_INIT=1 records the native run and replays the
// unmodified translated body against it.
#include "rendering/renderer/native_tu15_renderer_dither_init_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_renderer_dither_init_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_renderer_dither_init;
using Access = logic::renderer_dither_init::Access;
using Outcome = logic::renderer_dither_init::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RENDERER_DITHER_INIT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RENDERER_DITHER_INIT"); return v; }
enum Branch : unsigned {
    initialized,
    level_zero_skip,
    level_populate,
    nonnegative_bit,
    negative_bit_fixup,
    branch_count
};
static_assert(unsigned(Outcome::initialized) == Branch::initialized);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Renderer dither init"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1c1a3u, 0x1c1b2u, 0x1c1c0u, 0x1c1e0u, 0x1c1e8u,
    0x1c216u, 0x1c21eu, 0x1c223u, 0x1c22eu, 0x1c234u, 0x1c23eu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::tile_col_write) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    void mark_level_zero_skip() { this->reached(Branch::level_zero_skip); }
    void mark_level_populate() { this->reached(Branch::level_populate); }

    void open_frame() {
        auto &gp = this->gp;
        gp[esp] = this->flags.minus(gp[esp], logic::stack_frame_bytes, 4);
        this->push(0x1c193u, gp[ebx]);
        this->push(0x1c194u, gp[ebp]);
        this->push(0x1c195u, gp[esi]);
        this->push(0x1c196u, gp[edi]);
    }

    std::uint32_t begin_zero_fill() {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(0u, 4);
        gp[ecx] = logic::dither_table_dwords;
        gp[edi] = logic::dither_table_base;
        return gp[edi];
    }

    std::uint32_t zero_fill_step() const {
        return (this->s.other_flags & 0x400u) ? 0xfffffffcu : 4u;
    }

    std::uint32_t init_level_loop() {
        auto &gp = this->gp;
        gp[ebp] = this->flags.logic(0u, 4);
        gp[edi] = logic::dither_table_base;
        return gp[edi];
    }

    std::uint32_t zero_tile_col() {
        this->gp[ebx] = this->flags.logic(0u, 4);
        return this->gp[ebx];
    }

    std::uint32_t tile_row_rem_slot() const { return this->gp[esp] + 0x10u; }
    std::uint32_t tile_col_slot() const { return this->gp[esp] + 0x14u; }

    void zero_sample_index() { this->gp[esi] = this->flags.logic(0u, 4); }
    std::uint32_t sample_index() const { return this->gp[esi]; }

    bool is_level_zero_skip(std::uint32_t level_ptr) {
        this->flags.minus(level_ptr, logic::dither_table_base, 4);
        return this->flags.zf || (this->flags.sf != this->flags.of);
    }

    struct BitLocation {
        std::uint32_t word_index;
        std::uint32_t bit_mask;
    };

    BitLocation compute_bit_location(std::uint32_t x_val, std::uint32_t y_val) {
        auto &gp = this->gp;
        gp[eax] = this->flags.shift(y_val, logic::row_shift, 4);
        gp[eax] = this->flags.plus(gp[eax], gp[ebx], 4);
        gp[ecx] = this->flags.plus(x_val, gp[eax], 4);
        gp[eax] = gp[ecx];
        gp[edx] = (static_cast<std::int32_t>(gp[eax]) < 0) ? 0xffffffffu : 0u;
        gp[edx] = this->flags.logic(gp[edx] & 0x1fu, 4);
        gp[eax] = this->flags.plus(gp[eax], gp[edx], 4);
        gp[eax] = this->flags.right(gp[eax], logic::row_shift, 4, true);
        gp[ecx] = this->flags.logic(gp[ecx] & 0x8000001fu, 4);
        if (this->flags.sf) {
            this->reached(Branch::negative_bit_fixup);
            gp[ecx] = this->flags.increment(gp[ecx], 4, true);
            gp[ecx] = this->flags.logic(gp[ecx] | 0xffffffe0u, 4);
            gp[ecx] = this->flags.increment(gp[ecx], 4, false);
        } else {
            this->reached(Branch::nonnegative_bit);
        }
        gp[edx] = 1u;
        gp[edx] = this->flags.shift(gp[edx], gp[ecx] & 0xffu, 4);
        return {gp[eax], gp[edx]};
    }

    struct SampleStep {
        std::uint32_t new_mask;
        bool more_samples;
    };

    SampleStep or_mask_and_advance_sample(std::uint32_t old_mask, std::uint32_t bit_mask) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.logic(old_mask | bit_mask, 4);
        gp[esi] = this->flags.increment(gp[esi], 4, false);
        this->flags.minus(gp[esi], gp[ebp], 4);
        return {gp[ecx], this->flags.sf != this->flags.of};
    }

    struct RowStep {
        std::uint32_t next_rem;
        bool more_rows;
    };

    RowStep advance_tile_row(std::uint32_t rem) {
        auto &gp = this->gp;
        gp[ebx] = this->flags.plus(gp[ebx], logic::tile_row_bit_stride, 4);
        gp[eax] = this->flags.increment(rem, 4, true);
        return {gp[eax], !this->flags.zf};
    }

    struct ColStep {
        std::uint32_t next_col;
        bool more_cols;
    };

    ColStep advance_tile_col(std::uint32_t col) {
        auto &gp = this->gp;
        gp[ebx] = this->flags.plus(col, logic::tile_col_stride, 4);
        this->flags.minus(gp[ebx], logic::tile_col_limit, 4);
        return {gp[ebx], this->flags.sf != this->flags.of};
    }

    struct LevelStep {
        std::uint32_t next_level_ptr;
        bool more_levels;
    };

    LevelStep advance_level() {
        auto &gp = this->gp;
        gp[edi] = this->flags.plus(gp[edi], logic::dither_level_stride, 4);
        gp[ebp] = this->flags.increment(gp[ebp], 4, false);
        this->flags.minus(gp[edi], logic::dither_table_last_level, 4);
        return {gp[edi], this->flags.zf || (this->flags.sf != this->flags.of)};
    }

    void close_frame() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x1c25bu);
        gp[esi] = this->pop(0x1c25cu);
        gp[ebp] = this->pop(0x1c25du);
        gp[ebx] = this->pop(0x1c25eu);
        gp[esp] = this->flags.plus(gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x1c262u, 0u);
        this->publish(0x1c262u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case sample_y_read:
            gp[eax] = logic::widen16(v);
            break;
        case sample_x_read:
            gp[ecx] = logic::widen16(v);
            break;
        case mask_word_read:
            gp[ecx] = v;
            break;
        case tile_row_rem_read:
            gp[eax] = v;
            break;
        case tile_col_read:
            gp[ebx] = v;
            break;
        default:
            break;
        }
    }

    void stored(Access a, std::uint32_t, std::uint32_t) {
        if (a == Access::zero_fill) {
            this->gp[edi] += zero_fill_step();
            --this->gp[ecx];
        }
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::renderer_dither_init::build(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference> bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x1c190u, 0x1c262u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_renderer_dither_init_detail
