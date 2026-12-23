#pragma once

#include "physics/runtime/native_tu15_frame_havok_transform_mul.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_havok_transform_mul {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame havok transform mul: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_HAVOK_TRANSFORM_MUL", "HALO2_REFERENCE_HAVOK_TRANSFORM_MUL",
                "HALO2_REFERENCE_UPDATE_COMMON", "HALO2_VERIFY_UPDATE_COMMON",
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
    bool invoke(State &s, Request r) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = r.gp[4];
        const Word dst = r.gp[1];
        if (!native_motion_transfer::admit(world_, owner_, live_, s, r.cursor) ||
            std::endian::native != std::endian::little ||
            top < 48u || (top & 3u) || top > owner_.high - 8u ||
            dst > 0xffffffffu - 0x3fu ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        const Word esp_after_ebp = top - 8u;
        const Word esp_aligned = (esp_after_ebp & 0xfffffff0u) - 8u;
        if (esp_aligned < 8u || esp_aligned - 8u < owner_.low) {
            if (stats) ++stats->policy;
            return false;
        }
        const Word stack_lo = esp_aligned - 8u;
        const Word stack_bytes = top - stack_lo;
        const auto read4 = [&](Word addr, Word &out) -> bool {
            if (addr > 0xfffffffcu) return false;
            if (const auto *p = owner_.bank.direct_page(addr, 4u)) {
                std::memcpy(&out, p->bytes + (addr & 4095u), 4u);
                return true;
            }
            const auto view = owner_.bank.try_read_view(addr, 4u);
            if (!view || view->size() != 4u) return false;
            std::memcpy(&out, view->data(), 4u);
            return true;
        };
        Word lhs = 0u, rhs = 0u;
        if (!owner_.bank.try_write_extent(stack_lo, stack_bytes) ||
            !read4(top, lhs) || !read4(top + 4u, rhs) ||
            lhs > 0xffffffffu - 0x3fu || rhs > 0xffffffffu - 0x3fu ||
            !owner_.bank.try_read_view(lhs, 64u) ||
            !owner_.bank.try_read_view(rhs, 64u) ||
            !owner_.bank.try_write_extent(dst, 64u)) {
            if (stats) ++stats->policy;
            return false;
        }
        // Reject stack-frame aliasing with destination matrix so saved registers stay intact.
        if (dst < top + 8u && stack_lo < dst + 64u) {
            if (stats) ++stats->policy;
            return false;
        }
        s.gp = r.gp;
        s.flags.cf = r.flags.cf;
        s.flags.pf = r.flags.pf;
        s.flags.af = r.flags.af;
        s.flags.zf = r.flags.zf;
        s.flags.sf = r.flags.sf;
        s.flags.of = r.flags.of;
        owner_.cursor = r.site;
        s.push(r.site, r.resume);
        s.push(0x2e44d0u, s.gp[5]);
        s.gp[5] = s.gp[4];
        s.gp[4] = s.flags.logic(s.gp[4] & 0xfffffff0u, 4);
        s.gp[4] = s.flags.minus(s.gp[4], 8u, 4);
        s.gp[0] = physics_step_detail::r(s.memory, s.gp[5] + 0xcu, 4);
        s.gp[2] = physics_step_detail::r(s.memory, s.gp[5] + 0x8u, 4);
        s.push(0x2e44dfu, s.gp[6]);
        s.gp[6] = s.gp[1];
        s.push(0x2e44e2u, s.gp[7]);
        s.gp[6] = s.flags.minus(s.gp[6], s.gp[0], 4);
        s.gp[7] = 4u;
        do {
            s.xmm[0] = physics_step_detail::v(s.memory, s.gp[0]);
            s.xmm[2] = physics_step_detail::v(s.memory, s.gp[2] + 0x20u);
            s.xmm[3] = physics_step_detail::v(s.memory, s.gp[2] + 0x10u);
            s.xmm[1] = _mm_shuffle_ps(s.xmm[0], s.xmm[0], 170);
            s.xmm[2] = _mm_mul_ps(s.xmm[2], s.xmm[1]);
            s.xmm[1] = _mm_shuffle_ps(s.xmm[0], s.xmm[0], 85);
            s.xmm[3] = _mm_mul_ps(s.xmm[3], s.xmm[1]);
            s.xmm[1] = _mm_shuffle_ps(s.xmm[0], s.xmm[0], 0);
            s.xmm[0] = physics_step_detail::v(s.memory, s.gp[2]);
            s.xmm[0] = _mm_mul_ps(s.xmm[0], s.xmm[1]);
            s.xmm[0] = _mm_add_ps(s.xmm[0], s.xmm[3]);
            s.xmm[0] = _mm_add_ps(s.xmm[0], s.xmm[2]);
            physics_step_detail::vw(s.memory, s.observe, 0x2e4522u, s.gp[6] + s.gp[0], s.xmm[0]);
            s.gp[0] = s.flags.plus(s.gp[0], 0x10u, 4);
            s.gp[7] = s.flags.increment(s.gp[7], 4, true);
        } while (!s.flags.zf);
        s.xmm[0] = physics_step_detail::v(s.memory, s.gp[2] + 0x30u);
        s.xmm[1] = physics_step_detail::v(s.memory, s.gp[1] + 0x30u);
        s.gp[7] = s.pop();
        s.xmm[1] = _mm_add_ps(s.xmm[1], s.xmm[0]);
        physics_step_detail::vw(s.memory, s.observe, 0x2e4538u, s.gp[1] + 0x30u, s.xmm[1]);
        s.gp[6] = s.pop();
        s.gp[4] = s.gp[5];
        s.gp[5] = s.pop();
        s.pop();
        s.gp[4] += 8u;
        owner_.cursor = 0x2e4540u;
        s.fp.status = s.fp.word();
        if (stats) ++stats->direct;
        return true;
#else
        return false;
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
} // namespace halo2::native_frame_havok_transform_mul
