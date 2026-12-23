#pragma once

#include "physics/runtime/native_tu15_frame_object_body.hpp"
#include "gameplay/objects/native_tu15_object_body_source_owner.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include <cstdio>
#include <cstdlib>

namespace halo2::native_frame_object_body {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame object body: calls=%llu direct=%llu policy=%llu\n",
            calls, direct, policy);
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
        for (const auto *key : {
                "HALO2_REFERENCE_FRAME_OBJECT_BODY", "HALO2_REFERENCE_OBJECT_BODY",
                "HALO2_REFERENCE_FRAME_BODY_QUERY", "HALO2_REFERENCE_FIRST_PERSON_UNIT",
                "HALO2_VERIFY_FIRST_PERSON_UNIT", "HALO2_REFERENCE_OBJECT_MATERIAL_LOOKUP",
                "HALO2_VERIFY_OBJECT_MATERIAL_LOOKUP", "HALO2_REFERENCE_ACTION_ALLOWED",
                "HALO2_VERIFY_ACTION_ALLOWED", "HALO2_REFERENCE_DIRECTOR_AIM",
                "HALO2_VERIFY_DIRECTOR_AIM", "HALO2_REFERENCE_ITEM_PICKUP",
                "HALO2_VERIFY_ITEM_PICKUP", "HALO2_REFERENCE_UNIT_VIEW",
                "HALO2_VERIFY_UNIT_VIEW", "HALO2_REFERENCE_HUD_WEAPON_FLAGS",
                "HALO2_VERIFY_HUD_WEAPON_FLAGS", "HALO2_REFERENCE_UPDATE_COMMON",
                "HALO2_VERIFY_UPDATE_COMMON", "HALO2_REFERENCE_FRAME_WORDS",
                "HALO2_REFERENCE_WRITE_DISPATCH", "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES",
                "HALO2_REFERENCE_SCALAR_STACK_POPS", "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS",
                "HALO2_REFERENCE_SCOPED_ACCESS", "HALO2_REFERENCE_EMPTY_FP_TRANSFER",
                "HALO2_REFERENCE_SCALAR_VECTOR_READS", "HALO2_REFERENCE_DIRECT_WRITE_FUSION",
                "HALO2_REFERENCE_WARM_SCALAR_STORE", "HALO2_CENSUS_NATIVE_BRIDGES",
                "HALO2_LIVE_DISPATCH_STATS"})
            if (std::getenv(key)) return true;
        return native_motion_transfer::reference() ||
               native_object_body_owner_detail::reference();
    }();
    return disabled;
}

template<class World> class Scope {
    const Owner owner_;
    const Services &live_;
    const World &world_;
    const Provider *previous_ = Provider::current;
    const Provider provider_{this, [](const void *p, State &s, Request r) {
        return static_cast<const Scope *>(p)->invoke(s, r);
    }};
    bool invoke(State &s, Request r) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = r.gp[4];
        // Site 0x27e777 has an MCC intercept in physics_live_world_tu15.cpp.
        if (r.site == 0x27e777u ||
            !native_motion_transfer::admit(world_, owner_, live_, s, r.cursor) ||
            !native_object_body_owner_detail::admitted<true>(s) ||
            top < 12u || (top & 3u) || top - 12u < owner_.low || top > owner_.high - 4u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        s.gp = r.gp;
        s.flags.cf = r.flags.cf;
        s.flags.pf = r.flags.pf;
        s.flags.af = r.flags.af;
        s.flags.zf = r.flags.zf;
        s.flags.sf = r.flags.sf;
        s.flags.of = r.flags.of;
        owner_.cursor = r.site;
        s.push(r.site, r.resume);
        if (native_object_body_owner_detail::bridge<true>(s) != 0xffffffffu) std::terminate();
        s.fp.status = s.fp.word();
        if (stats) ++stats->direct;
        return true;
#else
        return false;
#endif
    }
public:
    Scope(Owner owner, const Services &live, const World &world)
        : owner_(owner), live_(live), world_(world) {
        Provider::current = previous_ ? previous_ : (reference() ? nullptr : &provider_);
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_object_body
