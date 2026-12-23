#pragma once

#include "physics/runtime/native_tu15_frame_camera_sample_push.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_camera_sample_push {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame camera sample push: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_CAMERA_SAMPLE_PUSH",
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
        const Word buf = req.gp[2];
        const Word src = req.gp[6];
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 4u || (top & 3u) || top - 4u < owner_.low || top > owner_.high ||
            buf > 0xffffffffu - 3u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word count{};
        const Word col_off = (idx * 3u) * 4u;
        if (!owner_.bank.try_write_extent(top - 4u, 4u) ||
            !owner_.unwatched(owner_.receipts, top - 4u, 4u) ||
            !read_u32(buf, count) ||
            !owner_.bank.try_read_view(0x50ed30u, 8u).has_value() ||
            !owner_.bank.try_read_view(0x50ed38u + col_off, 12u).has_value()) {
            if (stats) ++stats->policy;
            return false;
        }
        if (static_cast<std::int32_t>(count) < 0x80) {
            const Word slot = buf + 4u + (count << 5u);
            if (src > 0xffffffffu - 0xbu || slot > 0xffffffffu - 0x1fu ||
                !owner_.bank.try_read_view(src, 0xcu).has_value() ||
                !owner_.bank.try_write_extent(buf, 4u) ||
                !owner_.unwatched(owner_.receipts, buf, 4u) ||
                !owner_.bank.try_write_extent(slot, 0x20u) ||
                !owner_.unwatched(owner_.receipts, slot, 0x20u)) {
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
        s.gp[1] = count;
        s.flags.minus(s.gp[1], 0x80u, 4);
        s.xmm[1] = _mm_set_ss(f(r(s.memory, 0x50ed34u, 4)));
        s.xmm[2] = _mm_set_ss(f(r(s.memory, 0x50ed30u, 4)));
        s.gp[0] = idx + idx * 2u;
        s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x50ed40u + s.gp[0] * 4u, 4)));
        s.xmm[3] = _mm_set_ss(f(r(s.memory, 0x50ed3cu + s.gp[0] * 4u, 4)));
        s.xmm[4] = _mm_set_ss(f(r(s.memory, 0x50ed38u + s.gp[0] * 4u, 4)));
        s.gp[0] = 0x50ed38u + s.gp[0] * 4u;
        if (s.flags.sf != s.flags.of) {
            s.gp[0] = s.flags.shift(s.gp[1], 5u, 4);
            s.gp[0] = 4u + s.gp[0] + buf;
            s.gp[1] = s.flags.increment(s.gp[1], 4, false);
            w(s.memory, s.observe, 0x244d49u, buf, 4, s.gp[1]);
            s.gp[1] = s.gp[0];
            s.gp[2] = r(s.memory, src, 4);
            w(s.memory, s.observe, 0x244d4fu, s.gp[1], 4, s.gp[2]);
            s.gp[2] = r(s.memory, 4u + src, 4);
            w(s.memory, s.observe, 0x244d54u, 4u + s.gp[1], 4, s.gp[2]);
            s.gp[2] = r(s.memory, 8u + src, 4);
            w(s.memory, s.observe, 0x244d5au, 8u + s.gp[1], 4, s.gp[2]);
            w(s.memory, s.observe, 0x244d5du, 0xcu + s.gp[0], 4, u(_mm_cvtss_f32(s.xmm[4])));
            w(s.memory, s.observe, 0x244d62u, 0x10u + s.gp[0], 4, u(_mm_cvtss_f32(s.xmm[3])));
            w(s.memory, s.observe, 0x244d67u, 0x14u + s.gp[0], 4, u(_mm_cvtss_f32(s.xmm[2])));
            w(s.memory, s.observe, 0x244d6cu, 0x18u + s.gp[0], 4, u(_mm_cvtss_f32(s.xmm[1])));
            w(s.memory, s.observe, 0x244d71u, 0x1cu + s.gp[0], 4, u(_mm_cvtss_f32(s.xmm[0])));
        }
        s.pop();
        owner_.cursor = 0x244d76u;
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
} // namespace halo2::native_frame_camera_sample_push
