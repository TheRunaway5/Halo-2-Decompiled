#pragma once
// Boundary adapter for effect lights update-all loop, C35D0
// (native_tu15_effect_lights_update_all_systems.hpp).
// ABI: void(void) (RET 0); calls direct run_16ea60 and run_c3300.
// HALO2_REFERENCE_EFFECT_LIGHTS_UPDATE_ALL=1 restores the translated body.
// HALO2_VERIFY_EFFECT_LIGHTS_UPDATE_ALL=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/effects/native_tu15_effect_lights_update_all_systems.hpp"

namespace halo2::native_effect_lights_update_all_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_effect_lights_update_all;
using Access = logic::effect_lights_update_all::Access;
using Outcome = logic::effect_lights_update_all::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_EFFECT_LIGHTS_UPDATE_ALL"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_EFFECT_LIGHTS_UPDATE_ALL"); return v; }
enum Branch : unsigned {
    empty_no_first_bit,
    empty_sentinel_first_datum,
    single_skipped_past_bound,
    single_updated_scan_exhausted,
    multi_iterated,
    multi_sentinel_terminated,
    branch_count,
};
static_assert(unsigned(Outcome::multi_sentinel_terminated) == Branch::multi_sentinel_terminated);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Effect lights update all"}; return v; }

inline constexpr std::uint32_t sites[]{
    0xc35d1u, 0xc35e9u, 0xc35ecu, 0xc35f2u, 0xc3610u, 0xc3623u,
    0xc3644u, 0xc364bu, 0xc3661u, 0xc3677u, 0xc367au, 0xc3680u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::next_salt_read) + 1u);

template<class State, class FindChild, class UpdateChild> struct Adapter : Port<State> {
    FindChild &find_child;
    UpdateChild &update_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, FindChild &fc, UpdateChild &uc)
        : Port<State>(s, c, t, {}), find_child(fc), update_child(uc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void push_ebp() { this->push(0xc35d0u, this->gp[ebp]); }
    void push_edi() { this->push(0xc35d7u, this->gp[edi]); }

    std::uint32_t call_find_first_active(std::uint32_t arr) {
        auto &gp = this->gp;
        gp[edx] = this->flags.logic(gp[edx] ^ gp[edx], 4);
        gp[ecx] = arr;
        this->call(0xc35dcu, 0xc35e1u, logic::find_first_active_target, find_child);
        return gp[eax];
    }

    std::uint32_t set_edi_sentinel() {
        this->gp[edi] = this->flags.logic(this->gp[edi] | logic::invalid_datum, 4);
        return this->gp[edi];
    }

    bool cmp_sentinel(std::uint32_t v) {
        this->flags.minus(v, logic::invalid_datum, 4);
        return this->flags.zf;
    }

    std::uint32_t mul_ecx(std::uint32_t a, std::uint32_t b) {
        this->gp[ecx] = this->flags.product(a, b);
        return this->gp[ecx];
    }

    std::uint32_t pack_first_datum(std::uint32_t salt, std::uint32_t idx) {
        auto &gp = this->gp;
        gp[edi] = this->flags.shift(salt, 0x10u, 4);
        gp[edi] = this->flags.logic(gp[edi] | idx, 4);
        return gp[edi];
    }

    void finish_empty() {
        this->gp[edi] = this->pop(0xc3692u);
        this->gp[ebp] = this->pop(0xc3693u);
        this->ret(0xc3694u, 0u);
        this->publish(0xc3694u);
    }

    void push_ebx_esi() {
        this->push(0xc3604u, this->gp[ebx]);
        this->push(0xc3605u, this->gp[esi]);
    }

    std::uint32_t extract_index(std::uint32_t datum) {
        this->gp[esi] = this->flags.logic(datum & 0xffffu, 4);
        return this->gp[esi];
    }

    std::uint32_t mul_light_stride(std::uint32_t idx) {
        this->gp[eax] = this->flags.product(idx, logic::light_record_stride);
        return this->gp[eax];
    }

    bool test_update_flag(std::uint32_t fl) {
        this->flags.logic((fl & 0xffu) & logic::light_update_flag_bit, 1);
        return !this->flags.zf;
    }

    void call_light_view_update(std::uint32_t datum) {
        this->gp[edx] = datum;
        this->call(0xc362cu, 0xc3631u, logic::light_view_update_target, update_child);
    }

    std::uint32_t zero_eax() {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        return this->gp[eax];
    }

    std::uint32_t next_start(std::uint32_t idx) {
        this->gp[eax] = idx + 1u;
        return this->gp[eax];
    }

    std::uint32_t set_esi_sentinel() {
        this->gp[esi] = this->flags.logic(this->gp[esi] | logic::invalid_datum, 4);
        return this->gp[esi];
    }

    bool test_nonneg(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return this->flags.sf == this->flags.of;
    }

    bool signed_lt(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        return this->flags.sf != this->flags.of;
    }

    std::uint32_t bit_mask(std::uint32_t cur) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.logic(cur & 0x1fu, 4);
        gp[ebx] = 1u;
        gp[ebx] = this->flags.shift(gp[ebx], gp[ecx] & 0xffu, 4);
        return gp[ebx];
    }

    std::uint32_t word_index(std::uint32_t cur) {
        this->gp[ecx] = this->flags.right(cur, 5u, 4, true);
        return this->gp[ecx];
    }

    bool test_bitmap_word(std::uint32_t word, std::uint32_t mask) {
        this->flags.logic(word & mask, 4);
        return !this->flags.zf;
    }

    std::uint32_t record_found(std::uint32_t cur) {
        this->gp[esi] = cur;
        return cur;
    }

    std::uint32_t inc_eax(std::uint32_t cur) {
        this->gp[eax] = this->flags.increment(cur, 4, false);
        return this->gp[eax];
    }

    std::uint32_t set_eax_sentinel() {
        this->gp[eax] = this->flags.logic(this->gp[eax] | logic::invalid_datum, 4);
        return this->gp[eax];
    }

    std::uint32_t mul_edx(std::uint32_t a, std::uint32_t b) {
        this->gp[edx] = this->flags.product(a, b);
        return this->gp[edx];
    }

    std::uint32_t pack_next_datum(std::uint32_t salt, std::uint32_t idx) {
        auto &gp = this->gp;
        gp[eax] = this->flags.shift(salt, 0x10u, 4);
        gp[eax] = this->flags.logic(gp[eax] | idx, 4);
        return gp[eax];
    }

    bool assign_next_and_test(std::uint32_t next_datum) {
        this->flags.minus(next_datum, logic::invalid_datum, 4);
        this->gp[edi] = next_datum;
        return !this->flags.zf;
    }

    void finish_loop() {
        this->gp[esi] = this->pop(0xc3690u);
        this->gp[ebx] = this->pop(0xc3691u);
        finish_empty();
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case lights_array_ptr:
            gp[ebp] = v;
            break;
        case first_elem_size_read:
        case loop_data_ptr_read:
            gp[ecx] = v;
            break;
        case first_data_ptr_read:
        case active_bitmap_ptr_read:
        case next_elem_size_read:
            gp[edx] = v;
            break;
        case first_salt_read:
            gp[edi] = logic::widen16(v);
            break;
        case first_unalloc_read:
            gp[edi] = v;
            break;
        case next_data_ptr_read:
            gp[eax] = v;
            break;
        case next_salt_read:
            gp[eax] = logic::widen16(v);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::effect_lights_update_all::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class FindChild, class UpdateChild>
bool bridge(State &s, Reference reference, FindChild find_child, UpdateChild update_child) {
    return run_owner(s, 0xc35d0u, 0xc3694u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, FindChild, UpdateChild>(v, c, t, find_child, update_child);
        });
}
} // namespace halo2::native_effect_lights_update_all_detail
