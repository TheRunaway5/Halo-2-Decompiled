#pragma once
#include "physics/runtime/native_tu15_frame_instance_query.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include "halo2/native_tu15_collection_inputs.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/native_tu15_frame_inputs.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>

namespace halo2::native_frame_instance_query {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
void enter(State &, Transfer &);

struct Counts {
    unsigned long long calls{}, direct{}, policy{}, inputs{}, target{}, writes{}, faults{}, guards{}, late{},
        arguments{}, collection{};
    ~Counts() {
        if (calls)
            std::fprintf(stderr,
                         "Native instance query: calls=%llu direct=%llu policy=%llu inputs=%llu target=%llu "
                         "writes=%llu faults=%llu guards=%llu late=%llu arguments=%llu collection=%llu\n",
                         calls, direct, policy, inputs, target, writes, faults, guards, late, arguments, collection);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS");
    if (!enabled)
        return nullptr;
    thread_local Counts totals;
    return &totals;
}
inline bool reference() {
    static const bool disabled = [] {
        for (const char *key :
             {"HALO2_REFERENCE_FRAME_INSTANCE_QUERY", "HALO2_REFERENCE_NATIVE_FRAME_TICK",
              "HALO2_REFERENCE_PHYSICS_WORLD_LEAVES", "HALO2_VERIFY_PHYSICS_WORLD_LEAVES",
              "HALO2_REFERENCE_MOPP_ORIENTED_AABB_QUERY", "HALO2_VERIFY_MOPP_ORIENTED_AABB_QUERY",
              "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES", "HALO2_REFERENCE_SCALAR_VECTOR_READS",
              "HALO2_REFERENCE_INSTRUCTION_CALLBACKS", "HALO2_REFERENCE_LITERAL_INSTRUCTIONS",
              "HALO2_REFERENCE_FRAME_COLLECTION_ARGUMENTS", "HALO2_REFERENCE_COLLECTION_INPUTS",
              "HALO2_REFERENCE_COLLECTION_EXCHANGE", "HALO2_VERIFY_COLLISION_PAIR_2F88D0",
              "HALO2_REFERENCE_COLLECTION_FILTER_WORLD", "HALO2_REFERENCE_OBJECT_MOTION_TAIL",
              "HALO2_VERIFY_OBJECT_MOTION_TAIL", "HALO2_INSTRUCTION_CENSUS", "HALO2_CENSUS_NATIVE_BRIDGES"})
            if (std::getenv(key))
                return true;
        return false;
    }();
    return disabled;
}

template <class World> class Scope {
    const Owner owner_;
    const Services &services_;
    const World &world_;
    Entry entry_;
    Word collection_stack_{};
    static void enter_collection(State &s, Transfer &x) {
        if (auto *stats = metrics())
            ++stats->collection;
        enter(s, x);
    }
    const Provider *previous_ = Provider::current;
    const Provider provider_{
        this,
        [](const void *ctx, const State &s, const Registers &gp, Transfer &a) {
            return static_cast<const Scope *>(ctx)->prepare(s, gp, a);
        },
        [](const void *ctx, const State &s, Word *pc) {
            return static_cast<const Scope *>(ctx)->surface_owner(s, pc);
        }};
    // 1F6D33 precedes the per-instance queries. The structure query
    // immediately before it can change the World or its observers.
    const Owner *surface_owner(const State &s, Word *pc) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        const auto controls = collection_stack_
            ? native_motion_transfer::admit<World, 2>(world_, owner_, services_, s, pc)
            : native_motion_transfer::admit(world_, owner_, services_, s, pc);
        if (!controls || *pc != 0x1f6fb1u || s.fp.top > 7 || (s.other_flags & 0x8d5u) ||
            std::endian::native != std::endian::little)
            return nullptr;
        const auto top = std::uint64_t(s.gp[4]) + 12u;
        if ((top & 15u) || top < std::uint64_t(owner_.low) + 24u ||
            top + 0x100u != (s.gp[5] & ~15u) || std::uint64_t(s.gp[5]) + 16u > owner_.high)
            return nullptr;
        if (collection_stack_ && (top + 0x840u != ((collection_stack_ - 4u) & ~15u) ||
                                  s.gp[5] != top + 0x100u || s.gp[6] != top + 0x290u))
            return nullptr;
        return &owner_;
#else
        return nullptr;
#endif
    }
    bool prepare(const State &s, const Registers &g, Transfer &plan) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        if (world_.execution_depth != (collection_stack_ ? 2u : 1u) || world_.nested_caller_frame)
            return false;
        auto *stats = metrics();
        if (stats)
            ++stats->calls;
        const auto decline = [&](auto field) {
            if (stats)
                ++(stats->*field);
            return false;
        };
        const auto controls = collection_stack_
            ? native_motion_transfer::admit<World, 2>(world_, owner_, services_, s, &plan.cursor)
            : native_motion_transfer::admit(world_, owner_, services_, s, &plan.cursor);
        if (!controls || plan.cursor != 0x1f6efd || s.fp.top > 7 || (s.other_flags & 0x8d5u) ||
            std::endian::native != std::endian::little)
            return decline(&Counts::policy);
        const auto &a = plan.args;
        const auto top = a.top;
        if ((top & 15u) || top < 240 || top - 240 < owner_.low || std::uint64_t(top) + 0x100u > owner_.high ||
            g[4] != top || g[6] != a.hits || g[0] != a.table || g[1] + 0x50u != a.shape ||
            g[7] - 1u != a.resume || a.transform != top + 0xc0 || a.extents != top + 0xb0 ||
            a.tolerance != 0x38d1b717 || a.table > 0xffffffd0u || a.shape > 0xffffffecu)
            return decline(&Counts::inputs);
        // 304350's aligned frame A = (entry ESP - 4) & ~15. 3043DB calls
        // 2F36F0 from A-0x330, the latter calls 1F6D10 from A-0x730 with its
        // key array at [ESP+0x180]. After the third prologue T is A-0x840.
        if (collection_stack_ && (std::uint64_t(top) + 0x840u != ((collection_stack_ - 4u) & ~15u) ||
                                  g[5] != top + 0x100u || a.hits != top + 0x290u))
            return decline(&Counts::inputs);
        // The entire call setup fits one contiguous ordinary page. The
        // virtual method and shape are still fetched at their original PCs.
        // Only setup stores through the tolerance spill consume the grant.
        // Reads of later vector data, local scratch and call returns remain
        // with their original owners and fault sites.
        const auto *page = s.memory.direct_page(top - 240, 496);
        // The table slot and the absolute-value mask can live in separate
        // read-only sections of the same partially mapped image page. Prove
        // just the two complete operands. Do not capture their values here.
        if (!page || !owner_.bank.try_read_view(a.table + 44, 4) || !s.memory.direct_page(a.shape + 16, 4) ||
            !owner_.bank.try_read_view(0x461950, 16))
            return decline(&Counts::inputs);
        // T-240 is the constructor's saved ESI. T+28 is the caller's resume.
        const std::less<const std::byte *> before;
        const auto base = page->bytes + ((top - 240) & 4095u);
        const auto pc = std::as_bytes(std::span(&plan.cursor, 1));
        if (before(base, pc.data() + 4) && before(pc.data(), base + 496))
            return decline(&Counts::inputs);
        if (!owner_.unwatched(owner_.receipts, top - 240, 272))
            return decline(&Counts::writes);
        if (stats) {
            plan.refused = &stats->guards;
            plan.retarget = &stats->target;
        }
        plan.controls = *controls;
        plan.enter = entry_;
        return true;
#else
        return false;
#endif
    }

public:
    Scope(Owner owner, const Services &services, const World &world, FP fp, Entry entry)
        : owner_(owner), services_(services), world_(world), entry_(entry) {
        Provider::current = entry && world.execution_depth == 1 && !world.nested_caller_frame && !reference() &&
                                    (fp.x87_control_word & 63) == 63 && (fp.mxcsr & 0xffff1f80u) == 0x1f80u
                                ? &provider_
                                : nullptr;
    }
    // Only the unobserved, typed 304350 packet of the two island callers.
    // Recheck the World, cursor and stack at the actual 1F6F1E call.
    Scope(Owner owner, const Services &services, const World &world,
          const NativeTu15CollectionInputs &collection, const SourcePhysicsWorldRuntimeAbi &entry)
        : owner_(owner), services_(services), world_(world), entry_(enter_collection),
          collection_stack_(collection.stack) {
        static const bool disabled = std::getenv("HALO2_REFERENCE_FRAME_COLLECTION_INSTANCE");
        Provider::current = nullptr;
        if (previous_ || disabled || reference() || world.execution_depth != 2 || world.nested_caller_frame ||
            !entry.floating_point || entry.x87_depth || entry.active_mmx ||
            (entry.floating_point->x87_control_word & 63) != 63 ||
            (entry.floating_point->mxcsr & 0xffff1f80u) != 0x1f80u || collection_stack_ < 4 ||
            (collection_stack_ & 3u) || collection_stack_ != entry.gp[4] || collection.receiver != entry.gp[1] ||
            collection_stack_ < owner.low || std::uint64_t(collection_stack_) + 20 > owner.high)
            return;
        Provider::current = &provider_;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_instance_query
