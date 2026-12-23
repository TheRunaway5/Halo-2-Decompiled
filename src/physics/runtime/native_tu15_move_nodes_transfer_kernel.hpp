#pragma once

#include "physics/runtime/native_tu15_move_nodes_transfer.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "halo2/native_tu15_physics_frame.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <utility>

namespace halo2::native_move_nodes {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using Arithmetic = NativeTu15PhysicsFrameFp;
using Lease = SourceRuntimeNativeWriteLease;
inline constexpr Word matrices_site = 0xbe892u, bounds_site = 0xbe941u;

inline bool reference() {
    static const bool value = [] {
        for (const auto *key : {"HALO2_REFERENCE_MOVE_NODES", "HALO2_REFERENCE_OBJECT_SUBTREE",
                "HALO2_VERIFY_OBJECT_SUBTREE", "HALO2_REFERENCE_OBJECT_TICK", "HALO2_VERIFY_OBJECT_TICK",
                "HALO2_REFERENCE_OBJECT_NODE_REBUILD", "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES"})
            if (const auto *p = std::getenv(key); p && *p) return true;
        return native_motion_transfer::reference();
    }();
    return value;
}

struct Counts {
    unsigned long long calls{}, matrices{}, bounds{}, changed{}, stores{}, declined{}, faults{};
    ~Counts() {
        std::fprintf(stderr,"Native move nodes: calls=%llu matrices=%llu bounds=%llu changed=%llu stores=%llu declined=%llu faults=%llu\n",
                     calls, matrices, bounds, changed, stores, declined, faults);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts counts;
    return &counts;
}

template<class World>
class Scope final {
    Owner owner_;
    const Services &services_;
    World &world_;
    const Provider *previous_ = Provider::current;
    const Provider provider_{this, [](const void *context, State &s, Word *cursor, const Registers &gp,
                                      const Flags &flags, Word object, Operation op) {
        return static_cast<const Scope *>(context)->run(s, cursor, gp, flags, object, op);
    }};

    Result run(State &s, Word *cursor, const Registers &gp, const Flags &flags, Word object, Operation op) const {
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const auto decline = [&]() -> Result {
            if (stats) ++stats->declined;
            return {};
        };
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        const bool bounds = op == Operation::bounds;
        const Word site = bounds ? bounds_site : matrices_site;
        const Word top = gp[4];
        const auto control = native_motion_transfer::admit(world_, owner_, services_, s, cursor);
        if (!control || std::endian::native != std::endian::little || (s.other_flags & 0x400u) ||
            world_.node_rebuild_bypass || world_.node_rebuild_mode(false) != World::NodeRebuildMode::native ||
            *cursor != (bounds ? 0xbe939u : 0xbe883u) || object != gp[7] || top < 8u || (top & 3u) ||
            top - 8u < owner_.low || top > owner_.high || !owner_.unwatched(owner_.receipts, top - 8u, 8u))
            return decline();
        const Arithmetic entry{control->x87_control_word, s.fp.word(), control->mxcsr};
        if (!Lease::try_push_call_pair(owner_.bank, top, *cursor, {site-1u, object},
                                       {site, site+5u}, owner_.serial))
            return decline();

        if (stats) stats->stores += 2;
        // The CALL frame is live even if the factory faults. Resource
        // requests and Havok can take a full packet from this parent.
        s.gp = gp;
        s.gp[4] = top - 8u;
        s.flags = flags;
        struct Restore {
            const Provider *prior = std::exchange(Provider::current, nullptr);
            ~Restore() { Provider::current = prior; }
        } restore;
        // node_rebuild_native retains the entry x87 control word. Its
        // arithmetic packet is published only after a completed factory.
        const auto publish = [&](const Arithmetic &fp) {
            s.fp.status = fp.status;
            s.fp.top = (fp.status >> 11u) & 7u;
            if ((fp.mxcsr & 0x1f80u) != 0x1f80u)
                throw std::runtime_error("Required original contact unmasked exception owner unavailable");
            asm volatile("fldcw %0" :: "m"(entry.control_word) : "memory");
            _mm_setcsr(fp.mxcsr);
            std::uint16_t status;
            asm volatile("fnstsw %0" : "=m"(status) :: "memory");
            if ((status & 0xbfu) != (fp.status & 63u))
                physics_contact_runtime_detail::source_load_x87_exception_flags(fp.status);
        };
        auto arithmetic = entry;
        bool changed{};
        try {
            ++world_.node_rebuild_stats.sites[site];
            *cursor = bounds ? 0xbff20u : 0xbf0c0u;
            changed = world_.move_nodes_from_parent(s, object, arithmetic, bounds);
            ++world_.node_rebuild_stats.native;
        } catch (...) {
            if (stats) ++stats->faults;
            publish(entry);
            throw;
        }
        s.gp[4] = top;
        if (bounds) s.gp[0] = (s.gp[0] & 0xffffff00u) | Word(changed);
        try { publish(arithmetic); }
        catch (...) {
            if (stats) ++stats->faults;
            throw;
        }
        if (stats) {
            if (bounds) ++stats->bounds;
            else ++stats->matrices;
            stats->changed += changed;
        }
        return {true, changed};
#else
        return decline();
#endif
    }
public:
    Scope(Owner owner, const Services &services, World &world)
        : owner_(owner), services_(services), world_(world) {
        Provider::current = previous_ || reference() ? nullptr : &provider_;
    }
    ~Scope() { Provider::current = previous_; }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
};
} // namespace halo2::native_move_nodes
