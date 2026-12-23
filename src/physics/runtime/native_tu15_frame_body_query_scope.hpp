#pragma once

#include "physics/runtime/native_tu15_frame_body_query.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/native_tu15_frame_effect_body_kernel.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <span>

namespace halo2::native_frame_body_query {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using Lease = SourceRuntimeNativeWriteLease;

struct Counts {
    unsigned long long calls{}, direct{}, policy{}, inputs{}, writes{}, seats{}, vehicles{}, weapons{},
                       placements{}, effects{}, masks{}, hits{}, stores{};
    ~Counts() {
        if (calls) std::fprintf(stderr, "Native frame body queries: calls=%llu direct=%llu policy=%llu "
            "inputs=%llu writes=%llu seats=%llu vehicles=%llu weapons=%llu placements=%llu effects=%llu "
            "masks=%llu hits=%llu stores=%llu\n", calls, direct, policy, inputs, writes, seats, vehicles,
            weapons, placements, effects, masks, hits, stores);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts counts;
    return &counts;
}
inline bool reference() {
    static const bool disabled = [] {
        for (const auto *key : {"HALO2_REFERENCE_FRAME_BODY_QUERY", "HALO2_REFERENCE_SEAT_MODE",
                 "HALO2_VERIFY_SEAT_MODE", "HALO2_REFERENCE_EFFECT_RUNTIME", "HALO2_REFERENCE_FRAME_WORDS",
                 "HALO2_REFERENCE_WRITE_DISPATCH", "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES",
                 "HALO2_REFERENCE_SCALAR_STACK_POPS", "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS",
                 "HALO2_REFERENCE_SCOPED_ACCESS", "HALO2_REFERENCE_EMPTY_FP_TRANSFER",
                 "HALO2_REFERENCE_SCALAR_VECTOR_READS", "HALO2_REFERENCE_DIRECT_WRITE_FUSION",
                 "HALO2_REFERENCE_WARM_SCALAR_STORE",
                 "HALO2_CENSUS_NATIVE_BRIDGES", "HALO2_LIVE_DISPATCH_STATS"})
            if (std::getenv(key)) return true;
        return native_motion_transfer::reference() || native_object_body_owner_detail::reference();
    }();
    return disabled;
}

inline auto caller(Request a) -> unsigned long long Counts::* {
    switch (a.site) {
        case seat:      if (a.mask == 3) return &Counts::seats; break;
        case vehicle:   if (a.mask == 2) return &Counts::vehicles; break;
        case weapon:    if (a.mask == 3) return &Counts::weapons; break;
        case placement: if (a.mask == 0xffffffffu) return &Counts::placements; break;
        case effect:    if (a.mask == 0xffffffffu) return &Counts::effects; break;
    }
    return nullptr;
}

enum class Result { completed, inputs, writes };
inline Result deliver(const Owner &o, State &s, Request a, Counts *stats) {
    auto &g = s.gp;
    const Word sp = g[4];
    const auto count = caller(a);
    if (!count || g[0] != a.handle || sp < 8 || (sp & 3u) || sp - 8u < o.low ||
        std::uint64_t(sp) + 8u > o.high || std::endian::native != std::endian::little)
        return Result::inputs;
    // The real PUSH and CALL have retired. In particular B99CF can
    // overwrite one byte of the mask through the placement request.
    const auto frame = o.bank.try_write_extent(sp - 8u, 16);
    if (!frame) return Result::inputs;
    const auto cursor = std::as_bytes(std::span(&o.cursor, 1));
    const auto state = std::as_bytes(std::span(&s, 1));
    using native_object_scalar_transfer::overlaps;
    if (overlaps(*frame, cursor) || overlaps(*frame, state)) return Result::inputs;
    std::array<Word, 2> entry;
    std::memcpy(entry.data(), frame->data() + 8, 8);
    if (entry[0] != a.site + 5u || entry[1] != a.mask) return Result::inputs;
    native_frame_effect_transfer::BodyQuery q{false, a.handle, a.mask, g, g[1], g[2]};
    native_frame_effect_transfer::BodyView view{{o.bank, *frame, state, cursor}, q};
    const Word body = native_object_body_detail::lookup(view);
    if (!view.fields.valid) return Result::inputs;
    if (!o.unwatched(o.receipts, sp - 8u, 8u) ||
        !Lease::try_push_call_pair(o.bank, sp, o.cursor, {0xbcdf0u, g[6]}, {0xbcdf1u, g[7]}, o.serial))
        return Result::writes;
    g[0] = body;
    g[1] = q.ecx;
    g[2] = q.edx;
    g[4] = sp + 8;
    s.flags.logic(q.tested, 4);
    s.fp.status = s.fp.word();
    o.cursor = 0xbce48u;
    if (stats) {
        ++(stats->*count);
        stats->masks += view.selected != 0;
        stats->hits += body != 0;
        stats->stores += 2;
    }
    return Result::completed;
}

template<class World> class Scope {
    Owner owner_;
    const Services &services_;
    const World &world_;
    const Provider *previous_ = Provider::current;
    const Provider provider_{this, [](const void *p, State &s, Request a) {
        return static_cast<const Scope *>(p)->invoke(s, a);
    }};
    bool invoke(State &s, Request a) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        if (owner_.cursor != a.site || !native_motion_transfer::admit(world_, owner_, services_, s, &owner_.cursor) ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        const auto result = deliver(owner_, s, a, stats);
        if (stats) {
            if (result == Result::completed) ++stats->direct;
            else if (result == Result::inputs) ++stats->inputs;
            else ++stats->writes;
        }
        return result == Result::completed;
#else
        return false;
#endif
    }
public:
    Scope(Owner owner, const Services &services, const World &world)
        : owner_(owner), services_(services), world_(world) {
        Provider::current = previous_ || reference() ? nullptr : &provider_;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_body_query
