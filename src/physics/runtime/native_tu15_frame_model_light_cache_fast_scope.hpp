#pragma once

#include "halo2/source_presented_model_pose_tu15.hpp"
#include "physics/runtime/native_tu15_frame_model_light_cache_fast.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_model_light_cache_fast {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, miss{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame model light cache fast: calls=%llu direct=%llu miss=%llu policy=%llu\n",
            calls, direct, miss, policy);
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
                "HALO2_REFERENCE_FRAME_MODEL_LIGHT_CACHE_FAST",
                "HALO2_REFERENCE_MODEL_LIGHT_CACHE_FAST",
                "HALO2_REFERENCE_PRT_HELPERS",
                "HALO2_REFERENCE_FRAME_WORDS", "HALO2_REFERENCE_WRITE_DISPATCH",
                "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES", "HALO2_REFERENCE_SCALAR_STACK_POPS",
                "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS", "HALO2_REFERENCE_SCOPED_ACCESS",
                "HALO2_REFERENCE_EMPTY_FP_TRANSFER", "HALO2_REFERENCE_SCALAR_VECTOR_READS",
                "HALO2_REFERENCE_DIRECT_WRITE_FUSION", "HALO2_REFERENCE_WARM_SCALAR_STORE",
                "HALO2_CENSUS_NATIVE_BRIDGES", "HALO2_LIVE_DISPATCH_STATS"})
            if (std::getenv(key)) return true;
        return native_motion_transfer::reference();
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
    bool try_u32(Word addr, Word &out) const {
        if (addr > 0xffffffffu - 3u) return false;
        const auto v = owner_.bank.try_read_view(addr, 4u);
        if (!v) return false;
        std::memcpy(&out, v->data(), 4u);
        return true;
    }
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        if (!native_motion_transfer::admit_depths_upto<World, 4>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            source_has_presented_model_pose_tu15(owner_.bank) ||
            top < 0x20u || (top & 3u) || top - 0x20u < owner_.low || top > owner_.high - 4u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word obj_handle{}, obj_pool{}, obj_headers{}, obj_ptr{}, cache_handle{}, cache_pool{}, cache_data{}, existing_owner{};
        if (!owner_.bank.try_write_extent(top - 0x20u, 0x20u) ||
            !owner_.unwatched(owner_.receipts, top - 0x20u, 0x20u) ||
            !try_u32(top, obj_handle) ||
            !try_u32(0x4ecbd0u, obj_pool) ||
            !try_u32(obj_pool + 0x44u, obj_headers) ||
            !try_u32(obj_headers + (obj_handle & 0xffffu) * 12u + 8u, obj_ptr) ||
            !try_u32(obj_ptr + 0xccu, cache_handle) ||
            !try_u32(0x515f14u, cache_pool)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (cache_handle == 0xffffffffu) {
            if (stats) ++stats->miss;
            return false;
        }
        if (!try_u32(cache_pool + 0x44u, cache_data) ||
            !try_u32(cache_data + ((cache_handle & 0xffffu) << 8u) + 4u, existing_owner)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (existing_owner != obj_handle) {
            if (stats) ++stats->miss;
            return false;
        }
        s.gp = req.gp;
        s.flags.cf = req.flags.cf;
        s.flags.pf = req.flags.pf;
        s.flags.af = req.flags.af;
        s.flags.zf = req.flags.zf;
        s.flags.sf = req.flags.sf;
        s.flags.of = req.flags.of;
        owner_.cursor = req.site;
        s.push(req.site, req.resume);
        s.gp[4] = s.flags.minus(s.gp[4], 0xcu, 4);
        s.push(0x3ddc3u, s.gp[3]);
        s.push(0x3ddc8u, s.gp[5]);
        physics_step_detail::w(s.memory, s.observe, 0x3dde2u, s.gp[4] + 0x10u, 4u, obj_ptr);
        s.push(0x3ddecu, s.gp[6]);
        s.push(0x3ddf2u, s.gp[7]);
        physics_step_detail::w(s.memory, s.observe, 0x3de0fu, s.gp[4] + 0x10u, 4u, cache_handle);
        s.gp[0] = cache_handle;
        s.gp[1] = obj_headers & 0xffffff00u;
        s.gp[2] = cache_data;
        s.gp[7] = s.pop();
        s.gp[6] = s.pop();
        s.gp[5] = s.pop();
        s.gp[3] = s.pop();
        s.gp[4] = s.flags.plus(s.gp[4], 0xcu, 4);
        s.pop();
        s.gp[4] += 4u;
        owner_.cursor = 0x3dfb7u;
        s.fp.status = s.fp.word();
        if (stats) ++stats->direct;
        return true;
#else
        (void)s; (void)req;
        return false;
#endif
    }
public:
    Scope(Owner owner, const Services &live, const World &world)
        : owner_(owner), live_(live), world_(world) {
        if (!reference()) Provider::current = &provider_;
    }
    ~Scope() { Provider::current = previous_; }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
};
} // namespace halo2::native_frame_model_light_cache_fast
