#pragma once

#include "physics/runtime/native_tu15_frame_object_activation_fast.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_object_activation_fast {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame object activation fast: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_OBJECT_ACTIVATION_FAST",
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
        const std::uint8_t dl = static_cast<std::uint8_t>(req.gp[2] & 0xffu);
        if (dl == 0u ||
            !native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 24u || (top & 3u) || top - 24u < owner_.low || top > owner_.high - 4u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word handle{}, hdr_tbl{}, arr{}, obj{};
        std::uint8_t type_b{};
        if (!read_u32(top, handle) ||
            !owner_.bank.try_write_extent(top - 20u, 20u) ||
            !owner_.unwatched(owner_.receipts, top - 20u, 20u) ||
            !read_u32(0x4ecbd0u, hdr_tbl) || hdr_tbl > 0xffffffffu - 0x47u ||
            !read_u32(hdr_tbl + 0x44u, arr)) {
            if (stats) ++stats->policy;
            return false;
        }
        const Word slot = (handle & 0xffffu) * 12u;
        if (arr > 0xffffffffu - slot - 11u ||
            !read_u8(arr + slot + 3u, type_b) || !read_u32(arr + slot + 8u, obj)) {
            if (stats) ++stats->policy;
            return false;
        }
        const Word mask = 1u << (type_b & 31u);
        bool skip_write = false;
        if (mask & 0x1883u) {
            std::uint8_t f0{};
            Word b4{};
            if (obj > 0xffffffffu - 0xc1u || !read_u8(obj + 0xc0u, f0)) {
                if (stats) ++stats->policy;
                return false;
            }
            if ((f0 >> 6) & 1u) {
                if (!read_u32(obj + 0xb4u, b4)) {
                    if (stats) ++stats->policy;
                    return false;
                }
                skip_write = (b4 != 0xffffffffu);
            }
        }
        if (!skip_write) {
            if (obj > 0xffffffffu - 0xc1u ||
                !owner_.bank.try_write_extent(obj + 0xc1u, 1u) ||
                !owner_.unwatched(owner_.receipts, obj + 0xc1u, 1u)) {
                if (stats) ++stats->policy;
                return false;
            }
        }
        if (mask & 0x3cu) {
            Word d4{};
            if (obj > 0xffffffffu - 0xd7u || !read_u32(obj + 0xd4u, d4) || d4 != 0xffffffffu) {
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
        s.gp[0] = r(s.memory, s.gp[4] + 4u, 4);
        s.push(0xbbbc4u, s.gp[3]);
        s.push(0xbbbc5u, s.gp[5]);
        s.gp[0] = s.flags.logic(s.gp[0] & 0xffffu, 4);
        s.push(0xbbbcbu, s.gp[6]);
        s.gp[6] = hdr_tbl;
        s.push(0xbbbd2u, s.gp[7]);
        s.gp[7] = s.gp[0] + s.gp[0] * 2u;
        s.gp[0] = arr;
        s.gp[7] = s.flags.shift(s.gp[7], 2u, 4);
        s.gp[1] = type_b;
        s.gp[5] = obj;
        s.gp[0] = s.flags.plus(s.gp[0], s.gp[7], 4);
        s.gp[3] = 1u;
        s.gp[3] = s.flags.shift(s.gp[3], static_cast<Word>(s.gp[1] & 0xffu), 4);
        s.flags.logic(s.gp[3] & 0x1883u, 4);
        bool to_bbc52 = s.flags.zf;
        if (!to_bbc52) {
            s.set(1, r(s.memory, s.gp[5] + 0xc0u, 1), 1, 0);
            s.set(1, s.flags.right(s.reg(1, 1, 0), 6u, 1, false), 1, 0);
            s.flags.logic(s.reg(1, 1, 0) & 1u, 1);
            to_bbc52 = s.flags.zf;
        }
        if (!to_bbc52) {
            s.gp[0] = r(s.memory, s.gp[5] + 0xb4u, 4);
            s.flags.minus(s.gp[0], 0xffffffffu, 4);
            to_bbc52 = s.flags.zf;
        }
        if (to_bbc52) {
            s.flags.logic(s.reg(2, 1, 0) & s.reg(2, 1, 0), 1);
            w(s.memory, s.observe, 0xbbc56u, s.gp[5] + 0xc1u, 1,
              s.flags.logic(r(s.memory, s.gp[5] + 0xc1u, 1) | 1u, 1));
        } else {
            s.flags.logic(s.reg(2, 1, 0) & s.reg(2, 1, 0), 1);
        }
        s.flags.logic(s.reg(3, 1, 0) & 0x1cu, 1);
        if (!s.flags.zf) {
            s.gp[0] = r(s.memory, s.gp[6] + 0x44u, 4);
            s.gp[7] = r(s.memory, s.gp[0] + s.gp[7] + 8u, 4);
            s.gp[0] = r(s.memory, s.gp[7] + 0xd4u, 4);
            s.flags.minus(s.gp[0], 0xffffffffu, 4);
        } else {
            s.flags.logic(s.reg(3, 1, 0) & 0x20u, 1);
            if (!s.flags.zf) {
                s.gp[1] = r(s.memory, s.gp[6] + 0x44u, 4);
                s.gp[7] = r(s.memory, s.gp[1] + s.gp[7] + 8u, 4);
                s.gp[0] = r(s.memory, s.gp[7] + 0xd4u, 4);
                s.flags.minus(s.gp[0], 0xffffffffu, 4);
            }
        }
        s.gp[7] = s.pop();
        s.gp[6] = s.pop();
        s.gp[5] = s.pop();
        s.gp[3] = s.pop();
        s.pop();
        s.gp[4] += 4u;
        owner_.cursor = 0xbbc85u;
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
} // namespace halo2::native_frame_object_activation_fast
