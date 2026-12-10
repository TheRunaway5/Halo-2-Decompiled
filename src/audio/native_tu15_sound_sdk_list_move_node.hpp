#pragma once
// Boundary adapter for DirectSound intrusive doubly-linked list node move, 3886F2
// (native_tu15_sound_sdk_list_move_node_systems.hpp).
// ABI: stdcall (head, node) -> void, RET 8.
#include "audio/native_tu15_sound_sdk_list_move_node_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_sdk_list_move_node_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_sdk_list_move_node;
using Access = logic::sound_sdk_list_move_node::Access;
using Outcome = logic::sound_sdk_list_move_node::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_SDK_LIST_MOVE_NODE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_SDK_LIST_MOVE_NODE"); return v; }
enum Branch : unsigned { moved, branch_count };
static_assert(unsigned(Outcome::moved) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound SDK list move node"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x3886f2u, 0x3886f6u, 0x3886f8u, 0x3886fbu, 0x3886feu, 0x388701u, 0x388703u,
    0x388705u, 0x388709u, 0x38870bu, 0x38870eu, 0x388711u, 0x388714u, 0x388717u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::tail_flink_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::arg_node_r) this->gp[eax] = v;
        else if (a == Access::node_flink1_r || a == Access::node_blink2_r || a == Access::arg_head_r || a == Access::node_blink3_r)
            this->gp[ecx] = v;
        else if (a == Access::node_blink1_r || a == Access::node_flink2_r || a == Access::head_blink_r)
            this->gp[edx] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish() {
        this->ret(0x388719u, 8u);
        this->publish(0x388719u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_sdk_list_move_node::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x3886f2u, 0x388719u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_sdk_list_move_node_detail
