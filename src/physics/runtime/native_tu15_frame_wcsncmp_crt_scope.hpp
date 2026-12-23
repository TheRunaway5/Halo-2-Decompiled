#pragma once

#include "physics/runtime/native_tu15_frame_wcsncmp_crt.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_wcsncmp_crt {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame wcsncmp crt: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_WCSNCMP_CRT",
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
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 8u || (top & 3u) || top - 8u < owner_.low || top > owner_.high - 12u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word s1{}, s2{}, n{};
        if (!owner_.bank.try_write_extent(top - 8u, 20u) ||
            !owner_.unwatched(owner_.receipts, top - 8u, 20u) ||
            !read_u32(top, s1) || !read_u32(top + 4u, s2) || !read_u32(top + 8u, n)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (n != 0u) {
            if (n > 0x10000u) { if (stats) ++stats->policy; return false; }
            Word p1 = s1, p2 = s2, rem = n;
            for (;;) {
                std::uint16_t c1{}, c2{};
                if (!read_u16(p1, c1) || !read_u16(p2, c2)) { if (stats) ++stats->policy; return false; }
                --rem;
                if (rem == 0u || c1 == 0u || c1 != c2) break;
                p1 += 2u; p2 += 2u;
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
        s.push(0x32bde4u, s.gp[5]);
        s.gp[5] = s.gp[4];
        s.flags.minus(r(s.memory, s.gp[5] + 0x10u, 4), 0u, 4);
        Word exit_pc{};
        if (s.flags.zf) {
            s.gp[0] = s.flags.logic(0u, 4);
            s.gp[5] = s.pop();
            exit_pc = 0x32bdf0u;
        } else {
            s.gp[1] = s1;
            s.gp[2] = s2;
            for (;;) {
                w(s.memory, s.observe, 0x32bdf7u, s.gp[5] + 0x10u, 4,
                  s.flags.increment(r(s.memory, s.gp[5] + 0x10u, 4), 4, true));
                if (s.flags.zf) break;
                s.set(0, r(s.memory, s.gp[1], 2), 2, 0);
                s.flags.logic(s.reg(0, 2, 0), 2);
                if (s.flags.zf) break;
                s.flags.minus(s.reg(0, 2, 0), r(s.memory, s.gp[2], 2), 2);
                if (!s.flags.zf) break;
                s.gp[1] = s.flags.increment(s.gp[1], 4, false);
                s.gp[1] = s.flags.increment(s.gp[1], 4, false);
                s.gp[2] = s.flags.increment(s.gp[2], 4, false);
                s.gp[2] = s.flags.increment(s.gp[2], 4, false);
            }
            s.gp[0] = r(s.memory, s.gp[1], 2);
            s.gp[1] = r(s.memory, s.gp[2], 2);
            s.gp[0] = s.flags.minus(s.gp[0], s.gp[1], 4);
            s.gp[5] = s.pop();
            exit_pc = 0x32be18u;
        }
        s.pop();
        owner_.cursor = exit_pc;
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
} // namespace halo2::native_frame_wcsncmp_crt
