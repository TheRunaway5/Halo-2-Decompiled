#pragma once
// Boundary adapter for sound allocator free-node intrusive list insertion, 38A313
// (native_tu15_sound_allocator_free_link_systems.hpp).
// ABI: stdcall (node, size_bytes, list_head) -> EAX = node (RET 12).
// HALO2_REFERENCE_SOUND_ALLOCATOR_FREE_LINK=1 restores the translated body.
// HALO2_VERIFY_SOUND_ALLOCATOR_FREE_LINK=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_allocator_free_link_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_allocator_free_link_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_allocator_free_link;
using Access = logic::sound_allocator_free_link::Access;
using Outcome = logic::sound_allocator_free_link::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_ALLOCATOR_FREE_LINK"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_ALLOCATOR_FREE_LINK"); return v; }
enum Branch : unsigned { linked_node, branch_count };
static_assert(unsigned(Outcome::linked_node) == Branch::linked_node);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound allocator free link"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38a313u, 0x38a317u, 0x38a31bu, 0x38a31du, 0x38a322u, 0x38a324u,
    0x38a327u, 0x38a32au, 0x38a32cu, 0x38a330u, 0x38a330u, 0x38a334u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::node_size_write) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t arg_addr(std::uint32_t off) const { return this->gp[esp] + off; }

    void move_old_first_to_ecx(std::uint32_t old_first) { this->gp[ecx] = old_first; }
    std::uint32_t clear_flags(std::uint32_t old_flags) { return this->flags.logic(old_flags & 0u, 4); }

    void finish() {
        this->ret(0x38a337u, logic::stack_cleanup_bytes);
        this->publish(0x38a337u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case node_arg_read:
            gp[eax] = v;
            break;
        case head_arg_read:
        case node_prev_reload:
        case size_arg_read:
            gp[ecx] = v;
            break;
        case head_next_read:
            gp[edx] = v;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_allocator_free_link::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x38a313u, 0x38a337u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_allocator_free_link_detail
