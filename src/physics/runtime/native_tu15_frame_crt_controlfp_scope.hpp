#pragma once

#include "physics/runtime/native_tu15_frame_crt_controlfp.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>

namespace halo2::native_frame_crt_controlfp {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame crt controlfp: calls=%llu direct=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_CRT_CONTROLFP",
                "HALO2_REFERENCE_WORLD_FLOAT_CONTROLS",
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
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        if (!native_motion_transfer::admit_depths_upto<World, 7>(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 48u || (top & 3u) || top - 48u < owner_.low || top > owner_.high - 8u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (!owner_.bank.try_write_extent(top - 48u, 56u) ||
            !owner_.unwatched(owner_.receipts, top - 48u, 56u)) {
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
        s.push(0x32b3d6u, s.gp[5]);
        s.gp[5] = s.gp[4];
        s.push(0x32b3d9u, s.gp[1]);
        s.push(0x32b3dau, s.gp[3]);
        std::uint16_t cw{};
        asm volatile("fwait\n\tfnstcw %0" : "=m"(cw) :: "memory");
        w(s.memory, s.observe, 0x32b3dcu, s.gp[5] - 4u, 2, cw);
        s.gp[3] = r(s.memory, s.gp[5] - 4u, 4);
        s.push(0x32b3e2u, 0x32b3e7u);
        // decode_control (0x32b26c)
        {
            s.gp[0] = s.flags.logic(0u, 4);
            struct Map { Word mask, result; };
            static constexpr Map kDec[6] = {{1u, 0x10u}, {4u, 8u}, {8u, 4u}, {0x10u, 2u}, {0x20u, 1u}, {2u, 0x80000u}};
            for (const auto &m : kDec) {
                s.flags.logic(s.gp[3] & m.mask, 1);
                if (s.flags.zf) continue;
                if (m.result == 0x10u) {
                    s.push(0x32b273u, 0x10u);
                    s.gp[0] = s.pop();
                } else {
                    s.gp[0] = s.flags.logic(s.gp[0] | m.result, 4);
                }
            }
            s.push(0x32b2a0u, s.gp[5]);
            s.gp[2] = s.gp[3] & 0xffffu;
            s.push(0x32b2a4u, s.gp[6]);
            s.gp[1] = s.gp[2];
            s.gp[6] = 0xc00u;
            s.gp[1] = s.flags.logic(s.gp[1] & s.gp[6], 4);
            s.push(0x32b2aeu, s.gp[7]);
            s.gp[7] = 0x300u;
            s.gp[5] = 0x200u;
            if (s.gp[1]) s.gp[0] = s.flags.logic(s.gp[0] | (s.gp[1] >> 2u), 4);
            s.gp[2] = s.flags.logic(s.gp[2] & s.gp[7], 4);
            if (s.gp[2] == 0u || s.gp[2] == s.gp[5])
                s.gp[0] = s.flags.logic(s.gp[0] | (s.gp[2] ? 0x10000u : 0x20000u), 4);
            s.flags.logic((s.gp[3] >> 8u) & 0x10u, 1);
            s.gp[7] = s.pop();
            s.gp[6] = s.pop();
            s.gp[5] = s.pop();
            if (!s.flags.zf) s.gp[0] = s.flags.logic(s.gp[0] | 0x40000u, 4);
            s.pop();
        }
        s.gp[3] = s.gp[0];
        s.gp[0] = ~r(s.memory, s.gp[5] + 0xcu, 4);
        s.gp[3] = s.flags.logic(s.gp[3] & s.gp[0], 4);
        s.gp[0] = s.flags.logic(r(s.memory, s.gp[5] + 8u, 4) & r(s.memory, s.gp[5] + 0xcu, 4), 4);
        s.gp[3] = s.flags.logic(s.gp[3] | s.gp[0], 4);
        s.push(0x32b3f8u, 0x32b3fdu);
        // encode_control (0x32b2fe)
        {
            s.gp[0] = s.flags.logic(0u, 4);
            struct Map { Word mask, result; };
            static constexpr Map kEnc[6] = {{0x10u, 1u}, {8u, 4u}, {4u, 8u}, {2u, 0x10u}, {1u, 0x20u}, {0x80000u, 2u}};
            for (const auto &m : kEnc) {
                s.flags.logic(s.gp[3] & m.mask, m.mask > 0xffu ? 4u : 1u);
                if (!s.flags.zf) {
                    s.gp[0] = (m.result == 1u) ? s.flags.increment(s.gp[0], 4, false)
                                               : s.flags.logic(s.gp[0] | m.result, 4);
                }
            }
            s.gp[2] = 0x300u;
            s.gp[1] = s.flags.logic(s.gp[3] & s.gp[2], 4);
            s.push(0x32b33au, s.gp[6]);
            s.gp[6] = 0x200u;
            if (s.gp[1]) s.gp[0] = s.flags.logic(s.gp[0] | (s.gp[1] << 2u), 4);
            s.gp[1] = s.flags.logic(s.gp[3] & 0x30000u, 4);
            if (s.gp[1] == 0u || s.gp[1] == 0x10000u)
                s.gp[0] = s.flags.logic(s.gp[0] | (s.gp[1] ? s.gp[6] : s.gp[2]), 4);
            s.flags.logic(s.gp[3] & 0x40000u, 4);
            s.gp[6] = s.pop();
            if (!s.flags.zf) s.gp[0] = s.flags.logic(s.gp[0] | 0x1000u, 4);
            s.pop();
        }
        w(s.memory, s.observe, 0x32b3fdu, s.gp[5] + 0xcu, 4, s.gp[0]);
        cw = static_cast<std::uint16_t>(r(s.memory, s.gp[5] + 0xcu, 2));
        asm volatile("fldcw %0" :: "m"(cw) : "memory");
        s.gp[0] = s.gp[3];
        s.gp[3] = s.pop();
        s.gp[4] = s.gp[5];
        s.gp[5] = s.pop();
        s.pop();
        owner_.cursor = 0x32b407u;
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
} // namespace halo2::native_frame_crt_controlfp
