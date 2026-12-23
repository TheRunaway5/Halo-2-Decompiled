#pragma once

#include "physics/runtime/native_tu15_frame_havok_body_property_pair.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_havok_body_property_pair {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame havok body property pair: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_HAVOK_BODY_PROPERTY_PAIR",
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
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        const Word idx = req.gp[0];
        const Word comp = req.gp[1];
        const Word out2 = req.gp[3];
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 12u || (top & 3u) || top - 12u < owner_.low || top > owner_.high - 4u ||
            comp > 0xffffffffu - 0x7fu || out2 > 0xffffffffu - 3u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word out1{}, arr{}, ent{}, b1{}, b2{}, n1{}, n2{}, p1{}, p2{};
        if (!owner_.bank.try_write_extent(top - 12u, 12u) ||
            !owner_.unwatched(owner_.receipts, top - 12u, 12u) ||
            !read_u32(top, out1) || out1 > 0xffffffffu - 3u ||
            !owner_.bank.try_write_extent(out1, 4u) ||
            !owner_.unwatched(owner_.receipts, out1, 4u) ||
            !owner_.bank.try_write_extent(out2, 4u) ||
            !owner_.unwatched(owner_.receipts, out2, 4u) ||
            !read_u32(comp + 0x7cu, arr) ||
            !read_u32(arr + (idx * 3u) * 4u + 8u, ent) || ent > 0xffffffffu - 0x13u ||
            !read_u32(ent + 0xcu, b1) || b1 > 0xffffffffu - 0x37u ||
            !read_u32(ent + 0x10u, b2) || b2 > 0xffffffffu - 0x37u ||
            !read_u32(b1 + 0x34u, n1) || !read_u32(b2 + 0x34u, n2)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (static_cast<std::int32_t>(n1) > 0) {
            if (n1 > 0x1000u || !read_u32(b1 + 0x30u, p1) ||
                p1 > 0xffffffffu - n1 * 8u ||
                !owner_.bank.try_read_view(p1, n1 * 8u).has_value()) {
                if (stats) ++stats->policy;
                return false;
            }
        }
        if (static_cast<std::int32_t>(n2) > 0) {
            if (n2 > 0x1000u || !read_u32(b2 + 0x30u, p2) ||
                p2 > 0xffffffffu - n2 * 8u ||
                !owner_.bank.try_read_view(p2, n2 * 8u).has_value()) {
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
        s.gp[2] = b1;
        s.gp[1] = n1;
        s.gp[0] = b2;
        s.push(0xde8d5u, s.gp[6]);
        s.gp[6] = s.flags.logic(0u, 4);
        s.flags.logic(s.gp[1], 4);
        s.push(0xde8dau, s.gp[7]);
        bool found1 = false;
        if (!(s.flags.zf || (s.flags.sf != s.flags.of))) {
            s.gp[2] = p1;
            s.gp[7] = p1;
            for (;;) {
                s.flags.minus(r(s.memory, s.gp[7], 4), 0x2002u, 4);
                if (s.flags.zf) {
                    s.gp[6] = r(s.memory, 4u + s.gp[2] + s.gp[6] * 8u, 4);
                    found1 = true;
                    break;
                }
                s.gp[6] = s.flags.increment(s.gp[6], 4, false);
                s.gp[7] = s.flags.plus(s.gp[7], 8u, 4);
                s.flags.minus(s.gp[6], s.gp[1], 4);
                if (s.flags.sf == s.flags.of) break;
            }
        }
        if (!found1) s.gp[6] = s.flags.logic(0u, 4);
        s.gp[1] = out1;
        w(s.memory, s.observe, 0xde8f8u, out1, 4, s.gp[6]);
        s.gp[2] = n2;
        s.gp[1] = s.flags.logic(0u, 4);
        s.flags.logic(s.gp[2], 4);
        if (!(s.flags.zf || (s.flags.sf != s.flags.of))) {
            s.gp[7] = p2;
            s.gp[6] = p2;
            for (;;) {
                s.flags.minus(r(s.memory, s.gp[6], 4), 0x2001u, 4);
                if (s.flags.zf) {
                    s.gp[1] = r(s.memory, 4u + s.gp[7] + s.gp[1] * 8u, 4);
                    s.flags.minus(s.gp[1], 0xffffffffu, 4);
                    if (s.flags.zf) {
                        s.gp[7] = s.pop();
                        s.gp[6] = s.pop();
                        w(s.memory, s.observe, 0xde95au, out2, 4, 0xffffffffu);
                        s.pop();
                        s.gp[4] += 4u;
                        owner_.cursor = 0xde960u;
                        s.fp.status = s.fp.word();
                        if (stats) ++stats->direct;
                        return true;
                    }
                    break;
                }
                s.gp[1] = s.flags.increment(s.gp[1], 4, false);
                s.gp[6] = s.flags.plus(s.gp[6], 8u, 4);
                s.flags.minus(s.gp[1], s.gp[2], 4);
                if (s.flags.sf == s.flags.of) break;
            }
        }
        s.gp[1] = s.flags.logic(0u, 4);
        s.flags.logic(s.gp[2], 4);
        if (!(s.flags.zf || (s.flags.sf != s.flags.of))) {
            s.gp[6] = p2;
            s.gp[0] = p2;
            for (;;) {
                s.flags.minus(r(s.memory, s.gp[0], 4), 0x2002u, 4);
                if (s.flags.zf) {
                    s.gp[1] = r(s.memory, 4u + s.gp[6] + s.gp[1] * 8u, 4);
                    s.gp[7] = s.pop();
                    s.gp[6] = s.pop();
                    w(s.memory, s.observe, 0xde953u, out2, 4, s.gp[1]);
                    s.pop();
                    s.gp[4] += 4u;
                    owner_.cursor = 0xde955u;
                    s.fp.status = s.fp.word();
                    if (stats) ++stats->direct;
                    return true;
                }
                s.gp[1] = s.flags.increment(s.gp[1], 4, false);
                s.gp[0] = s.flags.plus(s.gp[0], 8u, 4);
                s.flags.minus(s.gp[1], s.gp[2], 4);
                if (s.flags.sf == s.flags.of) break;
            }
        }
        s.gp[7] = s.pop();
        s.gp[1] = s.flags.logic(0u, 4);
        s.gp[6] = s.pop();
        w(s.memory, s.observe, 0xde948u, out2, 4, s.gp[1]);
        s.pop();
        s.gp[4] += 4u;
        owner_.cursor = 0xde94au;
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
} // namespace halo2::native_frame_havok_body_property_pair
