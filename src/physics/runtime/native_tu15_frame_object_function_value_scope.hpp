#pragma once

#include "physics/runtime/native_tu15_frame_object_function_value.hpp"
#include "gameplay/objects/native_tu15_map_world_property_owners.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_object_function_value {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame object function value: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_OBJECT_FUNCTION_VALUE", "HALO2_REFERENCE_OBJECT_FUNCTION_VALUE",
                "HALO2_REFERENCE_MAP_WORLD_PROPERTY_CALLER", "HALO2_REFERENCE_MAP_WORLD_PROPERTY_QUERY",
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
        if (!native_motion_transfer::admit_depths(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 20u || (top & 3u) || top - 20u < owner_.low || top > owner_.high - 16u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        // Pre-validate all reads & writes for 0x11e490 + 0x1db800 before mutating state.
        Word obj_h{}, tbl{}, data{}, obj{}, comp_h{};
        if (!owner_.bank.try_write_extent(top - 20u, 20u) ||
            !try_u32(top, obj_h) ||
            !try_u32(0x4ecbd0u, tbl) ||
            !try_u32(tbl + 0x44u, data) ||
            !try_u32(data + ((obj_h & 0xffffu) * 3u) * 4u + 8u, obj) ||
            !try_u32(obj + 0xb4u, comp_h)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (comp_h != 0xffffffffu) {
            Word sym{}, out_f{}, out_b{}, cpool{}, cdata{};
            if (!try_u32(top + 4u, sym) ||
                !try_u32(top + 8u, out_f) ||
                !try_u32(top + 12u, out_b) ||
                !try_u32(0x52be5cu, cpool) ||
                !try_u32(cpool + 0x44u, cdata)) {
                if (stats) ++stats->policy;
                return false;
            }
            const Word comp_ptr = cdata + (((comp_h & 0xffffu) * 5u) << 5u);
            if (comp_ptr > 0xffffffffu - 0x1cu ||
                !owner_.bank.try_read_view(comp_ptr + 4u, 4u) ||
                !owner_.bank.try_read_view(comp_ptr + 0x1au, 2u) ||
                !owner_.bank.try_read_view(0x46a0c4u, 4u) ||
                !owner_.bank.try_read_view(0x46a0d0u, 4u) ||
                out_f > 0xffffffffu - 3u ||
                !owner_.bank.try_write_extent(out_f, 4u) ||
                !owner_.bank.try_write_extent(out_b, 1u)) {
                if (stats) ++stats->policy;
                return false;
            }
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
        const bool ok = native_map_world_property_owner_detail::bridge_caller<false>(
            s, [](auto &child) {
                if (!native_map_world_property_owner_detail::bridge_query<false>(child))
                    std::terminate();
            });
        if (!ok) std::terminate();
        owner_.cursor = 0x11e4e9u;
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
} // namespace halo2::native_frame_object_function_value
