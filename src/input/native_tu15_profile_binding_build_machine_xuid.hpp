#pragma once
// Boundary adapter for synthetic machine-based XUID builder, 14DF40
// (native_tu15_profile_binding_build_machine_xuid_systems.hpp).
// ABI: ecx=out_xuid*, stack (slot_id) -> void, RET 4.
// HALO2_REFERENCE_PROFILE_BINDING_BUILD_MACHINE_XUID=1 restores the translated body.
// HALO2_VERIFY_PROFILE_BINDING_BUILD_MACHINE_XUID=1 records and replays against reference.
#include "input/native_tu15_profile_binding_build_machine_xuid_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "input/native_tu15_profile_binding_port.hpp"

namespace halo2::native_profile_binding_build_machine_xuid_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_profile_binding_build_machine_xuid;
using Access = logic::profile_binding_build_machine_xuid::Access;
using Outcome = logic::profile_binding_build_machine_xuid::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_PROFILE_BINDING_BUILD_MACHINE_XUID"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_PROFILE_BINDING_BUILD_MACHINE_XUID"); return v; }
enum Branch : unsigned { built, branch_count };
static_assert(unsigned(Outcome::built) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Profile binding build machine XUID"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x14df44u, 0x14df46u, 0x14df49u, 0x14df4cu, 0x14df5eu,
    0x14df6bu, 0x14df7eu, 0x14df91u, 0x14dfa4u, 0x14dfb7u,
    0x14dfc9u, 0x14dfcdu, 0x14dfcfu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::out_tag_write) + 1u);

template<class State, bool PublishInstructions = false>
struct Adapter : native_profile_binding_detail::Port<State, PublishInstructions> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : native_profile_binding_detail::Port<State, PublishInstructions>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_val() const { return this->gp[esp]; }

    void shld32(std::uint32_t &dst, std::uint32_t src, unsigned count) {
        const auto x = (dst << count) | (src >> (32u - count));
        this->flags.cf = ((dst >> (32u - count)) & 1u) != 0u;
        this->flags.af = false;
        this->flags.result(x, 4);
        dst = x;
    }

    std::uint32_t zero_eax_and_get_out() {
        this->at(0x14df40u);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->at(0x14df42u);
        this->gp[edx] = this->gp[ecx];
        return this->gp[edx];
    }
    void shift_first_byte(std::uint8_t) {
        this->at(0x14df53u);
        this->gp[edx] = (std::int32_t(this->gp[eax]) < 0) ? 0xffffffffu : 0u;
        this->push(0x14df54u, this->gp[esi]);
        this->at(0x14df55u);
        shld32(this->gp[edx], this->gp[eax], 8u);
        this->at(0x14df59u);
        this->gp[eax] = this->flags.shift(this->gp[eax], 8u, 4);
        this->at(0x14df5cu);
        this->gp[esi] = this->gp[eax];
    }
    void merge_second_byte(std::uint8_t) {
        this->push(0x14df65u, this->gp[edi]);
        this->at(0x14df66u);
        this->gp[edi] = this->gp[edx];
        this->at(0x14df68u);
        this->gp[edx] = (std::int32_t(this->gp[eax]) < 0) ? 0xffffffffu : 0u;
        this->at(0x14df69u);
        this->gp[esi] = this->flags.logic(this->gp[esi] | this->gp[eax], 4);
    }
    void shift_and_merge_byte(std::uint8_t, std::uint32_t site) {
        this->at(site);
        this->gp[edi] = this->flags.logic(this->gp[edi] | this->gp[edx], 4);
        this->at(site + 2);
        shld32(this->gp[edi], this->gp[esi], 8u);
        this->at(site + 6);
        this->gp[esi] = this->flags.shift(this->gp[esi], 8u, 4);
        this->at(site + 9);
        this->gp[edx] = (std::int32_t(this->gp[eax]) < 0) ? 0xffffffffu : 0u;
        this->at(site + 10);
        this->gp[esi] = this->flags.logic(this->gp[esi] | this->gp[eax], 4);
    }
    void shift_and_merge_slot(std::uint32_t, std::uint32_t &lo, std::uint32_t &hi) {
        this->at(0x14dfbbu);
        this->gp[edi] = this->flags.logic(this->gp[edi] | this->gp[edx], 4);
        this->at(0x14dfbdu);
        shld32(this->gp[edi], this->gp[esi], 16u);
        this->at(0x14dfc1u);
        this->gp[edx] = (std::int32_t(this->gp[eax]) < 0) ? 0xffffffffu : 0u;
        this->at(0x14dfc2u);
        this->gp[esi] = this->flags.shift(this->gp[esi], 16u, 4);
        this->at(0x14dfc5u);
        this->gp[edi] = this->flags.logic(this->gp[edi] | this->gp[edx], 4);
        this->at(0x14dfc7u);
        this->gp[esi] = this->flags.logic(this->gp[esi] | this->gp[eax], 4);
        lo = this->gp[esi];
        hi = this->gp[edi];
    }
    void pop_edi() { this->gp[edi] = this->pop(0x14dfccu); }
    void finish(std::uint32_t pop_bytes) {
        this->gp[esi] = this->pop(0x14dfd6u);
        this->ret(0x14dfd7u, pop_bytes);
        this->publish(0x14dfd7u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case mac_byte5_read:
        case mac_byte4_read:
        case mac_byte3_read:
        case mac_byte2_read:
        case mac_byte1_read:
        case mac_byte0_read: this->gp[eax] = v & 0xffu; break;
        case arg_slot_read: this->gp[eax] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::profile_binding_build_machine_xuid::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State>
void run_native(State &s) {
    Adapter<State, true> owner(s, nullptr, nullptr);
    owner.run();
}

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x14df40u, 0x14dfd7u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State>(v, c, t);
        });
}
} // namespace halo2::native_profile_binding_build_machine_xuid_detail
