#pragma once
// Boundary adapter for DirectSound SGE mapping entry coalescing, 38A4D8
// (native_tu15_sound_sdk_coalesce_mapping_entry_systems.hpp).
// ABI: thiscall (ECX = pool, [ESP+4] = kept, [ESP+8] = merged) -> kept*, RET 8.
#include "audio/native_tu15_sound_sdk_coalesce_mapping_entry_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_sdk_coalesce_mapping_entry_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_sdk_coalesce_mapping_entry;
using Access = logic::sound_sdk_coalesce_mapping_entry::Access;
using Outcome = logic::sound_sdk_coalesce_mapping_entry::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_SDK_COALESCE_MAPPING_ENTRY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_SDK_COALESCE_MAPPING_ENTRY"); return v; }
enum Branch : unsigned { coalesced, branch_count };
static_assert(unsigned(Outcome::coalesced) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound SDK coalesce mapping entry"}; return v; }

inline constexpr std::uint32_t sites[]{0x38a4d8u, 0x38a4dcu, 0x38a4e1u, 0x38a4e5u, 0x38a4e5u};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::kept_count_rmw_w) + 1u);

inline void set_low16(std::uint32_t &reg, std::uint32_t v) { reg = (reg & 0xffff0000u) | (v & 0xffffu); }

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::arg_merged_r) this->gp[eax] = v;
        else if (a == Access::merged_count_r) set_low16(this->gp[edx], v);
        else if (a == Access::arg_kept_r) this->gp[esi] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void push_esi() { this->push(0x38a4e0u, this->gp[esi]); }
    std::uint32_t add16(std::uint32_t a, std::uint32_t b) {
        return this->flags.plus(a & 0xffffu, b & 0xffffu, 2);
    }
    void call_move_to_free(std::uint32_t merged) {
        this->push(0x38a4e9u, merged);
        this->gp[ecx] = this->flags.plus(this->gp[ecx], 0xcu, 4);
        this->push(0x38a4edu, this->gp[ecx]);
        this->call_routed(route, 0x38a4eeu, 0x38a4f3u, logic::kListMoveNodeTarget);
    }
    void finish(std::uint32_t kept) {
        this->gp[eax] = kept;
        this->gp[esi] = this->pop(0x38a4f5u);
        this->ret(0x38a4f6u, 8u);
        this->publish(0x38a4f6u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_sdk_coalesce_mapping_entry::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x38a4d8u, 0x38a4f6u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_sdk_coalesce_mapping_entry_detail
