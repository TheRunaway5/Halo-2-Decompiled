#pragma once
// Boundary adapter for Havok BV-tree updateChildAgents, 2F3DE0.
// ABI: __thiscall(agent=ECX, bodyA=[EBP+8], bodyB=[EBP+C], input=[EBP+10], createFn=[EBP+14]), RET 0x10.
#include "physics/collision/native_tu15_collision_query_bv_tree_update_child_agents_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstdint>

namespace halo2::native_collision_query_bv_tree_update_child_agents_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_collision_query_bv_tree_update_child_agents;
using Outcome = logic::collision_query_bv_tree_update_child_agents::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_COLLISION_QUERY_BV_TREE_UPDATE_CHILD_AGENTS");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_COLLISION_QUERY_BV_TREE_UPDATE_CHILD_AGENTS");
    return v;
}
enum Branch : unsigned {
    inplace_no_change,
    inplace_remove_and_insert,
    merge_empty_or_keep,
    merge_create_and_destroy,
    merge_realloc_entries,
    hits_heap_freed,
    branch_count,
};
static_assert(unsigned(Outcome::hits_heap_freed) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Collision query BV-tree updateChildAgents"}; return v; }

struct MergeResult {
    bool changed{false};
    bool reallocated{false};
};

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    void prologue_and_query_aabb() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        const auto fs = this->s.fs_base;

        this->push(0x2f3de0u, gp[ebp]);
        gp[ebp] = gp[esp];
        gp[esp] = flags.logic(gp[esp] & 0xfffffff0u, 4);
        this->push(0x2f3de6u, 0xffffffffu);
        this->push(0x2f3de8u, logic::kSehHandler);
        gp[eax] = this->read(0x2f3dedu, fs, 4);
        this->push(0x2f3df3u, gp[eax]);
        this->store(0x2f3df4u, fs, 4, gp[esp]);
        gp[esp] = flags.minus(gp[esp], logic::kFrameBytes, 4);
        this->push(0x2f3e01u, gp[ebx]);
        gp[ebx] = this->read(0x2f3e02u, gp[ebp] + 8u, 4);
        this->push(0x2f3e05u, gp[esi]);
        this->push(0x2f3e06u, gp[edi]);
        gp[edi] = this->read(0x2f3e07u, gp[ebp] + 0xcu, 4);
        gp[esi] = gp[ecx];
        gp[ecx] = this->read(0x2f3e0cu, gp[ebp] + 0x10u, 4);
        gp[eax] = gp[esp] + 0x40u;
        this->push(0x2f3e13u, gp[eax]);
        this->push(0x2f3e14u, gp[ecx]);
        this->push(0x2f3e15u, gp[edi]);
        this->push(0x2f3e16u, gp[ebx]);
        this->store(0x2f3e17u, gp[esp] + 0x34u, 4, gp[esi]);
        this->call_routed(route, 0x2f3e1bu, 0x2f3e20u, logic::kComputeSweptAabbTarget);

        xmm[0] = this->read_vector(0x2f3e20u, gp[esp] + 0x50u);
        this->store_vector(0x2f3e25u, gp[esi] + 0x20u, xmm[0]);
        xmm[0] = this->read_vector(0x2f3e29u, gp[esp] + 0x60u);
        gp[edx] = gp[esp] + 0x19cu;
        gp[eax] = flags.logic(gp[eax] ^ gp[eax], 4);
        this->store_vector(0x2f3e37u, gp[esi] + 0x30u, xmm[0]);
        gp[edi] = this->read(0x2f3e3bu, gp[edi], 4);
        gp[esp] = flags.plus(gp[esp], 0x10u, 4);
        this->store(0x2f3e40u, gp[esp] + 0x180u, 4, gp[edx]);
        this->store(0x2f3e47u, gp[esp] + 0x184u, 4, gp[eax]);
        this->store(0x2f3e4eu, gp[esp] + 0x188u, 4, logic::kInplaceCapacityFlags);
        gp[ecx] = gp[esp] + 0x180u;
        this->push(0x2f3e60u, gp[ecx]);
        gp[edx] = gp[esp] + 0x44u;
        this->store(0x2f3e65u, gp[esp] + 0x3a0u, 4, gp[eax]);
        gp[eax] = this->read(0x2f3e6cu, gp[edi], 4);
        this->push(0x2f3e6eu, gp[edx]);
        gp[ecx] = gp[edi];
        const auto query_aabb = this->read(0x2f3e71u, gp[eax] + logic::kVtableQueryAabbOff, 4);
        this->call_routed(route, 0x2f3e71u, 0x2f3e74u, query_aabb);

        gp[eax] = this->read(0x2f3e74u, gp[esp] + 0x184u, 4);
        flags.minus(gp[eax], 1u, 4);
        gp[edi] = this->read(0x2f3e7eu, gp[edi] + 0xcu, 4);
        this->store(0x2f3e81u, gp[esp] + 0x1cu, 1, 0u);
        if (!(flags.zf || (flags.sf != flags.of))) {
            gp[ecx] = this->read(0x2f3e88u, gp[esp] + 0x1cu, 4);
            gp[edx] = this->read(0x2f3e8cu, gp[esp] + 0x180u, 4);
            this->push(0x2f3e93u, gp[ecx]);
            gp[eax] = flags.increment(gp[eax], 4, true);
            this->push(0x2f3e95u, gp[eax]);
            this->push(0x2f3e96u, 0u);
            this->push(0x2f3e98u, gp[edx]);
            this->call_routed(route, 0x2f3e99u, 0x2f3e9eu, logic::kSortShapeKeysTarget);
            gp[eax] = this->read(0x2f3e9eu, gp[esp] + 0x194u, 4);
            gp[esp] = flags.plus(gp[esp], 0x10u, 4);
        }
    }

    bool prepare_update_mode() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[ecx] = this->read(0x2f3ea8u, gp[ebx] + 8u, 4);
        this->store(0x2f3eabu, gp[esp] + 0x6cu, 4, gp[ecx]);
        set_low_byte(gp[ecx], this->read(0x2f3eafu, logic::globals::kInplaceUpdateFlag, 1));
        flags.logic((gp[ecx] & 0xffu) & (gp[ecx] & 0xffu), 1);
        this->store(0x2f3eb7u, gp[esp] + 0x70u, 4, gp[ebx]);
        this->store(0x2f3ebbu, gp[esp] + 0x60u, 4, gp[edi]);
        return !flags.zf;
    }

    bool run_inplace_update() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        bool changed = false;

        gp[edx] = this->read(0x2f3ec5u, gp[esi] + 8u, 4);
        gp[eax] = this->read(0x2f3ec8u, gp[esi] + 0x10u, 4);
        gp[edi] = this->read(0x2f3ecbu, gp[esi] + 0xcu, 4);
        gp[ecx] = this->read(0x2f3eceu, gp[esp] + 0x180u, 4);
        gp[esi] = flags.plus(gp[esi], 0xcu, 4);
        gp[eax] = gp[eax] + gp[eax] * 2u;
        this->store(0x2f3edbu, gp[esp] + 0x24u, 4, gp[edx]);
        gp[edx] = gp[edi] + gp[eax] * 4u;
        flags.minus(gp[edi], gp[edx], 4);
        gp[eax] = this->read(0x2f3ee4u, gp[esp] + 0x184u, 4);
        gp[eax] = gp[ecx] + gp[eax] * 4u;
        this->store(0x2f3eeeu, gp[esp] + 0x20u, 4, gp[edx]);
        gp[ebx] = gp[ecx];
        this->store(0x2f3ef4u, gp[esp] + 0x1cu, 4, gp[eax]);

        if (!flags.zf) {
            for (;;) {
                flags.minus(gp[ebx], gp[eax], 4);
                bool matched = false;
                if (!flags.zf) {
                    gp[edx] = this->read(0x2f3f04u, gp[edi], 4);
                    flags.minus(gp[edx], this->read(0x2f3f06u, gp[ebx], 4), 4);
                    if (flags.zf) {
                        gp[ebx] = flags.plus(gp[ebx], 4u, 4);
                        matched = true;
                    }
                }
                if (!matched) {
                    flags.minus(gp[ecx], gp[eax], 4);
                    gp[ebx] = gp[ecx];
                    this->store(0x2f3f16u, gp[esp] + 0x10u, 4, gp[ebx]);
                    bool found = false;
                    if (!flags.zf) {
                        gp[edx] = this->read(0x2f3f1cu, gp[edi], 4);
                        for (;;) {
                            flags.minus(gp[edx], this->read(0x2f3f20u, gp[ebx], 4), 4);
                            if (flags.zf) {
                                this->store(0x2f4070u, gp[esp] + 0x10u, 4, gp[ebx]);
                                gp[ebx] = flags.plus(gp[ebx], 4u, 4);
                                found = true;
                                break;
                            }
                            gp[ebx] = flags.plus(gp[ebx], 4u, 4);
                            flags.minus(gp[ebx], gp[eax], 4);
                            if (flags.zf) {
                                this->store(0x2f3f2fu, gp[esp] + 0x10u, 4, gp[ebx]);
                                break;
                            }
                        }
                    }
                    if (!found) {
                        changed = true;
                        gp[ecx] = this->read(0x2f3f33u, gp[edi] + 8u, 4);
                        gp[eax] = this->read(0x2f3f36u, gp[ecx], 4);
                        const auto cleanup_fn = this->read(0x2f3f38u, gp[eax] + logic::kVtableCleanupAgentOff, 4);
                        this->call_routed(route, 0x2f3f38u, 0x2f3f3bu, cleanup_fn);
                        gp[ecx] = this->read(0x2f3f3bu, gp[esi] + 4u, 4);
                        gp[eax] = this->read(0x2f3f3eu, gp[esi], 4);
                        gp[ecx] = flags.increment(gp[ecx], 4, true);
                        this->store(0x2f3f41u, gp[esi] + 4u, 4, gp[ecx]);
                        gp[ecx] = gp[edi];
                        gp[ecx] = flags.minus(gp[ecx], gp[eax], 4);
                        gp[eax] = 0x2aaaaaabu;
                        {
                            const auto prod = std::int64_t(std::bit_cast<std::int32_t>(gp[eax])) *
                                              std::bit_cast<std::int32_t>(gp[ecx]);
                            gp[eax] = std::uint32_t(prod);
                            gp[edx] = std::uint32_t(std::uint64_t(prod) >> 32u);
                            flags.cf = flags.of = (prod != std::int64_t(std::bit_cast<std::int32_t>(gp[eax])));
                        }
                        gp[ecx] = this->read(0x2f3f4fu, gp[esi] + 4u, 4);
                        gp[edx] = flags.right(gp[edx], 1u, 4, true);
                        gp[eax] = gp[edx];
                        gp[eax] = flags.right(gp[eax], 0x1fu, 4, false);
                        gp[eax] = flags.plus(gp[eax], gp[edx], 4);
                        flags.minus(gp[eax], gp[ecx], 4);
                        if (flags.sf != flags.of) {
                            gp[ecx] = gp[eax] + gp[eax] * 2u;
                            gp[ecx] = flags.shift(gp[ecx], 2u, 4);
                            this->store(0x2f3f65u, gp[esp] + 0x18u, 4, gp[ecx]);
                            for (;;) {
                                gp[edx] = this->read(0x2f3f70u, gp[esi], 4);
                                gp[ecx] = flags.plus(gp[ecx], gp[edx], 4);
                                gp[edx] = gp[ecx] + 0xcu;
                                gp[ebx] = this->read(0x2f3f77u, gp[edx], 4);
                                this->store(0x2f3f79u, gp[ecx], 4, gp[ebx]);
                                gp[ebx] = this->read(0x2f3f7bu, gp[edx] + 4u, 4);
                                this->store(0x2f3f7eu, gp[ecx] + 4u, 4, gp[ebx]);
                                gp[edx] = this->read(0x2f3f81u, gp[edx] + 8u, 4);
                                this->store(0x2f3f84u, gp[ecx] + 8u, 4, gp[edx]);
                                gp[ecx] = this->read(0x2f3f87u, gp[esp] + 0x18u, 4);
                                gp[edx] = this->read(0x2f3f8bu, gp[esi] + 4u, 4);
                                gp[eax] = flags.increment(gp[eax], 4, false);
                                gp[ecx] = flags.plus(gp[ecx], 0xcu, 4);
                                flags.minus(gp[eax], gp[edx], 4);
                                this->store(0x2f3f94u, gp[esp] + 0x18u, 4, gp[ecx]);
                                if (flags.sf == flags.of) break;
                            }
                            gp[ebx] = this->read(0x2f3f9au, gp[esp] + 0x10u, 4);
                        }
                        gp[eax] = this->read(0x2f3f9eu, gp[esp] + 0x20u, 4);
                        gp[ecx] = this->read(0x2f3fa2u, gp[esp] + 0x180u, 4);
                        gp[edi] = flags.minus(gp[edi], 0xcu, 4);
                        gp[eax] = flags.minus(gp[eax], 0xcu, 4);
                        this->store(0x2f3fafu, gp[esp] + 0x20u, 4, gp[eax]);
                        gp[eax] = this->read(0x2f3fb3u, gp[esp] + 0x1cu, 4);
                    }
                }
                gp[edx] = this->read(0x2f3fb7u, gp[esp] + 0x20u, 4);
                gp[edi] = flags.plus(gp[edi], 0xcu, 4);
                flags.minus(gp[edi], gp[edx], 4);
                if (flags.zf) break;
            }
        }

        // Insertion pass
        gp[eax] = this->read(0x2f3fc6u, gp[esi] + 4u, 4);
        flags.minus(this->read(0x2f3fc9u, gp[esp] + 0x184u, 4), gp[eax], 4);
        if (flags.zf) return changed;

        gp[edi] = this->read(0x2f3fd6u, gp[esi], 4);
        gp[ebx] = this->read(0x2f3fd8u, gp[esp] + 0x184u, 4);
        gp[edx] = gp[eax] + gp[eax] * 2u;
        gp[edx] = gp[edi] + gp[edx] * 4u;
        gp[ebx] = gp[ecx] + gp[ebx] * 4u;
        flags.minus(gp[ecx], gp[ebx], 4);
        this->store(0x2f3feau, gp[esp] + 0x18u, 4, gp[edx]);
        gp[edx] = gp[ecx];
        this->store(0x2f3ff0u, gp[esp] + 0x10u, 4, gp[edx]);
        this->store(0x2f3ff4u, gp[esp] + 0x28u, 4, gp[ebx]);
        if (flags.zf) return changed;

        for (;;) {
            bool already_present = false;
            flags.minus(gp[edi], this->read(0x2f4000u, gp[esp] + 0x18u, 4), 4);
            if (!flags.zf) {
                gp[ebx] = this->read(0x2f4006u, gp[edi], 4);
                flags.minus(gp[ebx], this->read(0x2f4008u, gp[edx], 4), 4);
                if (flags.zf) already_present = true;
            }
            if (!already_present) {
                changed = true;
                gp[edi] = gp[edx];
                gp[edi] = flags.minus(gp[edi], gp[ecx], 4);
                gp[ebx] = gp[eax] + 1u;
                gp[edi] = flags.right(gp[edi], 2u, 4, true);
                gp[eax] = flags.minus(gp[eax], gp[edi], 4);
                this->store(0x2f401cu, gp[esp] + 0x1cu, 4, gp[eax]);
                gp[eax] = this->read(0x2f4020u, gp[esi] + 8u, 4);
                gp[eax] = flags.logic(gp[eax] & logic::kCapacityMask, 4);
                flags.minus(gp[eax], gp[ebx], 4);
                this->store(0x2f402au, gp[esp] + 0x20u, 4, gp[ebx]);
                if (flags.sf != flags.of) {
                    gp[eax] = flags.plus(gp[eax], gp[eax], 4);
                    flags.minus(gp[ebx], gp[eax], 4);
                    if (flags.sf == flags.of) gp[eax] = gp[ebx];
                    this->push(0x2f4038u, logic::kEntryStride);
                    this->push(0x2f403au, gp[eax]);
                    this->push(0x2f403bu, gp[esi]);
                    this->call_routed(route, 0x2f403cu, 0x2f4041u, logic::kReserveArrayTarget);
                    gp[edx] = this->read(0x2f4041u, gp[esp] + 0x1cu, 4);
                    gp[esp] = flags.plus(gp[esp], 0xcu, 4);
                }
                gp[ecx] = this->read(0x2f4048u, gp[esi], 4);
                gp[eax] = gp[edi] + gp[edi] * 2u;
                gp[eax] = flags.shift(gp[eax], 2u, 4);
                gp[edi] = gp[ecx] + gp[eax];
                gp[ecx] = this->read(0x2f4053u, gp[esp] + 0x1cu, 4);
                gp[ecx] = flags.increment(gp[ecx], 4, true);
                if (!flags.sf) {
                    gp[ebx] = gp[edi] + 0xcu;
                    gp[edx] = gp[ecx] + gp[ecx] * 2u;
                    gp[edi] = flags.minus(gp[edi], gp[ebx], 4);
                    gp[ecx] = flags.increment(gp[ecx], 4, false);
                    gp[edx] = gp[ebx] + gp[edx] * 4u;
                    this->store(0x2f4066u, gp[esp] + 0x1cu, 4, gp[edi]);
                    this->store(0x2f406au, gp[esp] + 0x18u, 4, gp[ecx]);
                    for (;;) {
                        gp[edi] = flags.plus(gp[edi], gp[edx], 4);
                        gp[ebx] = this->read(0x2f4082u, gp[edi], 4);
                        gp[ecx] = gp[edx];
                        this->store(0x2f4086u, gp[ecx], 4, gp[ebx]);
                        gp[ebx] = this->read(0x2f4088u, gp[edi] + 4u, 4);
                        this->store(0x2f408bu, gp[ecx] + 4u, 4, gp[ebx]);
                        gp[edi] = this->read(0x2f408eu, gp[edi] + 8u, 4);
                        this->store(0x2f4091u, gp[ecx] + 8u, 4, gp[edi]);
                        gp[ecx] = this->read(0x2f4094u, gp[esp] + 0x18u, 4);
                        gp[edx] = flags.minus(gp[edx], 0xcu, 4);
                        gp[ecx] = flags.increment(gp[ecx], 4, true);
                        this->store(0x2f409cu, gp[esp] + 0x18u, 4, gp[ecx]);
                        if (flags.zf) break;
                        gp[edi] = this->read(0x2f407cu, gp[esp] + 0x1cu, 4);
                    }
                    gp[ebx] = this->read(0x2f40a2u, gp[esp] + 0x20u, 4);
                    gp[edx] = this->read(0x2f40a6u, gp[esp] + 0x10u, 4);
                }
                gp[edi] = this->read(0x2f40aau, gp[esi], 4);
                gp[ecx] = this->read(0x2f40acu, gp[esp] + 0x60u, 4);
                gp[edi] = flags.plus(gp[edi], gp[eax], 4);
                this->store(0x2f40b2u, gp[esi] + 4u, 4, gp[ebx]);
                gp[ebx] = this->read(0x2f40b5u, gp[edx], 4);
                gp[edx] = this->read(0x2f40b7u, gp[ecx], 4);
                gp[eax] = gp[esp] + 0x80u;
                this->push(0x2f40c0u, gp[eax]);
                this->push(0x2f40c1u, gp[ebx]);
                const auto get_shape = this->read(0x2f40c2u, gp[edx] + logic::kVtableGetChildShapeOff, 4);
                this->call_routed(route, 0x2f40c2u, 0x2f40c5u, get_shape);
                this->store(0x2f40c5u, gp[esp] + 0x64u, 4, gp[eax]);
                gp[eax] = this->read(0x2f40c9u, gp[esp] + 0x10u, 4);
                this->store(0x2f40cdu, gp[esp] + 0x68u, 4, gp[ebx]);
                gp[eax] = this->read(0x2f40d1u, gp[eax], 4);
                gp[ebx] = this->read(0x2f40d3u, gp[ebp] + 0x10u, 4);
                gp[ecx] = this->read(0x2f40d6u, gp[ebx] + 4u, 4);
                gp[edx] = this->read(0x2f40d9u, gp[ecx], 4);
                this->push(0x2f40dbu, gp[eax]);
                gp[eax] = this->read(0x2f40dcu, gp[esp] + 0x64u, 4);
                this->push(0x2f40e0u, gp[eax]);
                gp[eax] = gp[esp] + 0x6cu;
                this->push(0x2f40e5u, gp[eax]);
                gp[eax] = this->read(0x2f40e6u, gp[ebp] + 8u, 4);
                this->push(0x2f40e9u, gp[eax]);
                this->push(0x2f40eau, gp[ebx]);
                gp[eax] = gp[esp] + 0x2bu;
                this->push(0x2f40efu, gp[eax]);
                const auto filter_fn = this->read(0x2f40f0u, gp[edx] + logic::kVtableFilterEnabledOff, 4);
                this->call_routed(route, 0x2f40f0u, 0x2f40f2u, filter_fn);
                flags.minus(this->read(0x2f40f2u, gp[eax], 1), 0u, 1);
                if (!flags.zf) {
                    gp[ecx] = this->read(0x2f40f7u, gp[esp] + 0x24u, 4);
                    gp[eax] = this->read(0x2f40fbu, gp[ebp] + 8u, 4);
                    this->push(0x2f40feu, gp[ecx]);
                    this->push(0x2f40ffu, gp[ebx]);
                    gp[edx] = gp[esp] + 0x6cu;
                    this->push(0x2f4104u, gp[edx]);
                    this->push(0x2f4105u, gp[eax]);
                    const auto create_fn = this->read(0x2f4106u, gp[ebp] + 0x14u, 4);
                    this->call_routed(route, 0x2f4106u, 0x2f4109u, create_fn);
                    gp[esp] = flags.plus(gp[esp], 0x10u, 4);
                } else {
                    this->call_routed(route, 0x2f410eu, 0x2f4113u, logic::kNullAgentTarget);
                }
                gp[ecx] = this->read(0x2f4113u, gp[esp] + 0x10u, 4);
                this->store(0x2f4117u, gp[edi] + 8u, 4, gp[eax]);
                gp[edx] = this->read(0x2f411au, gp[ecx], 4);
                this->store(0x2f411cu, gp[edi], 4, gp[edx]);
                gp[eax] = this->read(0x2f411eu, gp[esi] + 4u, 4);
                gp[edx] = this->read(0x2f4121u, gp[esi], 4);
                gp[ecx] = gp[eax] + gp[eax] * 2u;
                gp[ecx] = gp[edx] + gp[ecx] * 4u;
                gp[edx] = this->read(0x2f4129u, gp[esp] + 0x10u, 4);
                this->store(0x2f412du, gp[esp] + 0x18u, 4, gp[ecx]);
                gp[ecx] = this->read(0x2f4131u, gp[esp] + 0x180u, 4);
            }
            gp[ebx] = this->read(0x2f4138u, gp[esp] + 0x28u, 4);
            gp[edx] = flags.plus(gp[edx], 4u, 4);
            gp[edi] = flags.plus(gp[edi], 0xcu, 4);
            flags.minus(gp[edx], gp[ebx], 4);
            this->store(0x2f4144u, gp[esp] + 0x10u, 4, gp[edx]);
            if (flags.zf) break;
        }
        return changed;
    }

    MergeResult run_merge_update() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        MergeResult res{};

        flags.minus(gp[eax], 1u, 4);
        this->store(0x2f4156u, gp[esp] + 0x28u, 1, 0u);
        if (!(flags.zf || (flags.sf != flags.of))) {
            gp[edx] = this->read(0x2f415du, gp[esp] + 0x28u, 4);
            this->push(0x2f4161u, gp[edx]);
            gp[eax] = flags.increment(gp[eax], 4, true);
            this->push(0x2f4163u, gp[eax]);
            gp[eax] = this->read(0x2f4164u, gp[esp] + 0x188u, 4);
            this->push(0x2f416bu, 0u);
            this->push(0x2f416du, gp[eax]);
            this->call_routed(route, 0x2f416eu, 0x2f4173u, logic::kSortShapeKeysTarget);
            gp[eax] = this->read(0x2f4173u, gp[esp] + 0x194u, 4);
            gp[esp] = flags.plus(gp[esp], 0x10u, 4);
        }

        gp[ecx] = this->read(0x2f417du, gp[esi] + 8u, 4);
        gp[edi] = this->read(0x2f4180u, gp[esi] + 0xcu, 4);
        gp[esi] = this->read(0x2f4183u, gp[esi] + 0x10u, 4);
        gp[edx] = gp[esi] + gp[esi] * 2u;
        gp[esi] = this->read(0x2f4189u, gp[esp] + 0x180u, 4);
        this->store(0x2f4190u, gp[esp] + 0x1cu, 4, gp[ecx]);
        gp[ecx] = gp[edi] + gp[edx] * 4u;
        this->store(0x2f4197u, gp[esp] + 0x20u, 4, gp[ecx]);
        gp[edx] = gp[esi] + gp[eax] * 4u;
        this->push(0x2f419eu, gp[eax]);
        gp[ecx] = gp[esp] + 0x30u;
        this->store(0x2f41a3u, gp[esp] + 0x14u, 4, gp[edx]);
        this->call_routed(route, 0x2f41a7u, 0x2f41acu, logic::kInitTempArrayTarget);

        gp[eax] = this->read(0x2f41acu, gp[esp] + 0x34u, 4);
        gp[ecx] = this->read(0x2f41b0u, gp[esp] + 0x184u, 4);
        gp[eax] = flags.logic(gp[eax] & logic::kCapacityMask, 4);
        flags.minus(gp[eax], gp[ecx], 4);
        this->store(0x2f41beu, gp[esp] + 0x39cu, 1, 1u);
        gp[ebx] = gp[ecx];
        if (flags.sf != flags.of) {
            gp[eax] = flags.plus(gp[eax], gp[eax], 4);
            flags.minus(gp[ecx], gp[eax], 4);
            if (flags.sf == flags.of) gp[eax] = gp[ecx];
            this->push(0x2f41d2u, logic::kEntryStride);
            this->push(0x2f41d4u, gp[eax]);
            gp[eax] = gp[esp] + 0x34u;
            this->push(0x2f41d9u, gp[eax]);
            this->call_routed(route, 0x2f41dau, 0x2f41dfu, logic::kReserveArrayTarget);
            gp[esp] = flags.plus(gp[esp], 0xcu, 4);
        }

        gp[eax] = this->read(0x2f41e2u, gp[esp] + 0x20u, 4);
        flags.minus(gp[edi], gp[eax], 4);
        this->store(0x2f41e8u, gp[esp] + 0x30u, 4, gp[ebx]);
        gp[ebx] = this->read(0x2f41ecu, gp[esp] + 0x2cu, 4);

        if (!flags.zf) {
            for (;;) {
                flags.minus(gp[esi], this->read(0x2f41f6u, gp[esp] + 0x10u, 4), 4);
                if (flags.zf) {
                    flags.minus(gp[edi], gp[eax], 4);
                    if (!flags.zf) {
                        for (;;) {
                            gp[eax] = this->read(0x2f42e0u, gp[edi] + 8u, 4);
                            flags.logic(gp[eax] & gp[eax], 4);
                            if (!flags.zf) {
                                res.changed = true;
                                gp[ecx] = gp[eax];
                                gp[eax] = this->read(0x2f42e9u, gp[ecx], 4);
                                const auto cleanup_fn = this->read(0x2f42ebu, gp[eax] + logic::kVtableCleanupAgentOff, 4);
                                this->call_routed(route, 0x2f42ebu, 0x2f42eeu, cleanup_fn);
                            }
                            gp[eax] = this->read(0x2f42eeu, gp[esp] + 0x20u, 4);
                            gp[edi] = flags.plus(gp[edi], 0xcu, 4);
                            flags.minus(gp[edi], gp[eax], 4);
                            if (flags.zf) break;
                        }
                    }
                    break;
                }
                gp[eax] = this->read(0x2f4200u, gp[esi], 4);
                gp[ecx] = this->read(0x2f4202u, gp[edi], 4);
                flags.minus(gp[eax], gp[ecx], 4);
                this->store(0x2f4206u, gp[esp] + 0x18u, 4, gp[eax]);
                if (flags.zf) {
                    gp[ecx] = gp[edi];
                    gp[eax] = this->read(0x2f420eu, gp[ecx], 4);
                    gp[edx] = gp[ebx];
                    this->store(0x2f4212u, gp[edx], 4, gp[eax]);
                    gp[eax] = this->read(0x2f4214u, gp[ecx] + 4u, 4);
                    this->store(0x2f4217u, gp[edx] + 4u, 4, gp[eax]);
                    gp[ecx] = this->read(0x2f421au, gp[ecx] + 8u, 4);
                    gp[ebx] = flags.plus(gp[ebx], 0xcu, 4);
                    gp[edi] = flags.plus(gp[edi], 0xcu, 4);
                    this->store(0x2f4223u, gp[edx] + 8u, 4, gp[ecx]);
                    gp[esi] = flags.plus(gp[esi], 4u, 4);
                } else if (flags.cf) {
                    res.changed = true;
                    gp[ecx] = this->read(0x2f4234u, gp[esp] + 0x60u, 4);
                    gp[edx] = this->read(0x2f4238u, gp[ecx], 4);
                    gp[eax] = gp[esp] + 0x80u;
                    this->push(0x2f4241u, gp[eax]);
                    gp[eax] = this->read(0x2f4242u, gp[esp] + 0x1cu, 4);
                    this->push(0x2f4246u, gp[eax]);
                    const auto get_shape = this->read(0x2f4247u, gp[edx] + logic::kVtableGetChildShapeOff, 4);
                    this->call_routed(route, 0x2f4247u, 0x2f424au, get_shape);
                    gp[ecx] = this->read(0x2f424au, gp[esp] + 0x18u, 4);
                    gp[edx] = this->read(0x2f424eu, gp[ebp] + 0x10u, 4);
                    this->store(0x2f4251u, gp[esp] + 0x68u, 4, gp[ecx]);
                    gp[ecx] = this->read(0x2f4255u, gp[edx] + 4u, 4);
                    this->store(0x2f4258u, gp[esp] + 0x64u, 4, gp[eax]);
                    gp[edx] = this->read(0x2f425cu, gp[esi], 4);
                    gp[eax] = this->read(0x2f425eu, gp[ecx], 4);
                    this->push(0x2f4260u, gp[edx]);
                    gp[edx] = this->read(0x2f4261u, gp[esp] + 0x64u, 4);
                    this->push(0x2f4265u, gp[edx]);
                    gp[edx] = gp[esp] + 0x6cu;
                    this->push(0x2f426au, gp[edx]);
                    gp[edx] = this->read(0x2f426bu, gp[ebp] + 8u, 4);
                    this->push(0x2f426eu, gp[edx]);
                    gp[edx] = this->read(0x2f426fu, gp[ebp] + 0x10u, 4);
                    this->push(0x2f4272u, gp[edx]);
                    gp[edx] = gp[esp] + 0x2bu;
                    this->push(0x2f4277u, gp[edx]);
                    const auto filter_fn = this->read(0x2f4278u, gp[eax] + logic::kVtableFilterEnabledOff, 4);
                    this->call_routed(route, 0x2f4278u, 0x2f427au, filter_fn);
                    flags.minus(this->read(0x2f427au, gp[eax], 1), 0u, 1);
                    if (!flags.zf) {
                        gp[eax] = this->read(0x2f427fu, gp[esp] + 0x1cu, 4);
                        gp[ecx] = this->read(0x2f4283u, gp[ebp] + 0x10u, 4);
                        this->push(0x2f4286u, gp[eax]);
                        gp[eax] = this->read(0x2f4287u, gp[ebp] + 8u, 4);
                        this->push(0x2f428au, gp[ecx]);
                        gp[edx] = gp[esp] + 0x6cu;
                        this->push(0x2f428fu, gp[edx]);
                        this->push(0x2f4290u, gp[eax]);
                        const auto create_fn = this->read(0x2f4291u, gp[ebp] + 0x14u, 4);
                        this->call_routed(route, 0x2f4291u, 0x2f4294u, create_fn);
                        this->store(0x2f4294u, gp[ebx] + 8u, 4, gp[eax]);
                        gp[ecx] = this->read(0x2f4297u, gp[esi], 4);
                        this->store(0x2f4299u, gp[ebx], 4, gp[ecx]);
                        gp[esp] = flags.plus(gp[esp], 0x10u, 4);
                        gp[ebx] = flags.plus(gp[ebx], 0xcu, 4);
                        gp[esi] = flags.plus(gp[esi], 4u, 4);
                    } else {
                        this->call_routed(route, 0x2f42a6u, 0x2f42abu, logic::kNullAgentTarget);
                        this->store(0x2f42abu, gp[ebx] + 8u, 4, gp[eax]);
                        gp[ecx] = this->read(0x2f42aeu, gp[esi], 4);
                        this->store(0x2f42b0u, gp[ebx], 4, gp[ecx]);
                        gp[ebx] = flags.plus(gp[ebx], 0xcu, 4);
                        gp[esi] = flags.plus(gp[esi], 4u, 4);
                    }
                } else {
                    gp[eax] = this->read(0x2f42bau, gp[edi] + 8u, 4);
                    flags.logic(gp[eax] & gp[eax], 4);
                    if (!flags.zf) {
                        res.changed = true;
                        gp[ecx] = gp[eax];
                        gp[edx] = this->read(0x2f42c3u, gp[ecx], 4);
                        const auto cleanup_fn = this->read(0x2f42c5u, gp[edx] + logic::kVtableCleanupAgentOff, 4);
                        this->call_routed(route, 0x2f42c5u, 0x2f42c8u, cleanup_fn);
                    }
                    gp[edi] = flags.plus(gp[edi], 0xcu, 4);
                }
                gp[eax] = this->read(0x2f42cbu, gp[esp] + 0x20u, 4);
                flags.minus(gp[edi], gp[eax], 4);
                if (flags.zf) break;
            }
        }

        // Remaining new hits
        flags.minus(gp[esi], this->read(0x2f42f9u, gp[esp] + 0x10u, 4), 4);
        if (!flags.zf) {
            for (;;) {
                res.changed = true;
                gp[edi] = this->read(0x2f4300u, gp[esi], 4);
                gp[ecx] = this->read(0x2f4302u, gp[esp] + 0x60u, 4);
                gp[edx] = this->read(0x2f4306u, gp[ecx], 4);
                gp[eax] = gp[esp] + 0x80u;
                this->push(0x2f430fu, gp[eax]);
                this->push(0x2f4310u, gp[edi]);
                const auto get_shape = this->read(0x2f4311u, gp[edx] + logic::kVtableGetChildShapeOff, 4);
                this->call_routed(route, 0x2f4311u, 0x2f4314u, get_shape);
                this->store(0x2f4314u, gp[esp] + 0x64u, 4, gp[eax]);
                this->store(0x2f4318u, gp[esp] + 0x68u, 4, gp[edi]);
                gp[eax] = this->read(0x2f431cu, gp[esi], 4);
                gp[edi] = this->read(0x2f431eu, gp[ebp] + 0x10u, 4);
                gp[ecx] = this->read(0x2f4321u, gp[edi] + 4u, 4);
                gp[edx] = this->read(0x2f4324u, gp[ecx], 4);
                this->push(0x2f4326u, gp[eax]);
                gp[eax] = this->read(0x2f4327u, gp[esp] + 0x64u, 4);
                this->push(0x2f432bu, gp[eax]);
                gp[eax] = gp[esp] + 0x6cu;
                this->push(0x2f4330u, gp[eax]);
                gp[eax] = this->read(0x2f4331u, gp[ebp] + 8u, 4);
                this->push(0x2f4334u, gp[eax]);
                this->push(0x2f4335u, gp[edi]);
                gp[eax] = gp[esp] + 0x2bu;
                this->push(0x2f433au, gp[eax]);
                const auto filter_fn = this->read(0x2f433bu, gp[edx] + logic::kVtableFilterEnabledOff, 4);
                this->call_routed(route, 0x2f433bu, 0x2f433du, filter_fn);
                flags.minus(this->read(0x2f433du, gp[eax], 1), 0u, 1);
                if (!flags.zf) {
                    gp[ecx] = this->read(0x2f4342u, gp[esp] + 0x1cu, 4);
                    gp[eax] = this->read(0x2f4346u, gp[ebp] + 8u, 4);
                    this->push(0x2f4349u, gp[ecx]);
                    this->push(0x2f434au, gp[edi]);
                    gp[edx] = gp[esp] + 0x6cu;
                    this->push(0x2f434fu, gp[edx]);
                    this->push(0x2f4350u, gp[eax]);
                    const auto create_fn = this->read(0x2f4351u, gp[ebp] + 0x14u, 4);
                    this->call_routed(route, 0x2f4351u, 0x2f4354u, create_fn);
                    gp[esp] = flags.plus(gp[esp], 0x10u, 4);
                } else {
                    this->call_routed(route, 0x2f4359u, 0x2f435eu, logic::kNullAgentTarget);
                }
                this->store(0x2f435eu, gp[ebx] + 8u, 4, gp[eax]);
                gp[ecx] = this->read(0x2f4361u, gp[esi], 4);
                gp[eax] = this->read(0x2f4363u, gp[esp] + 0x10u, 4);
                this->store(0x2f4367u, gp[ebx], 4, gp[ecx]);
                gp[esi] = flags.plus(gp[esi], 4u, 4);
                gp[ebx] = flags.plus(gp[ebx], 0xcu, 4);
                flags.minus(gp[esi], gp[eax], 4);
                if (flags.zf) break;
            }
        }

        // Copy temp array back into agent entries
        gp[esi] = this->read(0x2f4373u, gp[esp] + 0x24u, 4);
        gp[ecx] = this->read(0x2f4377u, gp[esi] + 0x14u, 4);
        gp[edx] = this->read(0x2f437au, gp[esp] + 0x30u, 4);
        gp[eax] = gp[ecx];
        gp[eax] = flags.logic(gp[eax] & logic::kCapacityMask, 4);
        flags.minus(gp[eax], gp[edx], 4);
        if (flags.sf != flags.of) {
            res.reallocated = true;
            flags.logic(gp[ecx] & gp[ecx], 4);
            if (!flags.sf) {
                gp[edx] = this->read(0x2f438du, gp[esi] + 0xcu, 4);
                gp[ecx] = this->read(0x2f4390u, logic::globals::kAllocatorPtr, 4);
                gp[edi] = this->read(0x2f4396u, gp[ecx], 4);
                gp[eax] = gp[eax] + gp[eax] * 2u;
                this->push(0x2f439bu, logic::kHeapAllocClassId);
                gp[eax] = flags.shift(gp[eax], 2u, 4);
                this->push(0x2f43a0u, gp[eax]);
                this->push(0x2f43a1u, gp[edx]);
                const auto free_fn = this->read(0x2f43a2u, gp[edi] + logic::kVtableFreeOff, 4);
                this->call_routed(route, 0x2f43a2u, 0x2f43a5u, free_fn);
            }
            gp[eax] = this->read(0x2f43a5u, gp[esp] + 0x30u, 4);
            gp[ecx] = this->read(0x2f43a9u, logic::globals::kAllocatorPtr, 4);
            gp[edx] = this->read(0x2f43afu, gp[ecx], 4);
            gp[eax] = gp[eax] + gp[eax] * 2u;
            this->push(0x2f43b4u, logic::kHeapAllocClassId);
            gp[eax] = flags.shift(gp[eax], 2u, 4);
            this->push(0x2f43b9u, gp[eax]);
            const auto alloc_fn = this->read(0x2f43bau, gp[edx] + logic::kVtableAllocOff, 4);
            this->call_routed(route, 0x2f43bau, 0x2f43bdu, alloc_fn);
            gp[edx] = this->read(0x2f43bdu, gp[esp] + 0x30u, 4);
            this->store(0x2f43c1u, gp[esi] + 0xcu, 4, gp[eax]);
            this->store(0x2f43c4u, gp[esi] + 0x14u, 4, gp[edx]);
        }
        flags.logic(gp[edx] & gp[edx], 4);
        this->store(0x2f43c9u, gp[esi] + 0x10u, 4, gp[edx]);
        gp[esi] = this->read(0x2f43ccu, gp[esi] + 0xcu, 4);
        if (!(flags.zf || (flags.sf != flags.of))) {
            gp[eax] = this->read(0x2f43d1u, gp[esp] + 0x2cu, 4);
            gp[ecx] = gp[esi];
            for (;;) {
                gp[esi] = gp[eax];
                gp[ebx] = this->read(0x2f43d9u, gp[esi], 4);
                gp[edi] = gp[ecx];
                this->store(0x2f43ddu, gp[edi], 4, gp[ebx]);
                gp[ebx] = this->read(0x2f43dfu, gp[esi] + 4u, 4);
                this->store(0x2f43e2u, gp[edi] + 4u, 4, gp[ebx]);
                gp[esi] = this->read(0x2f43e5u, gp[esi] + 8u, 4);
                gp[eax] = flags.plus(gp[eax], 0xcu, 4);
                gp[ecx] = flags.plus(gp[ecx], 0xcu, 4);
                gp[edx] = flags.increment(gp[edx], 4, true);
                this->store(0x2f43efu, gp[edi] + 8u, 4, gp[esi]);
                if (flags.zf) break;
            }
        }
        gp[ecx] = gp[esp] + 0x2cu;
        this->store(0x2f43f8u, gp[esp] + 0x39cu, 1, 0u);
        this->call_routed(route, 0x2f4400u, 0x2f4405u, logic::kDestroyTempArrayTarget);
        gp[ecx] = this->read(0x2f4405u, gp[esp] + 0x180u, 4);
        return res;
    }

    bool cleanup_and_epilogue() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        const auto fs = this->s.fs_base;

        gp[eax] = this->read(0x2f440cu, gp[esp] + 0x188u, 4);
        flags.logic(gp[eax] & gp[eax], 4);
        this->store(0x2f4415u, gp[esp] + 0x39cu, 4, 0xffffffffu);
        bool hits_freed = false;
        if (!flags.sf) {
            hits_freed = true;
            gp[edx] = this->read(0x2f4422u, logic::globals::kAllocatorPtr, 4);
            gp[esi] = this->read(0x2f4428u, gp[edx], 4);
            gp[eax] = flags.logic(gp[eax] & logic::kCapacityMask, 4);
            this->push(0x2f442fu, logic::kHeapAllocClassId);
            gp[eax] = flags.shift(gp[eax], 2u, 4);
            this->push(0x2f4434u, gp[eax]);
            this->push(0x2f4435u, gp[ecx]);
            gp[ecx] = gp[edx];
            const auto free_fn = this->read(0x2f4438u, gp[esi] + logic::kVtableFreeOff, 4);
            this->call_routed(route, 0x2f4438u, 0x2f443bu, free_fn);
        }
        gp[ecx] = this->read(0x2f443bu, gp[esp] + 0x394u, 4);
        gp[edi] = this->pop(0x2f4442u);
        gp[esi] = this->pop(0x2f4443u);
        this->store(0x2f4444u, fs, 4, gp[ecx]);
        gp[ebx] = this->pop(0x2f444bu);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x2f444eu);
        this->ret(0x2f444fu, 16u);
        this->publish(0x2f444fu);
        return hits_freed;
    }

    void run() {
        const auto outcome = logic::collision_query_bv_tree_update_child_agents::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
inline bool bridge(State &s, Reference reference, Route route) {
    return run_owner(
        s, 0x2f3de0u, 0x2f444fu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>{v, c, t, route}; });
}
} // namespace halo2::native_collision_query_bv_tree_update_child_agents_detail
