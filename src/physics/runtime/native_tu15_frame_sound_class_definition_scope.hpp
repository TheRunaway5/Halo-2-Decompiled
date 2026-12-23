#pragma once

#include "physics/runtime/native_tu15_frame_sound_class_definition.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_sound_class_definition {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame sound class definition: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_SOUND_CLASS_DEFINITION",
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
            top < 4u || (top & 3u) || top - 4u < owner_.low || top > owner_.high - 4u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word globals{}, cnt{}, blk{}, tag_h{}, tags{}, tag_def{}, base{};
        std::uint16_t cls_w{};
        if (!owner_.bank.try_write_extent(top - 4u, 4u) ||
            !owner_.unwatched(owner_.receipts, top - 4u, 4u) ||
            !read_u32(0x4ecc1cu, globals) || globals > 0xffffffffu - 0xc7u ||
            !read_u32(globals + 0xc0u, cnt)) {
            if (stats) ++stats->policy;
            return false;
        }
        blk = 0u;
        if (cnt != 0u && !read_u32(globals + 0xc4u, blk)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (blk > 0xffffffffu - 7u || !read_u32(blk + 4u, tag_h) ||
            !read_u32(0x4f0414u, tags) ||
            !read_u32(tags + ((tag_h & 0xffffu) << 4u) + 8u, tag_def) ||
            tag_def > 0xffffffffu - 7u || !read_u32(tag_def + 4u, base) ||
            !read_u16(top, cls_w)) {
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
        s.gp[0] = globals;
        s.gp[1] = cnt;
        s.flags.logic(s.gp[1], 4);
        if (!s.flags.zf) s.gp[0] = blk;
        else s.gp[0] = s.flags.logic(0u, 4);
        s.gp[0] = tag_h;
        s.gp[1] = tags;
        s.gp[0] = s.flags.logic(s.gp[0] & 0xffffu, 4);
        s.gp[0] = s.flags.shift(s.gp[0], 4u, 4);
        s.gp[2] = tag_def;
        s.gp[0] = static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(cls_w)));
        s.gp[1] = base;
        s.gp[0] = s.flags.product(s.gp[0], 0x5cu);
        s.gp[0] = s.flags.plus(s.gp[0], s.gp[1], 4);
        s.pop();
        s.gp[4] += 4u;
        owner_.cursor = 0x22825bu;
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
} // namespace halo2::native_frame_sound_class_definition
