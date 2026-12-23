#pragma once

#include "physics/runtime/native_tu15_frame_transform_product.hpp"
#include "rendering/renderer/native_tu15_transform_product.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include <cstdio>
#include <cstdlib>

namespace halo2::native_frame_transform_product {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame transform product: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_TRANSFORM_PRODUCT", "HALO2_REFERENCE_TRANSFORM_PRODUCT",
                "HALO2_VERIFY_TRANSFORM_PRODUCT", "HALO2_REFERENCE_NODE_GATHER",
                "HALO2_VERIFY_NODE_GATHER", "HALO2_REFERENCE_NODE_CHAIN",
                "HALO2_VERIFY_NODE_CHAIN", "HALO2_REFERENCE_NODE_HIERARCHY",
                "HALO2_VERIFY_NODE_HIERARCHY", "HALO2_REFERENCE_MODEL_RECORD",
                "HALO2_VERIFY_MODEL_RECORD", "HALO2_REFERENCE_OBJECT_FRAME",
                "HALO2_VERIFY_OBJECT_FRAME", "HALO2_REFERENCE_RECORD_PLACE",
                "HALO2_VERIFY_RECORD_PLACE", "HALO2_REFERENCE_EFFECT_PART_PLACES",
                "HALO2_VERIFY_EFFECT_PART_PLACES", "HALO2_REFERENCE_UPDATE_COMMON",
                "HALO2_VERIFY_UPDATE_COMMON", "HALO2_REFERENCE_FRAME_WORDS",
                "HALO2_REFERENCE_WRITE_DISPATCH", "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES",
                "HALO2_REFERENCE_SCALAR_STACK_POPS", "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS",
                "HALO2_REFERENCE_SCOPED_ACCESS", "HALO2_REFERENCE_EMPTY_FP_TRANSFER",
                "HALO2_REFERENCE_SCALAR_VECTOR_READS", "HALO2_REFERENCE_DIRECT_WRITE_FUSION",
                "HALO2_REFERENCE_WARM_SCALAR_STORE", "HALO2_CENSUS_NATIVE_BRIDGES",
                "HALO2_LIVE_DISPATCH_STATS"})
            if (std::getenv(key)) return true;
        return native_motion_transfer::reference() ||
               native_transform_product_detail::reference_mode() ||
               native_transform_product_detail::verify_mode();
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
        if (!native_motion_transfer::admit(world_, owner_, live_, s, r.cursor) ||
            top < 4u || (top & 3u) || top - 4u < owner_.low || top > owner_.high - 4u ||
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
        auto unreachable = [](State &) { std::terminate(); };
        if (!native_transform_product_detail::bridge(s, unreachable)) std::terminate();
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
} // namespace halo2::native_frame_transform_product
