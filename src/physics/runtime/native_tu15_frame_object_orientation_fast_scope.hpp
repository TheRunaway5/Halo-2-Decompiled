#pragma once

#include "physics/runtime/native_tu15_frame_object_orientation_fast.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_object_orientation_fast {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, busy{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame object orientation fast: calls=%llu direct=%llu busy=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_OBJECT_ORIENTATION_FAST",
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
    bool try_u8(Word addr, std::uint8_t &out) const {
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
            top < 0x10u || (top & 3u) || top - 0x10u < owner_.low || top > owner_.high - 4u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word pool{}, rows{}, handle{}, obj{}, parent{}, obj_flags{}, tag_datum{}, tags{}, tag{};
        std::uint8_t tag_bc{};
        if (!owner_.bank.try_write_extent(top - 0x10u, 0x10u) ||
            !owner_.unwatched(owner_.receipts, top - 0x10u, 0x10u) ||
            !try_u32(0x4ecbd0u, pool) || !try_u32(pool + 0x44u, rows) ||
            !try_u32(top, handle) ||
            !try_u32(rows + (handle & 0xffffu) * 12u + 8u, obj) ||
            !try_u32(obj + 0x14u, parent)) {
            if (stats) ++stats->policy;
            return false;
        }
        int exit_stage = 0; // 0: parent != -1, 1: flags bit 7 set, 2: tag+0xbc bit 0 clear
        if (parent == 0xffffffffu) {
            if (!try_u32(obj + 4u, obj_flags)) {
                if (stats) ++stats->policy;
                return false;
            }
            if ((obj_flags >> 7u) & 1u) {
                exit_stage = 1;
            } else {
                if (!try_u32(obj, tag_datum) || !try_u32(0x4f0414u, tags) ||
                    !try_u32(tags + ((tag_datum & 0xffffu) << 4u) + 8u, tag) ||
                    !try_u8(tag + 0xbcu, tag_bc)) {
                    if (stats) ++stats->policy;
                    return false;
                }
                if ((tag_bc & 1u) == 0u) {
                    exit_stage = 2;
                } else {
                    if (stats) ++stats->busy;
                    return false;
                }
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
        s.gp[1] = pool;
        s.gp[2] = rows;
        s.push(0xfa8c9u, s.gp[3]);
        s.push(0xfa8cau, s.gp[5]);
        s.gp[5] = handle;
        s.gp[0] = s.flags.logic(handle & 0xffffu, 4);
        s.gp[0] = s.gp[0] * 3u;
        s.gp[3] = obj;
        s.flags.minus(parent, 0xffffffffu, 4);
        if (exit_stage >= 1) {
            s.gp[0] = s.flags.right(obj_flags, 7u, 4, false);
            s.flags.logic(s.reg(0, 1, 0) & 1u, 1);
            if (exit_stage == 2) {
                s.gp[1] = s.flags.logic(tag_datum & 0xffffu, 4);
                s.gp[2] = tags;
                s.gp[1] = s.flags.shift(s.gp[1], 4u, 4);
                s.gp[0] = tag;
                s.flags.logic(tag_bc & 1u, 1);
            }
        }
        s.gp[5] = s.pop();
        s.gp[3] = s.pop();
        s.pop();
        s.gp[4] += 4u;
        owner_.cursor = 0xfaa2cu;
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
} // namespace halo2::native_frame_object_orientation_fast
