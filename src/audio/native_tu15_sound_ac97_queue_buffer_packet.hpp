#pragma once
// Boundary adapter for AC97 channel PRD packet enqueuer, 38EF59
// (native_tu15_sound_ac97_queue_buffer_packet_systems.hpp).
// ABI: thiscall(ecx=channel, phys_addr, byte_len) -> void, direct child 38EDF4, RET 8.
// HALO2_REFERENCE_SOUND_AC97_QUEUE_BUFFER_PACKET=1 restores translated body.
// HALO2_VERIFY_SOUND_AC97_QUEUE_BUFFER_PACKET=1 verifies against reference.
#include "audio/native_tu15_sound_ac97_queue_buffer_packet_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_ac97_queue_buffer_packet_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_ac97_queue_buffer_packet;
using Access = logic::sound_ac97_queue_buffer_packet::Access;
using Outcome = logic::sound_ac97_queue_buffer_packet::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_AC97_QUEUE_BUFFER_PACKET"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_AC97_QUEUE_BUFFER_PACKET"); return v; }
enum Branch : unsigned { queued_direct, queued_after_clearing_pending_flag, branch_count };
static_assert(unsigned(Outcome::queued_after_clearing_pending_flag) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound AC97 queue buffer packet"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38ef5eu, 0x38ef5eu,
    0x38ef6du, 0x38ef77u, 0x38ef77u, 0x38ef7au,
    0x38ef7du, 0x38ef80u, 0x38ef83u, 0x38ef86u, 0x38ef91u,
    0x38ef94u, 0x38ef97u, 0x38ef9cu,
    0x38efa1u, 0x38efa8u, 0x38efa8u,
    0x38efaeu, 0x38efb5u, 0x38efb5u,
    0x38efb9u, 0x38efc0u, 0x38efc0u,
    0x38efc6u, 0x38efd4u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::civ_for_call_r) + 1u);

template<class State, class Route, class CSetIndices>
struct Adapter : Port<State> {
    Route &route;
    CSetIndices &c_set_indices;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r, CSetIndices &csi)
        : Port<State>(s, c, t, {}), route(r), c_set_indices(csi) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::flags_r: this->gp[eax] = v; break;
        case Access::civ_r: case Access::count_for_call_r: case Access::civ_for_call_r:
            set_low_byte(this->gp[eax], v); break;
        case Access::prd1_r: case Access::len_arg_r: case Access::prd3_r:
        case Access::prd4_r: case Access::prd5_r:
            this->gp[ecx] = v; break;
        case Access::phys_arg_r: case Access::prd2_r: this->gp[edx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t prolog_frame() {
        this->push(0x38ef59u, this->gp[Register::ebp]);
        this->gp[Register::ebp] = this->gp[esp];
        this->push(0x38ef5cu, this->gp[ecx]);
        this->push(0x38ef5du, this->gp[ecx]);
        return this->gp[Register::ebp];
    }
    std::uint32_t zero_with_and(std::uint32_t v) { return this->flags.logic(v & 0u, 4); }
    std::uint32_t prolog_lock() {
        this->push(0x38ef62u, this->gp[esi]);
        this->gp[esi] = this->gp[ecx];
        this->gp[ecx] = this->gp[Register::ebp] - 8u;
        this->call_routed(route, 0x38ef68u, 0x38ef6du, logic::kLockAcquireTarget);
        return this->gp[esi];
    }
    bool test_pending_flag(std::uint32_t fl) {
        this->flags.logic((fl & 0xffu) & 2u, 1);
        return !this->flags.zf;
    }
    std::uint32_t clear_pending_bit(std::uint32_t fl) {
        this->gp[eax] = this->flags.logic(fl & 0xfffffffdu, 4);
        return this->gp[eax];
    }
    std::uint8_t dec8(std::uint8_t v) { return std::uint8_t(this->flags.increment(v, 1, true)); }
    std::uint8_t add8_al(std::uint8_t civ, std::uint8_t cnt) {
        const std::uint32_t s = this->flags.plus(civ, cnt, 1);
        set_low_byte(this->gp[eax], s);
        return std::uint8_t(s);
    }
    std::uint32_t compute_slot_off(std::uint8_t sum) {
        const std::uint32_t masked = this->flags.logic(sum & 0x1fu, 1);
        set_low_byte(this->gp[eax], masked);
        this->gp[eax] = low_byte(this->gp[eax]);
        this->gp[eax] = this->flags.shift(this->gp[eax], 3u, 4);
        return this->gp[eax];
    }
    std::uint16_t shr1_ecx(std::uint32_t byte_len) {
        this->gp[ecx] = this->flags.right(byte_len, 1u, 4, false);
        return std::uint16_t(this->gp[ecx]);
    }
    std::uint32_t lea_ecx(std::uint32_t p) { this->gp[ecx] = p; return p; }
    std::uint32_t lea_eax(std::uint32_t p) { this->gp[eax] = p; return p; }
    std::uint16_t and16_c000(std::uint16_t v) { return std::uint16_t(this->flags.logic(v & 0xc000u, 2)); }
    std::uint8_t or8(std::uint8_t v, std::uint8_t bits) { return std::uint8_t(this->flags.logic(v | bits, 1)); }
    void zero_eax() { this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4); }
    void push_set_indices_args1(std::uint32_t ch, std::uint8_t cnt2) {
        const std::uint32_t inc = this->flags.increment(cnt2, 1, false);
        set_low_byte(this->gp[eax], inc);
        this->push(0x38efcbu, 1u);
        this->push(0x38efcdu, 0u);
        this->gp[ecx] = ch;
        this->push(0x38efd1u, this->gp[eax]);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
    }
    void call_set_indices(std::uint8_t) {
        this->push(0x38efd7u, this->gp[eax]);
        this->call(0x38efd8u, 0x38efddu, logic::kSetIndicesTarget, c_set_indices);
    }
    void unlock_and_return() {
        this->gp[ecx] = this->gp[Register::ebp] - 8u;
        this->call_routed(route, 0x38efe0u, 0x38efe5u, logic::kLockReleaseTarget);
        this->gp[esi] = this->pop(0x38efe5u);
        this->gp[esp] = this->gp[Register::ebp];
        this->gp[Register::ebp] = this->pop(0x38efe6u);
        this->ret(0x38efe7u, 8u);
        this->publish(0x38efe7u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::sound_ac97_queue_buffer_packet::run(memory, *this)));
    }
};

template<class State, class Reference, class Route, class CSetIndices>
bool bridge(State &s, Reference reference, Route route, CSetIndices c_set_indices) {
    return run_owner(s, 0x38ef59u, 0x38efe7u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, CSetIndices>(v, c, t, route, c_set_indices);
        });
}
} // namespace halo2::native_sound_ac97_queue_buffer_packet_detail
