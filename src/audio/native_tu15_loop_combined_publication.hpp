#pragma once
// Boundary adapter for looping sound combined speaker gains publication, 2216D0
// (native_tu15_loop_combined_publication_systems.hpp).
// ABI: stdcall (datum, tag_datum, arg3, out_packet) -> AL = published (RET 16).
// Calls direct run_220200 and run_127cf0.
// HALO2_REFERENCE_LOOP_COMBINED_PUBLICATION=1 restores the translated body.
// HALO2_VERIFY_LOOP_COMBINED_PUBLICATION=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_loop_combined_publication_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_loop_combined_publication_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_world_leaves_detail::ordered_add_ss;
namespace logic = halo2::native_loop_combined_publication;
using Access = logic::loop_combined_publication::Access;
using Outcome = logic::loop_combined_publication::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_LOOP_COMBINED_PUBLICATION"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_LOOP_COMBINED_PUBLICATION"); return v; }
enum Branch : unsigned {
    invalid_datum_arg,
    index_out_of_range,
    salt_zero_or_mismatch,
    ready_mask_mismatch,
    published_gains,
    branch_count,
};
static_assert(unsigned(Outcome::published_gains) == Branch::published_gains);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Loop combined publication"}; return v; }

inline std::uint32_t widen16(std::uint32_t raw) {
    return static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(raw & 0xffffu)));
}
inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t scalar_bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }

inline constexpr std::uint32_t sites[]{
    0x2216d2u, 0x2216e1u, 0x2216eau, 0x2216fbu, 0x221702u, 0x221705u,
    0x221722u, 0x221725u, 0x221732u, 0x221736u, 0x221742u, 0x221749u,
    0x221756u, 0x221760u, 0x221769u, 0x221773u, 0x221777u, 0x22177au,
    0x221780u, 0x221784u, 0x22178au, 0x22178eu, 0x22179au, 0x2217a0u,
    0x2217a4u, 0x2217a4u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::out_flags_write) + 1u);

template<class State, class DbChild, class CombChild> struct Adapter : Port<State> {
    DbChild &db_child;
    CombChild &comb_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, DbChild &dc, CombChild &cc)
        : Port<State>(s, c, t, {}), db_child(dc), comb_child(cc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }

    void prologue_begin() {
        this->push(0x2216d0u, this->gp[ecx]);
        this->push(0x2216d1u, this->gp[esi]);
    }

    void zero_al() {
        const std::uint32_t al = this->gp[eax] & 0xffu;
        set_low_byte(this->gp[eax], this->flags.logic(al ^ al, 1));
    }

    bool eq32(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        return this->flags.zf;
    }

    void copy_ecx_and_push_edi(std::uint32_t datum) {
        this->gp[ecx] = datum;
        this->push(0x2216e9u, this->gp[edi]);
    }

    std::uint32_t mask_index(std::uint32_t datum) {
        this->gp[ecx] = this->flags.logic(datum & 0xffffu, 4);
        return this->gp[ecx];
    }

    bool signed_lt(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        return this->flags.sf != this->flags.of;
    }

    std::uint32_t mul_index_push_ebx(std::uint32_t dsize, std::uint32_t idx) {
        this->gp[edi] = this->flags.product(dsize, idx);
        this->push(0x221701u, this->gp[ebx]);
        return this->gp[edi];
    }

    std::uint32_t add_entry_base(std::uint32_t byte_off, std::uint32_t data_base) {
        this->gp[edi] = this->flags.plus(byte_off, data_base, 4);
        return this->gp[edi];
    }

    bool test_zero16(std::uint32_t v) {
        const std::uint32_t w = v & 0xffffu;
        this->flags.logic(w & w, 2);
        return this->flags.zf;
    }

    bool salt_matches_datum(std::uint32_t salt, std::uint32_t datum) {
        this->gp[ecx] = widen16(salt);
        this->gp[esi] = this->flags.right(datum, 0x10u, 4, true);
        this->flags.minus(this->gp[ecx], this->gp[esi], 4);
        return this->flags.zf;
    }

    bool ready_mask_matches(std::uint32_t active_m, std::uint32_t ready_m) {
        this->gp[edx] = this->flags.logic(active_m | logic::ready_state_mask, 4);
        this->flags.minus(ready_m, this->gp[edx], 4);
        return this->flags.zf;
    }

    void mask_tag_and_push_ebp(std::uint32_t tag_datum) {
        this->gp[eax] = this->flags.logic(tag_datum & 0xffffu, 4);
        this->push(0x221741u, this->gp[ebp]);
    }

    std::uint32_t shift_tag_off() {
        this->gp[eax] = this->flags.shift(this->gp[eax], 4u, 4);
        return this->gp[eax];
    }

    std::uint32_t init_loop_pointers(std::uint32_t out_pkt, std::uint32_t entry) {
        this->gp[ebp] = this->flags.plus(out_pkt, 0x28u, 4);
        this->gp[ebx] = entry + 0xc4u;
        return this->gp[ebp];
    }

    std::uint32_t call_db_convert(std::uint32_t) {
        this->call(0x221764u, 0x221769u, logic::db_convert_target, db_child);
        return this->gp[eax];
    }

    std::uint32_t call_gain_combine(std::uint32_t param, std::uint32_t conv) {
        this->push(0x22176cu, param);
        this->push(0x22176du, conv);
        this->call(0x22176eu, 0x221773u, logic::gain_combine_target, comb_child);
        return this->gp[eax];
    }

    std::uint32_t add_gain_offset(std::uint32_t lhs, std::uint32_t rhs) {
        this->s.xmm[0] = ordered_add_ss(scalar(lhs), scalar(rhs));
        return scalar_bits(this->s.xmm[0]);
    }

    std::uint32_t advance_channel(std::uint32_t &src_cursor, std::uint32_t &out_cursor, std::uint32_t rem) {
        this->gp[ebx] = this->flags.plus(src_cursor, 4u, 4);
        src_cursor = this->gp[ebx];
        this->gp[ebp] = this->flags.plus(out_cursor, 4u, 4);
        out_cursor = this->gp[ebp];
        this->gp[eax] = this->flags.increment(rem, 4, true);
        return this->gp[eax];
    }

    std::uint32_t or_published_flag(std::uint32_t old_flags) {
        return this->flags.logic(old_flags | logic::published_flag_bit, 4);
    }

    void finish_published() {
        set_low_byte(this->gp[eax], 1u);
        this->gp[ebp] = this->pop(0x2217a9u);
        finish_after_ebx();
    }

    void finish_after_ebx() {
        this->gp[ebx] = this->pop(0x2217aau);
        finish_after_edi();
    }

    void finish_after_edi() {
        this->gp[edi] = this->pop(0x2217abu);
        finish_after_esi();
    }

    void finish_after_esi() {
        this->gp[esi] = this->pop(0x2217acu);
        this->gp[ecx] = this->pop(0x2217adu);
        this->ret(0x2217aeu, logic::stack_cleanup_bytes);
        this->publish(0x2217aeu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case datum_arg_read:
        case tag_def_read:
            gp[esi] = v;
            break;
        case array_ptr_read:
        case entry_active_mask_read:
        case combine_param_read:
            gp[edx] = v;
            break;
        case array_count_read:
        case datum_size_read:
            gp[edi] = v;
            break;
        case array_data_read:
            gp[ebx] = v;
            break;
        case entry_salt_read:
            gp[ecx] = (gp[ecx] & 0xffff0000u) | (v & 0xffffu);
            break;
        case entry_ready_mask_read:
        case tag_instances_read:
            gp[ecx] = v;
            break;
        case tag_arg_read:
        case base_offset_read:
        case local_loop_read:
        case out_packet_flag_arg_read:
            gp[eax] = v;
            break;
        case out_packet_arg_read:
            gp[ebp] = v;
            break;
        case speaker_gain_read:
        case local_combined_sse_read:
            this->s.xmm[0] = scalar(v);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::loop_combined_publication::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class DbChild, class CombChild>
bool bridge(State &s, Reference reference, DbChild db_child, CombChild comb_child) {
    return run_owner(s, 0x2216d0u, 0x2217aeu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, DbChild, CombChild>(v, c, t, db_child, comb_child);
        });
}
} // namespace halo2::native_loop_combined_publication_detail
