#pragma once
// Boundary adapter for sound channel property binding, 2290C0
// (native_tu15_sound_channel_properties_systems.hpp).
// ABI: EBX = channel_ptr, EDI = sound_tag_datum (RET 0);
//      calls direct run_18fe80, run_18ff60, run_1974b0.
// HALO2_REFERENCE_SOUND_CHANNEL_PROPERTIES=1 restores the translated body.
// HALO2_VERIFY_SOUND_CHANNEL_PROPERTIES=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_channel_properties_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_channel_properties_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_channel_properties;
using Access = logic::sound_channel_properties::Access;
using Outcome = logic::sound_channel_properties::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_CHANNEL_PROPERTIES"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_CHANNEL_PROPERTIES"); return v; }
enum Branch : unsigned {
    no_selected_extra,
    invalid_effect_tag,
    no_components,
    applied_context_and_property,
    applied_property_only,
    unmapped_property,
    special_invalid_context,
    branch_count,
};
static_assert(unsigned(Outcome::special_invalid_context) == Branch::special_invalid_context);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound channel properties"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x2290c0u, 0x2290c7u, 0x2290e9u, 0x2290f6u, 0x229104u, 0x22910bu, 0x229112u,
    0x22911au, 0x229128u, 0x22912cu, 0x229133u, 0x229136u, 0x22913fu, 0x229145u,
    0x22914fu, 0x229156u, 0x229156u, 0x229159u, 0x229167u, 0x22916du, 0x22916du,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::channel_flags_or200_write) + 1u);

template<class State, class SourceExtraChild, class TagExtraChild, class MapIdChild>
struct Adapter : Port<State> {
    SourceExtraChild &source_extra_child;
    TagExtraChild &tag_extra_child;
    MapIdChild &map_id_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t,
            SourceExtraChild &sc, TagExtraChild &tc, MapIdChild &mc)
        : Port<State>(s, c, t, {}), source_extra_child(sc), tag_extra_child(tc), map_id_child(mc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    bool has_source_handle(std::uint32_t flags) {
        this->flags.logic(((flags >> 8u) & 0xffu) & logic::channel_has_source_bit_hi, 1);
        return !this->flags.zf;
    }

    void set_edx_invalid() {
        this->gp[edx] = this->flags.logic(this->gp[edx] | logic::invalid_datum, 4);
    }

    std::uint32_t call_source_extra_info(std::uint32_t tag_datum) {
        this->push(0x2290d2u, this->gp[esi]);
        this->gp[ecx] = tag_datum;
        this->call(0x2290d5u, 0x2290dau, logic::source_extra_info_target, source_extra_child);
        return this->gp[eax];
    }

    std::uint32_t call_tag_extra_info(std::uint32_t tag_datum, std::uint32_t source_extra) {
        this->gp[ecx] = tag_datum;
        this->gp[esi] = source_extra;
        this->call(0x2290deu, 0x2290e3u, logic::tag_extra_info_target, tag_extra_child);
        return this->gp[eax];
    }

    std::uint32_t zero_ecx() {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        return this->gp[ecx];
    }

    bool test_nonzero(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }

    bool test_positive(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !(this->flags.zf || (this->flags.sf != this->flags.of));
    }

    std::uint32_t select_ecx(std::uint32_t v) {
        this->gp[ecx] = v;
        return v;
    }

    bool test_selected_and_pop_esi(std::uint32_t selected) {
        this->flags.logic(selected & selected, 4);
        this->gp[esi] = this->pop(0x229101u);
        return !this->flags.zf;
    }

    bool cmp_invalid_datum(std::uint32_t v) {
        this->flags.minus(v, logic::invalid_datum, 4);
        return this->flags.zf;
    }

    std::uint32_t compute_tag_off(std::uint32_t datum) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(datum & 0xffffu, 4);
        gp[eax] = this->flags.shift(gp[eax], 4u, 4);
        return gp[eax];
    }

    bool is_special_string_id(std::uint32_t str_id) {
        this->flags.minus(str_id, logic::special_string_id, 4);
        return this->flags.zf;
    }

    bool is_invalid_word(std::uint32_t v) {
        this->flags.minus(v & 0xffffu, logic::invalid_word, 2);
        return this->flags.zf;
    }

    std::uint32_t or_flags(std::uint32_t cur, std::uint32_t bit) {
        return this->flags.logic(cur | bit, 4);
    }

    std::uint32_t call_property_id_map() {
        this->call(0x22915cu, 0x229161u, logic::property_id_map_target, map_id_child);
        return this->gp[eax];
    }

    void finish() {
        this->ret(0x229173u, 0u);
        this->publish(0x229173u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case channel_flags_read:
        case source_extra_count_read:
        case selected_extra_count_read:
        case effect_tag_datum_read:
        case effect_def_ptr_read:
        case components_data_read:
            gp[eax] = v;
            break;
        case channel_source_handle_read:
        case tag_extra_count_read:
        case active_context_ptr_read:
            gp[edx] = v;
            break;
        case selected_extra_data_read:
        case tag_instances_ptr:
        case components_count_read:
        case component_map_id_read:
            gp[ecx] = v;
            break;
        case active_context_index_read:
            gp[ecx] = (gp[ecx] & 0xffff0000u) | (v & 0xffffu);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_channel_properties::run(memory, *this, this->gp[ebx], this->gp[edi]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class SourceExtraChild, class TagExtraChild, class MapIdChild>
bool bridge(State &s, Reference reference,
            SourceExtraChild source_extra_child, TagExtraChild tag_extra_child, MapIdChild map_id_child) {
    return run_owner(s, 0x2290c0u, 0x229173u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, SourceExtraChild, TagExtraChild, MapIdChild>(
                v, c, t, source_extra_child, tag_extra_child, map_id_child);
        });
}
} // namespace halo2::native_sound_channel_properties_detail
