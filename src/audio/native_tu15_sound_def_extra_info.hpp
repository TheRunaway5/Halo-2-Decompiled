#pragma once
// Boundary adapter for sound definition extra-info lookup, 21FEB0
// (native_tu15_sound_def_extra_info_systems.hpp).
// ABI: EAX = sound_def_ptr -> EAX = extra_info_ptr or 0 (RET 0).
// HALO2_REFERENCE_SOUND_DEF_EXTRA_INFO=1 restores the translated body.
// HALO2_VERIFY_SOUND_DEF_EXTRA_INFO=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_def_extra_info_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_def_extra_info_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_def_extra_info;
using Access = logic::sound_def_extra_info::Access;
using Outcome = logic::sound_def_extra_info::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_DEF_EXTRA_INFO"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_DEF_EXTRA_INFO"); return v; }
enum Branch : unsigned { no_extra_info, extra_info_found, branch_count };
static_assert(unsigned(Outcome::extra_info_found) == Branch::extra_info_found);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound def extra info"}; return v; }

inline constexpr std::uint32_t sites[]{ 0x21feb0u, 0x21febau, 0x21fec0u };
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::extra_infos_data_read) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    bool is_invalid_index(std::uint32_t idx_byte) {
        this->flags.minus(idx_byte & 0xffu, logic::invalid_extra_index, 1);
        return this->flags.zf;
    }

    void finish_null() {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->ret(0x21feb9u, 0u);
        this->publish(0x21feb9u);
    }

    void finish_entry(std::uint32_t idx_byte, std::uint32_t data) {
        auto &gp = this->gp;
        gp[eax] = logic::widen8(idx_byte);
        gp[eax] = this->flags.product(gp[eax], logic::extra_info_stride);
        gp[eax] = this->flags.plus(gp[eax], data, 4);
        this->ret(0x21fecbu, 0u);
        this->publish(0x21fecbu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::extra_index_read) set_low_byte(this->gp[eax], v);
        else if (a == Access::gestalt_ptr_read) this->gp[ecx] = v;
        else if (a == Access::extra_infos_data_read) this->gp[edx] = v;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_def_extra_info::run(memory, *this, this->gp[eax]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x21feb0u, 0x21fecbu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_def_extra_info_detail
