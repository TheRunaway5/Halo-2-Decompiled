#pragma once
// Boundary adapter for DirectSound SGE mapping entry list insertion, 38A2DD
// (native_tu15_sound_sdk_insert_mapping_entry_systems.hpp).
// ABI: stdcall (entry, start_page, page_count, after_node) -> entry*, RET 16.
#include "audio/native_tu15_sound_sdk_insert_mapping_entry_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_sdk_insert_mapping_entry_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_sdk_insert_mapping_entry;
using Access = logic::sound_sdk_insert_mapping_entry::Access;
using Outcome = logic::sound_sdk_insert_mapping_entry::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_SDK_INSERT_MAPPING_ENTRY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_SDK_INSERT_MAPPING_ENTRY"); return v; }
enum Branch : unsigned { inserted, branch_count };
static_assert(unsigned(Outcome::inserted) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound SDK insert mapping entry"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38a2ddu, 0x38a2e1u, 0x38a2e5u, 0x38a2e7u, 0x38a2ecu, 0x38a2eeu, 0x38a2f1u, 0x38a2f4u,
    0x38a2f6u, 0x38a2fbu, 0x38a2fbu, 0x38a2ffu, 0x38a2ffu, 0x38a303u, 0x38a307u, 0x38a30cu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::entry_count_w) + 1u);

inline void set_low16(std::uint32_t &reg, std::uint32_t v) { reg = (reg & 0xffff0000u) | (v & 0xffffu); }

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::arg_entry_r) this->gp[eax] = v;
        else if (a == Access::arg_after_r || a == Access::entry_blink_reload_r) this->gp[ecx] = v;
        else if (a == Access::after_flink_r) this->gp[edx] = v;
        else if (a == Access::arg_start_r || a == Access::arg_count_r) set_low16(this->gp[ecx], v);
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void set_ecx(std::uint32_t v) { this->gp[ecx] = v; }
    std::uint32_t clear32(std::uint32_t v) { return this->flags.logic(v & 0u, 4); }
    void finish() {
        this->ret(0x38a310u, 16u);
        this->publish(0x38a310u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_sdk_insert_mapping_entry::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x38a2ddu, 0x38a310u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_sdk_insert_mapping_entry_detail
