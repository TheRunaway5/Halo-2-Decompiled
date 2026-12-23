#pragma once

#include "physics/runtime/native_tu15_frame_unit_seat_bytes_valid.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_unit_seat_bytes_valid {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame unit seat bytes valid: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_UNIT_SEAT_BYTES_VALID",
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
        const Word obj_h = req.gp[0];
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 8u || (top & 3u) || top - 8u < owner_.low || top > owner_.high ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word pool{}, rows{}, obj{};
        std::uint8_t b0{}, b1{};
        const Word slot = obj_h & 0xffffu;
        if (!owner_.bank.try_write_extent(top - 8u, 8u) ||
            !owner_.unwatched(owner_.receipts, top - 8u, 8u) ||
            !read_u32(0x4ecbd0u, pool) || pool > 0xffffffffu - 0x47u ||
            !read_u32(pool + 0x44u, rows) ||
            !read_u32(rows + slot * 12u + 8u, obj) || obj > 0xffffffffu - 0x213u ||
            !read_u8(obj + 0x212u, b0) || (b0 != 0xffu && !read_u8(obj + 0x213u, b1))) {
            if (stats) ++stats->policy;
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
        s.gp[1] = pool;
        s.gp[2] = rows;
        s.gp[0] = s.flags.logic(s.gp[0] & 0xffffu, 4);
        s.gp[0] = s.gp[0] + s.gp[0] * 2u;
        s.gp[1] = obj;
        s.push(0xcfb55u, s.gp[3]);
        s.set(3, b0, 1, 0);
        s.set(2, s.flags.logic(s.reg(2, 1, 0) | 0xffu, 1), 1, 0);
        s.set(0, s.flags.logic(0u, 1), 1, 0);
        s.flags.minus(s.reg(3, 1, 0), s.reg(2, 1, 0), 1);
        if (!s.flags.zf) {
            s.flags.minus(b1, s.reg(2, 1, 0), 1);
            if (!s.flags.zf) s.set(0, 1u, 1, 0);
        }
        s.gp[3] = s.pop();
        s.pop();
        owner_.cursor = 0xcfb70u;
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
} // namespace halo2::native_frame_unit_seat_bytes_valid
