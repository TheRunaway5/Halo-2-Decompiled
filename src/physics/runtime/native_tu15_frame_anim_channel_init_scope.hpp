#pragma once

#include "physics/runtime/native_tu15_frame_anim_channel_init.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_anim_channel_init {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame anim channel init: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_ANIM_CHANNEL_INIT",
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
        const Word dst = req.gp[0];
        const Word graph = req.gp[1];
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 12u || (top & 3u) || top - 12u < owner_.low || top > owner_.high - 20u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word arg0{};
        if (!owner_.bank.try_write_extent(top - 12u, 12u) ||
            !owner_.unwatched(owner_.receipts, top - 12u, 12u) ||
            !owner_.bank.try_read_view(top, 20u).has_value() ||
            !read_u32(top, arg0)) {
            if (stats) ++stats->policy;
            return false;
        }
        const bool valid = (graph != 0xffffffffu) && (((arg0 >> 16u) & 0xffffu) != 0xffffu);
        if (valid) {
            if (dst > 0xffffffffu - 0x1fu ||
                !owner_.bank.try_write_extent(dst, 0x20u) ||
                !owner_.unwatched(owner_.receipts, dst, 0x20u) ||
                !owner_.bank.try_read_view(0x46a0d0u, 4u).has_value()) {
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
        s.push(0x1ce720u, s.gp[6]);
        s.gp[6] = graph;
        s.gp[1] = s.flags.logic(s.gp[1] | 0xffffffffu, 4);
        s.flags.minus(s.gp[6], s.gp[1], 4);
        Word exit_pc = 0x1ce7a3u;
        if (!s.flags.zf) {
            s.push(0x1ce72au, s.gp[7]);
            s.gp[7] = r(s.memory, 0xcu + s.gp[4], 4);
            s.gp[7] = s.flags.right(s.gp[7], 0x10u, 4, false);
            s.flags.minus(s.reg(7, 2, 0), s.reg(1, 2, 0), 2);
            s.gp[7] = s.pop();
            if (!s.flags.zf) {
                w(s.memory, s.observe, 0x1ce738u, 4u + dst, 2, s.reg(1, 2, 0));
                w(s.memory, s.observe, 0x1ce73cu, 6u + dst, 2, s.reg(1, 2, 0));
                s.xmm[0] = _mm_xor_ps(s.xmm[0], s.xmm[0]);
                s.gp[1] = s.flags.logic(0u, 4);
                w(s.memory, s.observe, 0x1ce745u, 0x10u + dst, 1, s.reg(1, 1, 0));
                w(s.memory, s.observe, 0x1ce748u, 0x11u + dst, 1, s.reg(1, 1, 0));
                w(s.memory, s.observe, 0x1ce74bu, 0x14u + dst, 2, s.reg(1, 2, 0));
                w(s.memory, s.observe, 0x1ce74fu, 0x16u + dst, 2, s.reg(1, 2, 0));
                s.gp[1] = r(s.memory, 0xcu + s.gp[4], 4);
                w(s.memory, s.observe, 0x1ce757u, 8u + dst, 4, s.gp[1]);
                s.set(1, r(s.memory, 0x10u + s.gp[4], 1), 1, 0);
                w(s.memory, s.observe, 0x1ce75eu, 0xcu + dst, 1, s.reg(1, 1, 0));
                s.set(1, r(s.memory, 0x14u + s.gp[4], 1), 1, 0);
                w(s.memory, s.observe, 0x1ce765u, 0x12u + dst, 2, s.reg(2, 2, 0));
                w(s.memory, s.observe, 0x1ce769u, 0xdu + dst, 1, s.reg(1, 1, 0));
                s.set(1, static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int8_t>(r(s.memory, 0x18u + s.gp[4], 1)))), 2, 0);
                w(s.memory, s.observe, 0x1ce772u, dst, 4, s.gp[6]);
                s.gp[6] = r(s.memory, 8u + s.gp[4], 4);
                s.gp[2] = s.flags.right(s.gp[2], 0xeu, 4, false);
                w(s.memory, s.observe, 0x1ce77bu, 0x1cu + dst, 4, u(_mm_cvtss_f32(s.xmm[0])));
                s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x46a0d0u, 4)));
                s.set(2, s.flags.logic(s.reg(2, 1, 0) & 2u, 1), 1, 0);
                w(s.memory, s.observe, 0x1ce78bu, 4u + dst, 4, s.gp[6]);
                w(s.memory, s.observe, 0x1ce78eu, 0x18u + dst, 4, u(_mm_cvtss_f32(s.xmm[0])));
                w(s.memory, s.observe, 0x1ce793u, 0xeu + dst, 2, s.reg(1, 2, 0));
                w(s.memory, s.observe, 0x1ce797u, 0x10u + dst, 1, s.reg(2, 1, 0));
                s.set(0, 1u, 1, 0);
                exit_pc = 0x1ce79du;
            } else {
                s.set(0, s.flags.logic(0u, 1), 1, 0);
            }
        } else {
            s.set(0, s.flags.logic(0u, 1), 1, 0);
        }
        s.gp[6] = s.pop();
        s.pop();
        s.gp[4] += 20u;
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
} // namespace halo2::native_frame_anim_channel_init
