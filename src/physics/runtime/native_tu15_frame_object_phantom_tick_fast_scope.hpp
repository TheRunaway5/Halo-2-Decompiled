#pragma once

#include "physics/runtime/native_tu15_frame_object_phantom_tick_fast.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_object_phantom_tick_fast {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, busy{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame object phantom tick fast: calls=%llu direct=%llu busy=%llu policy=%llu\n",
            calls, direct, busy, policy);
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
                "HALO2_REFERENCE_FRAME_OBJECT_PHANTOM_TICK_FAST",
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
    bool read_u32(Word addr, Word &out) const {
        if (addr > 0xffffffffu - 3u) return false;
        const auto v = owner_.bank.try_read_view(addr, 4u);
        if (!v) return false;
        std::memcpy(&out, v->data(), 4u);
        return true;
    }
    bool read_u16(Word addr, std::uint16_t &out) const {
        if (addr > 0xffffffffu - 1u) return false;
        const auto v = owner_.bank.try_read_view(addr, 2u);
        if (!v) return false;
        std::memcpy(&out, v->data(), 2u);
        return true;
    }
    bool read_u8(Word addr, std::uint8_t &out) const {
        const auto v = owner_.bank.try_read_view(addr, 1u);
        if (!v) return false;
        out = std::to_integer<std::uint8_t>((*v)[0]);
        return true;
    }
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 8u || (top & 3u) || top - 8u < owner_.low || top > owner_.high - 4u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word handle{}, hdr_tbl{}, arr{}, obj{}, b4{}, time_ptr{}, ticks{};
        std::uint16_t flags_w{};
        std::uint8_t c1{};
        if (!owner_.bank.try_write_extent(top - 8u, 8u) ||
            !owner_.unwatched(owner_.receipts, top - 8u, 8u) ||
            !read_u32(top, handle) ||
            !read_u32(0x4ecbd0u, hdr_tbl) || hdr_tbl > 0xffffffffu - 0x47u ||
            !read_u32(hdr_tbl + 0x44u, arr)) {
            if (stats) ++stats->policy;
            return false;
        }
        const Word slot = (handle & 0xffffu) * 12u;
        if (arr > 0xffffffffu - slot - 11u || !read_u32(arr + slot + 8u, obj) ||
            obj > 0xffffffffu - 0xc1u || !read_u16(obj + 0xc0u, flags_w)) {
            if (stats) ++stats->policy;
            return false;
        }
        if ((flags_w >> 12) & 1u) {
            if (!read_u32(obj + 0xb4u, b4)) {
                if (stats) ++stats->policy;
                return false;
            }
            if (b4 != 0xffffffffu) {
                if (stats) ++stats->busy;
                return false;
            }
        }
        if (!read_u8(obj + 0xc1u, c1)) {
            if (stats) ++stats->policy;
            return false;
        }
        if ((c1 & 1u) == 0u) {
            if (!read_u32(0x51df54u, time_ptr) || time_ptr > 0xffffffffu - 0xbu ||
                !read_u32(time_ptr + 8u, ticks) ||
                !owner_.bank.try_write_extent(obj + 0xbcu, 4u) ||
                !owner_.unwatched(owner_.receipts, obj + 0xbcu, 4u)) {
                if (stats) ++stats->policy;
                return false;
            }
        }
        using namespace physics_step_detail;
        s.gp = req.gp;
        s.flags.cf = req.flags.cf;
        s.flags.pf = req.flags.pf;
        s.flags.af = req.flags.af;
        s.flags.zf = req.flags.zf;
        s.flags.sf = req.flags.sf;
        s.flags.of = req.flags.of;
        owner_.cursor = req.site;
        s.push(req.site, req.resume);
        s.gp[0] = handle;
        s.gp[1] = hdr_tbl;
        s.gp[2] = arr;
        s.gp[0] = s.flags.logic(s.gp[0] & 0xffffu, 4);
        s.gp[0] = s.gp[0] + s.gp[0] * 2u;
        s.push(0x11e425u, s.gp[6]);
        s.gp[6] = obj;
        s.gp[1] = s.flags.logic(0u, 4);
        s.set(1, flags_w, 2, 0);
        s.set(0, s.flags.logic(0u, 1), 1, 0);
        s.gp[1] = s.flags.right(s.gp[1], 0xcu, 4, false);
        s.flags.logic(s.reg(1, 1, 0) & 1u, 1);
        if (!s.flags.zf) {
            s.gp[1] = b4;
            s.flags.minus(s.gp[1], 0xffffffffu, 4);
        }
        s.flags.logic(c1 & 1u, 1);
        if (s.flags.zf) {
            s.gp[1] = time_ptr;
            s.gp[2] = ticks;
            w(s.memory, s.observe, 0x11e47du, obj + 0xbcu, 4, s.gp[2]);
            s.set(0, 1u, 1, 0);
        }
        s.gp[6] = s.pop();
        s.pop();
        s.gp[4] += 4u;
        owner_.cursor = 0x11e486u;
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
} // namespace halo2::native_frame_object_phantom_tick_fast
