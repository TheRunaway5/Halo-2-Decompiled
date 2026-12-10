#pragma once
// Boundary adapter for player departure identity match and removal, 88C50
// (native_tu15_player_departure_match_and_remove_systems.hpp).
// ABI: EAX = departure_request* -> AL = 1 if removed via 155920 else 0, RET 0.
// HALO2_REFERENCE_PLAYER_DEPARTURE_MATCH_AND_REMOVE=1 restores the translated body.
// HALO2_VERIFY_PLAYER_DEPARTURE_MATCH_AND_REMOVE=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/units/native_tu15_player_departure_match_and_remove_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_player_departure_match_and_remove_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_player_departure_match_and_remove;
using Access = logic::player_departure_match_and_remove::Access;
using Outcome = logic::player_departure_match_and_remove::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_PLAYER_DEPARTURE_MATCH_AND_REMOVE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_PLAYER_DEPARTURE_MATCH_AND_REMOVE"); return v; }
enum Branch : unsigned {
    player_not_found,
    identity_mismatch,
    already_departed,
    removed_player,
    branch_count,
};
static_assert(unsigned(Outcome::removed_player) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Player departure match and remove"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x88c52u, 0x88c5bu, 0x88c69u, 0x88c6eu, 0x88c71u, 0x88c79u,
    0x88c93u, 0x88c93u, 0x88c97u, 0x88ca6u, 0x88ca9u, 0x88cafu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::handle_salt_read) + 1u);

template<class State, class TeardownChild> struct Adapter : Port<State> {
    TeardownChild &teardown_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, TeardownChild &tc)
        : Port<State>(s, c, t, {}), teardown_child(tc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esi_val() const { return this->gp[esi]; }
    std::uint32_t edi_val() const { return this->gp[edi]; }
    std::uint32_t step4() const { return (this->s.other_flags & 0x400u) ? 0xfffffffcu : 4u; }

    void push_ebx_ebp() {
        this->push(0x88c50u, this->gp[ebx]);
        this->push(0x88c51u, this->gp[ebp]);
    }
    std::uint32_t save_req_ptr() {
        this->push(0x88c58u, this->gp[esi]);
        this->gp[esi] = this->gp[eax];
        return this->gp[esi];
    }
    bool init_lookup_and_check_index(std::uint32_t pidx, std::uint32_t invalid) {
        this->gp[ebx] = this->flags.logic(this->gp[ebx] ^ this->gp[ebx], 4);
        this->flags.minus(pidx, invalid, 4);
        this->push(0x88c62u, this->gp[edi]);
        if (this->flags.zf) return false;
        this->flags.logic(pidx & pidx, 4);
        return this->flags.sf == this->flags.of;
    }
    bool is_signed_lt(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        return this->flags.sf != this->flags.of;
    }
    std::uint32_t compute_player_ptr(std::uint32_t stride, std::uint32_t pidx, std::uint32_t data) {
        this->gp[eax] = this->flags.product(stride, pidx);
        this->gp[eax] = this->flags.plus(this->gp[eax], data, 4);
        return this->gp[eax];
    }
    bool is_salt_zero(std::uint16_t salt) {
        this->flags.minus(salt, std::uint16_t(this->gp[ebx] & 0xffffu), 2);
        return this->flags.zf;
    }
    std::uint32_t accept_player_ptr(std::uint32_t cand) {
        this->gp[ebx] = cand;
        return this->gp[ebx];
    }
    bool clear_al_and_has_player(std::uint32_t player) {
        const std::uint8_t al0 = std::uint8_t(this->gp[eax] & 0xffu);
        const std::uint8_t z = std::uint8_t(this->flags.logic(al0 ^ al0, 1) & 0xffu);
        this->gp[eax] = (this->gp[eax] & ~0xffu) | z;
        this->flags.logic(player & player, 4);
        return !this->flags.zf;
    }
    void prepare_identity_compare(std::uint32_t req_id, std::uint32_t player_id, std::uint32_t dwords) {
        this->gp[edi] = req_id;
        this->gp[ecx] = dwords;
        this->gp[esi] = player_id;
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
    }
    bool step_dword_compare(std::uint32_t lhs, std::uint32_t rhs) {
        this->flags.minus(lhs, rhs, 4);
        const std::uint32_t d = step4();
        this->gp[esi] += d;
        this->gp[edi] += d;
        --this->gp[ecx];
        return this->flags.zf;
    }
    bool last_compare_equal() const { return this->flags.zf; }
    bool is_departed(std::uint8_t fl, std::uint8_t mask) {
        this->flags.logic(fl & mask, 1);
        return !this->flags.zf;
    }
    bool init_handle_and_is_valid_index(std::uint32_t pidx, std::uint32_t invalid) {
        this->gp[eax] = invalid;
        this->flags.minus(pidx, this->gp[eax], 4);
        return !this->flags.zf;
    }
    std::uint32_t compute_handle_entry_addr(std::uint32_t stride, std::uint32_t pidx, std::uint32_t data) {
        this->gp[ecx] = this->flags.product(stride, pidx);
        return this->gp[ecx] + data;
    }
    std::uint32_t compose_handle(std::uint16_t salt, std::uint32_t pidx) {
        this->gp[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(salt)));
        this->gp[eax] = this->flags.shift(this->gp[eax], 0x10u, 4);
        this->gp[eax] = this->flags.logic(this->gp[eax] | pidx, 4);
        return this->gp[eax];
    }
    void call_teardown_and_finish_true(std::uint32_t handle, std::uint32_t target) {
        this->push(0x88cb8u, handle);
        this->call(0x88cb9u, 0x88cbeu, target, teardown_child);
        this->gp[edi] = this->pop(0x88cbeu);
        this->gp[esi] = this->pop(0x88cbfu);
        this->gp[ebp] = this->pop(0x88cc0u);
        this->gp[eax] = (this->gp[eax] & ~0xffu) | 1u;
        this->gp[ebx] = this->pop(0x88cc3u);
        this->ret(0x88cc4u, 0u);
        this->publish(0x88cc4u);
    }
    void finish_false_clear_al() {
        const std::uint8_t al0 = std::uint8_t(this->gp[eax] & 0xffu);
        const std::uint8_t z = std::uint8_t(this->flags.logic(al0 ^ al0, 1) & 0xffu);
        this->gp[eax] = (this->gp[eax] & ~0xffu) | z;
        finish_false_no_clear();
    }
    void finish_false_no_clear() {
        this->gp[edi] = this->pop(0x88cc7u);
        this->gp[esi] = this->pop(0x88cc8u);
        this->gp[ebp] = this->pop(0x88cc9u);
        this->gp[ebx] = this->pop(0x88ccau);
        this->ret(0x88ccbu, 0u);
        this->publish(0x88ccbu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case players_table_ptr_read: this->gp[ebp] = v; break;
        case req_player_index_read: this->gp[edx] = v; break;
        case players_stride_read:
        case handle_data_read: this->gp[eax] = v; break;
        case players_data_read: this->gp[edi] = v; break;
        case handle_stride_read: this->gp[ecx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::player_departure_match_and_remove::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class TeardownChild>
bool bridge(State &s, Reference reference, TeardownChild teardown_child) {
    return run_owner(s, 0x88c50u, 0x88ccbu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, TeardownChild>(v, c, t, teardown_child);
        });
}
} // namespace halo2::native_player_departure_match_and_remove_detail
