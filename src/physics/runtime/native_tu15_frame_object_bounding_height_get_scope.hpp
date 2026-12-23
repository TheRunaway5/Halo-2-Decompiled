#pragma once

#include "physics/runtime/native_tu15_frame_object_bounding_height_get.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_object_bounding_height_get {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{}, attached{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame object bounding height get: calls=%llu direct=%llu policy=%llu attached=%llu\n",
            calls, direct, policy, attached);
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
                "HALO2_REFERENCE_FRAME_OBJECT_BOUNDING_HEIGHT_GET",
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
    bool writable(Word addr, Word size) const {
        return addr <= 0xffffffffu - (size - 1u) &&
               owner_.bank.try_write_extent(addr, size) &&
               owner_.unwatched(owner_.receipts, addr, size);
    }
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 24u || (top & 3u) || top - 24u < owner_.low || top > owner_.high - 8u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word out_rad{}, out_h{}, tbl{}, arr{}, obj{}, parent{}, tag_h{}, tags{}, tag{}, tmp{};
        const Word out_pos = req.gp[1];
        const Word slot_off = (req.gp[0] & 0xffffu) * 12u + 8u;
        if (!writable(top - 24u, 24u) ||
            !read_u32(top, out_rad) || !read_u32(top + 4u, out_h) ||
            !read_u32(0x4ecbd0u, tbl) || tbl > 0xffffffffu - 0x47u ||
            !read_u32(tbl + 0x44u, arr) ||
            std::uint64_t(arr) + slot_off + 4ull > 0x100000000ull ||
            !read_u32(arr + slot_off, obj) || obj > 0xffffffffu - 0x2c7u ||
            !read_u32(obj + 0x14u, parent)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (parent != 0xffffffffu) {
            if (stats) ++stats->attached;
            return false;
        }
        if (!read_u32(obj, tag_h) || !read_u32(0x4f0414u, tags) ||
            !read_u32(obj + 0x64u, tmp) || !read_u32(obj + 0x68u, tmp) || !read_u32(obj + 0x6cu, tmp) ||
            !read_u32(obj + 0x2c4u, tmp)) {
            if (stats) ++stats->policy;
            return false;
        }
        const Word tag_off = (tag_h & 0xffffu) * 16u + 8u;
        if (std::uint64_t(tags) + tag_off + 4ull > 0x100000000ull ||
            !read_u32(tags + tag_off, tag) || tag > 0xffffffffu - 0x273u ||
            !read_u32(tag + 0x264u, tmp) || !read_u32(tag + 0x268u, tmp) ||
            !read_u32(tag + 0x26cu, tmp) || !read_u32(tag + 0x270u, tmp) ||
            !read_u32(0x46a11cu, tmp) ||
            !writable(out_pos, 12u) || !writable(out_rad, 4u) || !writable(out_h, 4u)) {
            if (stats) ++stats->policy;
            return false;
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
        s.set(2, r(s.memory, 0x4ecbd0u, 4), 4, 0);
        s.set(2, r(s.memory, 0x44u + s.gp[2], 4), 4, 0);
        s.push(0xe1b49u, s.reg(3, 4, 0));
        s.push(0xe1b4au, s.reg(5, 4, 0));
        s.set(5, r(s.memory, 0x10u + s.gp[4], 4), 4, 0);
        s.push(0xe1b4fu, s.reg(6, 4, 0));
        s.set(6, s.reg(1, 4, 0), 4, 0);
        s.set(1, s.reg(0, 4, 0), 4, 0);
        s.set(1, s.flags.logic(s.reg(1, 4, 0) & 0xffffu, 4), 4, 0);
        s.set(1, s.gp[1] + s.gp[1] * 2u, 4, 0);
        s.set(3, r(s.memory, 0x8u + s.gp[2] + s.gp[1] * 4u, 4), 4, 0);
        s.set(1, r(s.memory, s.gp[3], 4), 4, 0);
        s.set(2, r(s.memory, 0x4f0414u, 4), 4, 0);
        s.set(1, s.flags.logic(s.reg(1, 4, 0) & 0xffffu, 4), 4, 0);
        s.set(1, s.flags.shift(s.reg(1, 4, 0), 4u, 4), 4, 0);
        s.push(0xe1b72u, s.reg(7, 4, 0));
        s.set(7, r(s.memory, 0x8u + s.gp[1] + s.gp[2], 4), 4, 0);
        // Inline unattached 0xbbe00 (object_position).
        s.push(0xe1b77u, 0xe1b7cu);
        s.set(1, r(s.memory, 0x4ecbd0u, 4), 4, 0);
        s.set(2, r(s.memory, 0x44u + s.gp[1], 4), 4, 0);
        s.set(0, s.flags.logic(s.reg(0, 4, 0) & 0xffffu, 4), 4, 0);
        s.set(0, s.gp[0] + s.gp[0] * 2u, 4, 0);
        s.set(0, r(s.memory, 0x8u + s.gp[2] + s.gp[0] * 4u, 4), 4, 0);
        s.set(1, r(s.memory, 0x14u + s.gp[0], 4), 4, 0);
        s.flags.minus(s.reg(1, 4, 0), 0xffffffffu, 4);
        s.set(0, s.flags.plus(s.reg(0, 4, 0), 0x64u, 4), 4, 0);
        s.set(2, r(s.memory, s.gp[0], 4), 4, 0);
        s.set(1, s.reg(6, 4, 0), 4, 0);
        w(s.memory, s.observe, 0xbbe24u, s.gp[1], 4, s.reg(2, 4, 0));
        s.set(2, r(s.memory, 0x4u + s.gp[0], 4), 4, 0);
        w(s.memory, s.observe, 0xbbe29u, 0x4u + s.gp[1], 4, s.reg(2, 4, 0));
        s.set(0, r(s.memory, 0x8u + s.gp[0], 4), 4, 0);
        w(s.memory, s.observe, 0xbbe2fu, 0x8u + s.gp[1], 4, s.reg(0, 4, 0));
        s.set(0, s.reg(6, 4, 0), 4, 0);
        s.pop();
        // Tail of 0xe1b40.
        s.flags.logic(r(s.memory, 0x264u + s.gp[7], 1) & 1u, 1);
        if (s.flags.zf) {
            s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x270u + s.gp[7], 4)));
            s.xmm[0] = _mm_add_ss(s.xmm[0], _mm_set_ss(f(r(s.memory, 0x8u + s.gp[6], 4))));
            w(s.memory, s.observe, 0xe1b92u, 0x8u + s.gp[6], 4, u(_mm_cvtss_f32(s.xmm[0])));
        }
        s.set(0, r(s.memory, 0x264u + s.gp[7], 4), 4, 0);
        s.set(0, s.flags.right(s.reg(0, 4, 0), 1u, 4, false), 4, 0);
        s.flags.logic(s.reg(0, 1, 0) & 1u, 1);
        Word exit_pc;
        if (!s.flags.zf) {
            s.set(1, r(s.memory, 0x14u + s.gp[4], 4), 4, 0);
            s.xmm[0] = _mm_xor_ps(s.xmm[0], s.xmm[0]);
            w(s.memory, s.observe, 0xe1baau, s.gp[1], 4, u(_mm_cvtss_f32(s.xmm[0])));
            s.set(2, r(s.memory, 0x270u + s.gp[7], 4), 4, 0);
            s.set(7, s.pop(), 4, 0);
            s.set(6, s.pop(), 4, 0);
            w(s.memory, s.observe, 0xe1bb6u, s.gp[5], 4, s.reg(2, 4, 0));
            s.set(5, s.pop(), 4, 0);
            s.set(3, s.pop(), 4, 0);
            exit_pc = 0xe1bbbu;
        } else {
            s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x26cu + s.gp[7], 4)));
            s.xmm[0] = _mm_sub_ss(s.xmm[0], _mm_set_ss(f(r(s.memory, 0x268u + s.gp[7], 4))));
            s.xmm[0] = _mm_mul_ss(s.xmm[0], _mm_set_ss(f(r(s.memory, 0x2c4u + s.gp[3], 4))));
            s.xmm[1] = _mm_set_ss(f(r(s.memory, 0x270u + s.gp[7], 4)));
            s.xmm[0] = _mm_add_ss(s.xmm[0], _mm_set_ss(f(r(s.memory, 0x268u + s.gp[7], 4))));
            s.xmm[1] = _mm_mul_ss(s.xmm[1], _mm_set_ss(f(r(s.memory, 0x46a11cu, 4))));
            s.set(0, r(s.memory, 0x14u + s.gp[4], 4), 4, 0);
            s.xmm[0] = _mm_sub_ss(s.xmm[0], s.xmm[1]);
            w(s.memory, s.observe, 0xe1bf6u, s.gp[0], 4, u(_mm_cvtss_f32(s.xmm[0])));
            s.set(1, r(s.memory, 0x270u + s.gp[7], 4), 4, 0);
            s.set(7, s.pop(), 4, 0);
            s.set(6, s.pop(), 4, 0);
            w(s.memory, s.observe, 0xe1c02u, s.gp[5], 4, s.reg(1, 4, 0));
            s.set(5, s.pop(), 4, 0);
            s.set(3, s.pop(), 4, 0);
            exit_pc = 0xe1c07u;
        }
        s.pop();
        s.gp[4] += 8u;
        owner_.cursor = exit_pc;
        s.fp.status = s.fp.word();
        if (stats) ++stats->direct;
        return true;
#else
        (void)s; (void)req; return false;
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
} // namespace halo2::native_frame_object_bounding_height_get
