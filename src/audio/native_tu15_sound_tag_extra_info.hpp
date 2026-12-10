#pragma once
// Boundary adapter for sound tag extra-info lookup, 18FF60
// (native_tu15_sound_tag_extra_info_systems.hpp).
// ABI: ECX = tag_datum -> EAX = extra_info_ptr or 0 (RET 0).
// HALO2_REFERENCE_SOUND_TAG_EXTRA_INFO=1 restores the translated body.
// HALO2_VERIFY_SOUND_TAG_EXTRA_INFO=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_tag_extra_info_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_tag_extra_info_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_tag_extra_info;
using Access = logic::sound_tag_extra_info::Access;
using Outcome = logic::sound_tag_extra_info::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_TAG_EXTRA_INFO"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_TAG_EXTRA_INFO"); return v; }
enum Branch : unsigned { invalid_datum_result, not_sound_tag, no_extra_info, extra_info_found, branch_count };
static_assert(unsigned(Outcome::extra_info_found) == Branch::extra_info_found);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound tag extra info"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x18ff67u, 0x18ff74u, 0x18ff87u, 0x18ff8bu, 0x18ff95u, 0x18ff9bu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::extra_infos_data_read) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    bool zero_eax_and_is_invalid(std::uint32_t tag_datum) {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->flags.minus(tag_datum, logic::invalid_datum, 4);
        return this->flags.zf;
    }

    std::uint32_t push_esi_and_signed_tag_off(std::uint32_t tag_datum) {
        this->push(0x18ff6du, this->gp[esi]);
        this->gp[esi] = logic::widen16(tag_datum);
        this->gp[esi] = this->flags.shift(this->gp[esi], 4u, 4);
        return this->gp[esi];
    }

    bool check_group_and_pop_esi(std::uint32_t group) {
        this->flags.minus(group, logic::sound_group_tag, 4);
        this->gp[esi] = this->pop(0x18ff7bu);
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

    void finish_zero_early() {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->ret(0x18ff94u, 0u);
        this->publish(0x18ff94u);
    }

    void compute_entry_ptr(std::uint32_t idx_byte, std::uint32_t data) {
        auto &gp = this->gp;
        gp[eax] = logic::widen8(idx_byte);
        gp[eax] = this->flags.product(gp[eax], logic::extra_info_stride);
        gp[eax] = this->flags.plus(gp[eax], data, 4);
    }

    void finish_common() {
        this->ret(0x18ffa6u, 0u);
        this->publish(0x18ffa6u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case tag_instances_ptr:
        case extra_infos_data_read:
            gp[edx] = v;
            break;
        case sound_def_ptr_read:
        case gestalt_ptr_read:
            gp[ecx] = v;
            break;
        case extra_index_read:
            set_low_byte(gp[eax], v);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_tag_extra_info::run(memory, *this, this->gp[ecx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x18ff60u, 0x18ffa6u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_tag_extra_info_detail
