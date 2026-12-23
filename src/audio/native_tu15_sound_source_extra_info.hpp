#pragma once
// Boundary adapter for sound extra-info lookup by tag and source handle, 18FE80
// (native_tu15_sound_source_extra_info_systems.hpp).
// ABI: ECX = tag_datum, EDX = source_handle -> EAX = extra_info_ptr or 0 (RET 0).
// Tail-enters 0x21FEB0 on source kind 0.
// HALO2_REFERENCE_SOUND_SOURCE_EXTRA_INFO=1 restores the translated body.
// HALO2_VERIFY_SOUND_SOURCE_EXTRA_INFO=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_source_extra_info_systems.hpp"
#include "gameplay/units/native_tu15_observed_effect_owner.hpp"

namespace halo2::native_sound_source_extra_info_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_sound_source_extra_info;
using Access = logic::sound_source_extra_info::Access;
using Outcome = logic::sound_source_extra_info::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_SOURCE_EXTRA_INFO"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_SOURCE_EXTRA_INFO"); return v; }
enum Branch : unsigned {
    direct_invalid_datum,
    direct_not_sound_tag,
    direct_no_extra_info,
    direct_extra_info_found,
    kind0_not_sound_tag,
    kind0_tail_forwarded,
    kind1_empty_blocks,
    kind1_null_block_data,
    kind1_extra_info_found,
    kind2_extra_info_found,
    indexed_invalid_tag,
    kind3_unsupported,
    branch_count,
};
static_assert(unsigned(Outcome::kind3_unsupported) == Branch::kind3_unsupported);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound source extra info"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x18fe8cu, 0x18fe98u, 0x18feaau, 0x18feaeu, 0x18feb9u, 0x18febfu,
    0x18fedcu, 0x18fee2u, 0x18feedu, 0x18fefbu, 0x18feffu,
    0x18ff11u, 0x18ff17u, 0x18ff21u, 0x18ff2bu,
    0x18ff30u, 0x18ff3cu, 0x18ff52u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::kind0_def_ptr) + 1u);

template<class State, class TailChild> struct Adapter : native_observed_effect::EffectPort<State> {
    TailChild &tail_child;
    bool did_tail_enter = false;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, TailChild &tc)
        : native_observed_effect::EffectPort<State>(s, c, t, {}), tail_child(tc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    bool prologue_is_direct(std::uint32_t source_handle) {
        this->push(0x18fe80u, this->gp[esi]);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->flags.minus(source_handle, logic::invalid_datum, 4);
        return this->flags.zf;
    }

    bool direct_is_invalid_tag(std::uint32_t tag_datum, std::uint32_t source_handle) {
        this->flags.minus(tag_datum, source_handle, 4);
        return this->flags.zf;
    }

    std::uint32_t signed_tag_off(std::uint32_t tag_datum) {
        this->gp[esi] = logic::widen16(tag_datum);
        this->gp[esi] = this->flags.shift(this->gp[esi], 4u, 4);
        return this->gp[esi];
    }

    bool is_sound_group(std::uint32_t group) {
        this->flags.minus(group, logic::sound_group_tag, 4);
        return this->flags.zf;
    }

    std::uint32_t unsigned_tag_off(std::uint32_t tag_datum) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.logic(tag_datum & 0xffffu, 4);
        gp[ecx] = this->flags.shift(gp[ecx], 4u, 4);
        return gp[ecx];
    }

    bool is_invalid_extra_index(std::uint32_t idx_byte) {
        this->flags.minus(idx_byte & 0xffu, logic::invalid_extra_index, 1);
        return this->flags.zf;
    }

    void zero_eax() {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
    }

    void finish_null() {
        this->gp[esi] = this->pop(0x18feb7u);
        this->ret(0x18feb8u, 0u);
        this->publish(0x18feb8u);
    }

    void finish_direct_found(std::uint32_t idx_byte, std::uint32_t data) {
        auto &gp = this->gp;
        gp[eax] = logic::widen8(idx_byte);
        gp[eax] = this->flags.product(gp[eax], logic::extra_info_stride);
        gp[eax] = this->flags.plus(gp[eax], data, 4);
        gp[esi] = this->pop(0x18fecau);
        this->ret(0x18fecbu, 0u);
        this->publish(0x18fecbu);
    }

    unsigned decode_source_kind(std::uint32_t source_handle) {
        auto &gp = this->gp;
        gp[esi] = source_handle;
        gp[esi] = this->flags.right(gp[esi], logic::source_kind_shift, 4, false);
        gp[esi] = this->flags.minus(gp[esi], 0u, 4);
        if (this->flags.zf) return 0u;
        gp[esi] = this->flags.increment(gp[esi], 4, true);
        if (this->flags.zf) return 1u;
        gp[esi] = this->flags.increment(gp[esi], 4, true);
        if (this->flags.zf) return 2u;
        return 3u;
    }

    void tail_enter_def_extra_info() {
        this->gp[esi] = this->pop(0x18ff56u);
        did_tail_enter = true;
        this->reached(Branch::kind0_tail_forwarded);
        this->at(0x18ff57u);
        // The tail owns both return and fault state. No local operation or
        // cursor publication may follow the handoff.
        this->in_child = true;
        this->enter(logic::def_extra_info_target, tail_child);
    }

    bool test_nonzero(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }

    bool cmp_invalid_tag(std::uint32_t tag) {
        this->flags.minus(tag, logic::invalid_datum, 4);
        return this->flags.zf;
    }

    void finish_indexed_found(std::uint32_t table_data, std::uint32_t source_handle) {
        auto &gp = this->gp;
        gp[edx] = this->flags.logic(source_handle & logic::source_index_mask, 4);
        gp[edx] = this->flags.product(gp[edx], logic::indexed_record_stride);
        gp[eax] = table_data + gp[edx] + 4u;
        gp[esi] = this->pop(0x18ff0fu);
        this->ret(0x18ff10u, 0u);
        this->publish(0x18ff10u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case direct_tags_ptr:
        case direct_extras_data_ptr:
        case kind0_tags_ptr:
            gp[edx] = v;
            break;
        case direct_def_ptr:
        case direct_gestalt_ptr:
        case scenario_ptr_read:
        case scenario_tag_read:
        case indexed_def_ptr:
        case globals_ptr_read:
        case globals_block_data_read:
        case globals_tag_read:
            gp[ecx] = v;
            break;
        case direct_extra_idx_read:
            set_low_byte(gp[eax], v);
            break;
        case indexed_tags_ptr:
        case indexed_table_data_read:
        case kind0_def_ptr:
            gp[eax] = v;
            break;
        case globals_block_count_read:
            gp[esi] = v;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_source_extra_info::run(memory, *this, this->gp[ecx], this->gp[edx]);
        if (!did_tail_enter) {
            this->reached(unsigned(outcome));
        }
    }
};

template<class State, class Reference, class TailChild>
bool bridge(State &s, Reference reference, TailChild tail_child) {
    return native_observed_effect::run(s, true, 0x18fe80u, 0x18ff57u, reference_mode(), verify_mode(),
        coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, TailChild>(v, c, t, tail_child);
        });
}
} // namespace halo2::native_sound_source_extra_info_detail
