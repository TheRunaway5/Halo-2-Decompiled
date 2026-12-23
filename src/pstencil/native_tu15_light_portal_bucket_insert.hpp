#pragma once
// Boundary adapter for portal cluster hash bucket insert, 176990
// (native_tu15_light_portal_bucket_insert_systems.hpp).
// ABI: custom register call (AX=bucket key, EDX=table, SI=item index), RET 0.
// HALO2_REFERENCE_LIGHT_PORTAL_BUCKET_INSERT=1 restores the translated body.
// HALO2_VERIFY_LIGHT_PORTAL_BUCKET_INSERT=1 records the native run and replays
// the unmodified translated body against it.
#include "pstencil/native_tu15_light_portal_bucket_insert_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>

namespace halo2::native_light_portal_bucket_insert_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_light_portal_bucket_insert;
using Outcome = logic::light_portal_bucket_insert::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_LIGHT_PORTAL_BUCKET_INSERT");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_LIGHT_PORTAL_BUCKET_INSERT");
    return v;
}
enum Branch : unsigned { insert_new_bucket, prepend_existing_bucket, branch_count };
static_assert(unsigned(Outcome::prepend_existing_bucket) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Light portal bucket insert"}; return v; }

template<class State>
struct Adapter : Port<State> {
    static void set_low_word(std::uint32_t &reg, std::uint32_t v) { reg = (reg & 0xffff0000u) | (v & 0xffffu); }
    std::uint32_t ret_pc = 0x1769d7u;

    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    static std::uint32_t sign_extend16(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::int16_t(v & 0xffffu)));
    }

    bool test_bucket_occupied() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[eax] = sign_extend16(gp[eax]);
        this->push(0x176993u, gp[edi]);
        gp[ecx] = flags.logic(gp[eax] & 0x1fu, 4);
        gp[edi] = flags.shift(1u, gp[ecx] & 0xffu, 4);
        gp[ecx] = flags.right(gp[eax], 5u, 4, true);
        const std::uint32_t word = this->read(0x1769a5u, gp[edx] + gp[ecx] * 4u, 4);
        flags.logic(word & gp[edi], 4);
        gp[ecx] = sign_extend16(gp[esi]);
        return !flags.zf;
    }

    void insert_into_empty_bucket() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        this->store(0x1769adu, logic::kNextOffset + gp[edx] + gp[ecx] * 2u, 2, logic::kSentinel);
        gp[ecx] = flags.right(gp[eax], 5u, 4, true);
        this->store(0x1769bcu, logic::kHeadsOffset + gp[edx] + gp[eax] * 2u, 2, gp[esi] & 0xffffu);
        gp[edx] = gp[edx] + gp[ecx] * 4u;
        gp[ecx] = flags.logic(gp[eax] & 0x1fu, 4);
        gp[eax] = flags.shift(1u, gp[ecx] & 0xffu, 4);
        gp[ecx] = this->read(0x1769d0u, gp[edx], 4);
        gp[edi] = this->pop(0x1769d2u);
        gp[ecx] = flags.logic(gp[ecx] | gp[eax], 4);
        this->store(0x1769d5u, gp[edx], 4, gp[ecx]);
        ret_pc = 0x1769d7u;
    }

    void prepend_to_occupied_bucket() {
        auto &gp = this->gp;
        const std::uint32_t old_head = this->read(0x1769d8u, logic::kHeadsOffset + gp[edx] + gp[eax] * 2u, 2);
        set_low_word(gp[edi], old_head);
        this->store(0x1769ddu, logic::kNextOffset + gp[edx] + gp[ecx] * 2u, 2, gp[edi] & 0xffffu);
        gp[edi] = this->pop(0x1769e5u);
        this->store(0x1769e6u, logic::kHeadsOffset + gp[edx] + gp[eax] * 2u, 2, gp[esi] & 0xffffu);
        ret_pc = 0x1769ebu;
    }

    void run() {
        const auto outcome = logic::light_portal_bucket_insert::insert(*this);
        this->reached(unsigned(outcome));
        this->ret(ret_pc, 0u);
        this->publish(ret_pc);
    }
};

template<class State, class Reference>
inline bool bridge(State &s, Reference &&reference) {
    return run_owner(
        s, 0x176990u, 0x1769ebu, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State>{v, c, t};
        });
}
} // namespace halo2::native_light_portal_bucket_insert_detail
