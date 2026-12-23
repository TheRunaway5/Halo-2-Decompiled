#pragma once

#include "physics/runtime/native_tu15_frame_vehicle_effect_ratio.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_vehicle_effect_ratio {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame vehicle effect ratio: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_VEHICLE_EFFECT_RATIO",
                "HALO2_REFERENCE_VEHICLE_EFFECT_RATIO",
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
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 4u || (top & 3u) || top - 4u < owner_.low || top > owner_.high ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word tbl{}, arr{}, obj{}, f334_w{};
        const Word slot_off = (req.gp[0] & 0xffffu) * 12u + 8u;
        if (!owner_.bank.try_write_extent(top - 4u, 4u) ||
            !owner_.unwatched(owner_.receipts, top - 4u, 4u) ||
            !read_u32(0x4ecbd0u, tbl) || tbl > 0xffffffffu - 0x47u ||
            !read_u32(tbl + 0x44u, arr) ||
            std::uint64_t(arr) + slot_off + 4ull > 0x100000000ull ||
            !read_u32(arr + slot_off, obj) || obj > 0xffffffffu - 0x33bu ||
            !read_u32(obj + 0x334u, f334_w)) {
            if (stats) ++stats->policy;
            return false;
        }
        const float f334 = std::bit_cast<float>(f334_w);
        if (f334 > 0.0f) {
            Word tag_h{}, tags{}, tag{}, f338_w{}, tmp{};
            if (!read_u32(obj, tag_h) || !read_u32(0x4f0414u, tags) ||
                !read_u32(obj + 0x338u, f338_w)) {
                if (stats) ++stats->policy;
                return false;
            }
            const Word tag_off = (tag_h & 0xffffu) * 16u + 8u;
            if (std::uint64_t(tags) + tag_off + 4ull > 0x100000000ull ||
                !read_u32(tags + tag_off, tag) || tag > 0xffffffffu - 0x1dfu) {
                if (stats) ++stats->policy;
                return false;
            }
            const float f338 = std::bit_cast<float>(f338_w);
            if (f338 == 0.0f) {
                if (!read_u32(tag + 0x1d4u, tmp) || !read_u32(0x46a0d0u, tmp)) {
                    if (stats) ++stats->policy;
                    return false;
                }
            } else if (f334 > f338) {
                if (!read_u32(tag + 0x1dcu, tmp)) {
                    if (stats) ++stats->policy;
                    return false;
                }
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
        s.set(1, r(s.memory, 0x4ecbd0u, 4), 4, 0);
        s.set(2, r(s.memory, 0x44u + s.gp[1], 4), 4, 0);
        s.xmm[0] = _mm_xor_ps(s.xmm[0], s.xmm[0]);
        s.set(0, s.flags.logic(s.reg(0, 4, 0) & 0xffffu, 4), 4, 0);
        s.set(0, s.gp[0] + s.gp[0] * 2u, 4, 0);
        s.set(1, r(s.memory, 0x8u + s.gp[2] + s.gp[0] * 4u, 4), 4, 0);
        s.xmm[1] = _mm_set_ss(f(r(s.memory, 0x334u + s.gp[1], 4)));
        s.flags.scalar_compare(s.xmm[1], s.xmm[0], false);
        Word exit_pc = 0xd2759u;
        if (!s.flags.cf && !s.flags.zf) {
            s.set(0, r(s.memory, s.gp[1], 4), 4, 0);
            s.set(2, r(s.memory, 0x4f0414u, 4), 4, 0);
            s.xmm[1] = _mm_set_ss(f(r(s.memory, 0x338u + s.gp[1], 4)));
            s.set(0, s.flags.logic(s.reg(0, 4, 0) & 0xffffu, 4), 4, 0);
            s.set(0, s.flags.shift(s.reg(0, 4, 0), 4u, 4), 4, 0);
            s.set(2, r(s.memory, 0x8u + s.gp[0] + s.gp[2], 4), 4, 0);
            s.flags.scalar_compare(s.xmm[1], s.xmm[0], true);
            s.set(0, s.flags.bits() | 2u, 1, 8);
            s.flags.logic(s.reg(0, 1, 8) & 0x44u, 1);
            if (!s.flags.pf) {
                s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x1d4u + s.gp[2], 4)));
                s.flags.scalar_compare(s.xmm[0], _mm_set_ss(f(r(s.memory, 0x334u + s.gp[1], 4))), false);
                if (!s.flags.cf && !s.flags.zf) {
                    s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x334u + s.gp[1], 4)));
                    s.xmm[0] = _mm_div_ss(s.xmm[0], _mm_set_ss(f(r(s.memory, 0x1d4u + s.gp[2], 4))));
                    exit_pc = 0xd272bu;
                } else {
                    s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x46a0d0u, 4)));
                    exit_pc = 0xd2734u;
                }
            } else {
                s.xmm[1] = _mm_set_ss(f(r(s.memory, 0x334u + s.gp[1], 4)));
                s.flags.scalar_compare(s.xmm[1], _mm_set_ss(f(r(s.memory, 0x338u + s.gp[1], 4))), false);
                if (!s.flags.cf && !s.flags.zf) {
                    s.xmm[0] = s.xmm[1];
                    s.xmm[0] = _mm_sub_ss(s.xmm[0], _mm_set_ss(f(r(s.memory, 0x338u + s.gp[1], 4))));
                    s.xmm[0] = _mm_div_ss(s.xmm[0], _mm_set_ss(f(r(s.memory, 0x1dcu + s.gp[2], 4))));
                }
            }
        }
        s.pop();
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
} // namespace halo2::native_frame_vehicle_effect_ratio
