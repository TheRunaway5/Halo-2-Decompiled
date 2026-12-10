#pragma once
// Boundary adapter for CTF active slot lookup by player ID, 15B3B0
// (native_tu15_ctf_activation_find_player_slot_systems.hpp).
// ABI: stdcall(target_id) -> eax=slot index 0..8 or -1, RET 4.
// HALO2_REFERENCE_CTF_ACTIVATION_FIND_PLAYER_SLOT=1 restores translated body.
// HALO2_VERIFY_CTF_ACTIVATION_FIND_PLAYER_SLOT=1 verifies against reference.
#include "gameplay/multiplayer/native_tu15_ctf_activation_find_player_slot_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ctf_activation_find_player_slot_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ctf_activation_find_player_slot;
using Access = logic::ctf_activation_find_player_slot::Access;
using Outcome = logic::ctf_activation_find_player_slot::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CTF_ACTIVATION_FIND_PLAYER_SLOT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CTF_ACTIVATION_FIND_PLAYER_SLOT"); return v; }
enum Branch : unsigned { found_lane0, found_lane1, found_lane2, not_found, branch_count };
static_assert(unsigned(Outcome::not_found) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"CTF activation find player slot"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x15b3b3u, 0x15b3ceu, 0x15b3e4u, 0x15b3e8u, 0x15b3fau,
    0x15b40eu, 0x15b411u, 0x15b420u, 0x15b436u, 0x15b43au,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::arg_l2_r) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::globals_r) this->gp[esi] = v;
        else if (a == Access::mask_l0_r || a == Access::mask_l1_r || a == Access::mask_l2_r) this->gp[ebx] = v & 0xffffu;
        else if (a == Access::slot_l0_r || a == Access::slot_l1_r || a == Access::slot_l2_r) {
            this->gp[ecx] = std::uint32_t(std::int32_t(std::int16_t(v & 0xffffu)));
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void prolog_push() {
        this->push(0x15b3b0u, this->gp[ebx]);
        this->push(0x15b3b1u, this->gp[ebp]);
        this->push(0x15b3b2u, this->gp[esi]);
    }
    void init_scan(std::uint32_t cursor) {
        this->push(0x15b3b9u, this->gp[edi]);
        this->gp[eax] = this->flags.logic(0u, 4);
        this->gp[edx] = 2u;
        this->gp[edi] = cursor;
    }
    bool in_range_l0(std::uint32_t d) {
        this->flags.minus(d, 2u, 4);
        if (this->flags.sf != this->flags.of) return false;
        this->flags.minus(d, 0xbu, 4);
        return this->flags.sf != this->flags.of;
    }
    bool bit_active(std::uint16_t mask, std::uint32_t bit_idx) {
        this->gp[ecx] = bit_idx;
        this->gp[ebp] = this->flags.shift(1u, std::uint8_t(bit_idx & 0xffu), 4);
        this->flags.logic(this->gp[ebp] & std::uint32_t(mask), 4);
        const std::uint8_t nz = this->flags.zf ? 0u : 1u;
        this->gp[ecx] = (this->gp[ecx] & 0xffffff00u) | nz;
        this->flags.logic(nz & nz, 1);
        return !this->flags.zf;
    }
    std::uint32_t compute_l1_idx(std::uint32_t d) {
        this->gp[ecx] = d - 1u;
        return this->gp[ecx];
    }
    bool in_range_l1(std::uint32_t c) {
        this->flags.logic(c & c, 4);
        if (this->flags.sf != this->flags.of) return false;
        this->flags.minus(c, 9u, 4);
        return this->flags.sf != this->flags.of;
    }
    bool bit_active_l1(std::uint16_t mask, std::uint32_t bit_idx) {
        this->gp[ebp] = this->flags.shift(1u, std::uint8_t(bit_idx & 0xffu), 4);
        this->flags.logic(this->gp[ebp] & std::uint32_t(mask), 4);
        const std::uint8_t nz = this->flags.zf ? 0u : 1u;
        this->gp[ecx] = (this->gp[ecx] & 0xffffff00u) | nz;
        this->flags.logic(nz & nz, 1);
        return !this->flags.zf;
    }
    bool in_range_l2(std::uint32_t d) {
        this->flags.logic(d & d, 4);
        if (this->flags.sf != this->flags.of) return false;
        this->flags.minus(d, 9u, 4);
        return this->flags.sf != this->flags.of;
    }
    bool match_slot(std::uint32_t slot_val16, std::uint32_t target) {
        const std::uint32_t se = std::uint32_t(std::int32_t(std::int16_t(slot_val16 & 0xffffu)));
        this->flags.minus(se, target, 4);
        return this->flags.zf;
    }
    std::uint32_t inc_eax(std::uint32_t v) {
        this->gp[eax] = this->flags.increment(v, 4, false);
        return this->gp[eax];
    }
    std::uint32_t add_eax2(std::uint32_t v) {
        this->gp[eax] = this->flags.plus(v, 2u, 4);
        return this->gp[eax];
    }
    bool step_group(std::uint32_t &d, std::uint32_t &a, std::uint32_t &cur) {
        d = this->flags.plus(d, 3u, 4);
        a = this->flags.plus(a, 3u, 4);
        cur = this->flags.plus(cur, 6u, 4);
        this->gp[edx] = d;
        this->gp[eax] = a;
        this->gp[edi] = cur;
        this->flags.minus(d, 0xbu, 4);
        return this->flags.sf != this->flags.of;
    }
    void finish(std::uint32_t res) {
        this->flags.minus(res, logic::kMaxSlots, 4);
        this->gp[edi] = this->pop(0x15b45du);
        this->gp[esi] = this->pop(0x15b45eu);
        this->gp[ebp] = this->pop(0x15b45fu);
        this->gp[ebx] = this->pop(0x15b460u);
        if (this->flags.zf) {
            this->gp[eax] = this->flags.logic(this->gp[eax] | 0xffffffffu, 4);
        }
        this->ret(0x15b466u, 4u);
        this->publish(0x15b466u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ctf_activation_find_player_slot::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x15b3b0u, 0x15b466u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_ctf_activation_find_player_slot_detail
