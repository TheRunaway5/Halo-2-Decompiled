#pragma once
// Boundary adapter for game-state aligned allocator, 127210
// (native_tu15_game_state_alloc_aligned_systems.hpp).
// ABI: [ESP+4] = size -> EAX = base + old_cursor (RET 4).
// HALO2_REFERENCE_GAME_STATE_ALLOC_ALIGNED=1 restores the translated body.
// HALO2_VERIFY_GAME_STATE_ALLOC_ALIGNED=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "campaign/scripting/native_tu15_game_state_alloc_aligned_systems.hpp"

namespace halo2::native_game_state_alloc_aligned_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_game_state_alloc_aligned;
using Access = logic::game_state_alloc_aligned::Access;
using Outcome = logic::game_state_alloc_aligned::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_GAME_STATE_ALLOC_ALIGNED"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_GAME_STATE_ALLOC_ALIGNED"); return v; }
enum Branch : unsigned { allocated, branch_count };
static_assert(unsigned(Outcome::allocated) == Branch::allocated);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Game state alloc aligned"}; return v; }

template<class State, class CrcUpdate> struct Adapter : Port<State> {
    CrcUpdate crc_update;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, CrcUpdate u)
        : Port<State>(s, c, t, {}), crc_update(u) {}

    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }
    std::uint32_t new_cursor() const { return this->gp[ecx]; }

    std::uint32_t instruction(Access a, std::uint32_t) const {
        switch (a) {
        case Access::arg_size_read: return 0x127210u;
        case Access::cursor_read: return 0x127214u;
        case Access::base_read: return 0x12721au;
        case Access::aligned_size_store: return 0x12722du;
        case Access::cursor_write: return 0x12723fu;
        }
        return 0x127210u;
    }

    std::uint32_t align_and_advance(std::uint32_t raw_size, std::uint32_t cursor, std::uint32_t base) {
        this->push(0x127220u, this->gp[esi]);
        std::uint32_t aligned = this->flags.plus(raw_size, logic::alignment_round_add, 4);
        aligned = this->flags.logic(aligned & logic::alignment_mask, 4);
        this->gp[eax] = aligned;
        this->push(0x127227u, this->gp[edi]);
        this->gp[esi] = cursor + base;
        this->gp[ecx] = this->flags.plus(cursor, aligned, 4);
        return aligned;
    }

    void push_crc_arg(std::uint32_t crc_global, std::uint32_t byte_count) {
        this->push(0x127231u, crc_global);
        this->gp[edi] = byte_count;
        this->gp[eax] = this->gp[esp] + 0x10u;
    }

    void call_crc_update() {
        this->call(0x127245u, 0x12724au, logic::crc_update_target, crc_update);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        switch (a) {
        case Access::arg_size_read: this->gp[eax] = value; break;
        case Access::cursor_read: this->gp[ecx] = value; break;
        case Access::base_read: this->gp[edx] = value; break;
        default: break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish(std::uint32_t cleanup_bytes) {
        this->gp[edi] = this->pop(0x12724au);
        this->gp[eax] = this->gp[esi];
        this->gp[esi] = this->pop(0x12724du);
        this->ret(0x12724eu, cleanup_bytes);
        this->publish(0x12724eu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::game_state_alloc_aligned::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class CrcUpdate>
bool bridge(State &s, Reference reference, CrcUpdate crc_update) {
    return run_owner(s, 0x127210u, 0x12724eu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, CrcUpdate>(v, c, t, crc_update);
        });
}
} // namespace halo2::native_game_state_alloc_aligned_detail
