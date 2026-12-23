#pragma once

#include "physics/runtime/native_tu15_frame_pack_rgb888.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_contact_runtime_internal.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_pack_rgb888 {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame pack rgb888: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_PACK_RGB888",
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
        if (!native_motion_transfer::admit_depths_upto<World, 4>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 12u || (top & 3u) || top - 12u < owner_.low || top > owner_.high - 4u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word src{};
        if (!owner_.bank.try_write_extent(top - 12u, 12u) ||
            !owner_.unwatched(owner_.receipts, top - 12u, 12u) ||
            !read_u32(top, src) || src > 0xffffffffu - 0xbu ||
            !owner_.bank.try_read_view(src, 0xcu).has_value() ||
            !owner_.bank.try_read_view(0x46a148u, 4u).has_value()) {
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
        s.gp[4] = s.flags.minus(s.gp[4], 8u, 4);
        s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x46a148u, 4)));
        w(s.memory, s.observe, 0x1349ebu, s.gp[4] + 4u, 4, u(_mm_cvtss_f32(s.xmm[0])));
        w(s.memory, s.observe, 0x1349f1u, s.gp[4], 4, 0u);
        s.gp[2] = src;
        s.fp.push(ext(f(r(s.memory, src, 4))));
        s.fp.status &= ~0x200u;
        s.fp.push(ext(f(r(s.memory, src + 4u, 4))));
        s.fp.status &= ~0x200u;
        s.fp.push(ext(f(r(s.memory, src + 8u, 4))));
        s.fp.status &= ~0x200u;
        s.fp.push(ext(f(r(s.memory, s.gp[4] + 4u, 4))));
        s.fp.status &= ~0x200u;
        s.fp.st(3) = mul(s.fp.st(3), s.fp.st(0));
        s.fp.st(2) = mul(s.fp.st(2), s.fp.st(0));
        s.fp.st(1) = mul(s.fp.st(1), s.fp.st(0));
        s.fp.pop();
        auto spill_byte = [&](Word pc_sp, Word pc_and) -> Word {
            w(s.memory, s.observe, pc_sp, s.gp[4], 4,
              physics_contact_runtime_detail::integer_spill(s.fp.st(0), s.fp.status));
            s.fp.pop();
            Word v = s.flags.logic(r(s.memory, s.gp[4], 4) & 0xffu, 4);
            w(s.memory, s.observe, pc_and, s.gp[4], 4, v);
            return v;
        };
        s.gp[2] = spill_byte(0x134a0eu, 0x134a11u);
        Word g = spill_byte(0x134a1bu, 0x134a1eu);
        g = s.flags.shift(g, 8u, 4);
        w(s.memory, s.observe, 0x134a25u, s.gp[4], 4, g);
        s.gp[2] = s.flags.logic(s.gp[2] | g, 4);
        Word rr = spill_byte(0x134a2cu, 0x134a2fu);
        rr = s.flags.shift(rr, 0x10u, 4);
        w(s.memory, s.observe, 0x134a36u, s.gp[4], 4, rr);
        s.gp[2] = s.flags.logic(s.gp[2] | rr, 4);
        w(s.memory, s.observe, 0x134a3du, s.gp[4], 4, s.gp[2]);
        s.gp[0] = r(s.memory, s.gp[4], 4);
        s.gp[4] = s.flags.plus(s.gp[4], 8u, 4);
        s.pop();
        owner_.cursor = 0x134a46u;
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
} // namespace halo2::native_frame_pack_rgb888
