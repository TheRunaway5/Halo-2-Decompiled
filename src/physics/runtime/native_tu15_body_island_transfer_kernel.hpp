#pragma once

#include "physics/runtime/native_tu15_body_island_transfer.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/native_tu15_phantom_island.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_body_island_transfer {
using Owner = native_frame_tick::Owner;
using Lease = SourceRuntimeNativeWriteLease;
using Services = SourcePhysicsWorldRuntimeServices;

inline bool reference() {
    static const bool value = [] {
        for (const auto *key : {"HALO2_REFERENCE_BODY_ISLAND_TRANSFER", "HALO2_REFERENCE_OBJECT_COMPONENT_TICK"})
            if (const auto *p = std::getenv(key); p && *p) return true;
        return native_motion_transfer::reference() || native_phantom_island_detail::reference_enabled();
    }();
    return value;
}
struct Counts {
    unsigned long long calls{}, transform{}, tick{}, presented{}, declined{}, faults{};
    ~Counts() {
        std::fprintf(stderr, "Native body island: calls=%llu transform=%llu tick=%llu presented=%llu declined=%llu faults=%llu\n",
                     calls, transform, tick, presented, declined, faults);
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
    const Lease *lease_;
    const Provider *previous_ = Provider::current;
    const Provider provider_{this, [](const void *self, State &s, Word *cursor, const Registers &gp,
                                      const Flags &flags, Query input) {
        return static_cast<const Scope *>(self)->run(s, cursor, gp, flags, input);
    }};

    // Both call sites use a byte at the old ESP + 15, above the two
    // PUSHes. A single ordinary extent proves the return and output cannot
    // alias one another, including through a re-mounted backing store.
    bool frame(Word top) const {
        if (top < 8u || (top & 3u) || top - 8u < owner_.low || std::uint64_t(top) + 16u > owner_.high ||
            !owner_.unwatched(owner_.receipts, top - 8u, 24u)) return false;
        const auto bytes = owner_.bank.try_write_extent(top - 8u, 24u);
        if (!bytes) return false;
        const auto pc = std::as_bytes(std::span(&owner_.cursor, 1));
        const std::less<const std::byte *> before;
        return !before(pc.data(), bytes->data() + 24u) || !before(bytes->data(), pc.data() + pc.size());
    }

    Result run(State &s, Word *cursor, const Registers &gp, const Flags &flags, Query input) const {
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const auto refuse = [&]() -> Result {
            if (stats) ++stats->declined;
            return {Result::declined};
        };
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        if (!native_motion_transfer::admit(world_, owner_, services_, s, cursor)) return refuse();
        const auto top = gp[4];
        const bool transform = input.site == transform_site;
        if (input.output != top + 15u ||
            (transform ? (gp[7] != input.body || (*cursor != 0x1d9005u && *cursor != 0x1d900cu))
                       : (input.site != tick_site || gp[1] != input.body || gp[2] != input.output ||
                          *cursor != 0x1d71f7u)) || !frame(top))
            return refuse();
        if (!Lease::try_push_call_pair(owner_.bank, top, *cursor,
                {transform ? 0x1d9040u : 0x1d71fbu, input.output}, {input.site, input.site + 5u},
                owner_.serial, lease_))
            return refuse();
        s.gp = gp;
        s.gp[1] = input.body;
        s.gp[4] = top - 8u;
        s.flags = flags;
        const auto saved_eax = s.gp[0];
        const auto saved_flags = s.flags;
        // Read after the real argument stores, including if the row aliases
        // the frame. Only ordinary synchronous borrows may be speculative.
        const auto read = [&](Word address, unsigned bytes, Word &value) {
            const auto view = owner_.bank.try_read_view(address, bytes);
            if (!view) return false;
            value = 0;
            std::memcpy(&value, view->data(), bytes);
            return true;
        };
        Word active{};
        if (native_phantom_island_detail::body_activity(s, active, [&](Word at) { *cursor = at; }, read)) {
            const bool island = s.gp[0] != 0;
            const std::byte value{static_cast<unsigned char>(active)};
            *cursor = island ? 0x315ca8u : 0x315c9bu;
            if (owner_.bank.try_callback_free_write(input.output, std::span(&value, 1))) {
                *cursor = island ? 0x315caau : 0x315c9eu;
                s.gp[0] = input.output;
                s.gp[4] = top;
                s.fp.status = s.fp.word();
                if (stats) {
                    if (transform) ++stats->transform;
                    else ++stats->tick;
                    stats->presented += lease_ != nullptr;
                }
                return {Result::direct, active};
            }
        }
        // No callee store committed. Retain both caller words, restore
        // the exact CALL prefix and let the same checked owner run once.
        *cursor = input.site;
        s.gp[0] = saved_eax;
        s.gp[1] = input.body;
        s.flags = saved_flags;
        if (stats) ++stats->declined;
        return {Result::dispatched, 0, stats ? &stats->faults : nullptr};
#else
        return refuse();
#endif
    }
public:
    Scope(Owner owner, const Services &services, World &world, const Lease *lease = nullptr)
        : owner_(owner), services_(services), world_(world), lease_(lease) {
        Provider::current = previous_ || reference() ? nullptr : &provider_;
    }
    ~Scope() { Provider::current = previous_; }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
};
} // namespace halo2::native_body_island_transfer
