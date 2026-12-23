#pragma once

#include "physics/runtime/native_tu15_frame_vehicle_ground_effect_fast.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <immintrin.h>

namespace halo2::native_frame_vehicle_ground_effect_fast {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, busy{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame vehicle ground effect fast: calls=%llu direct=%llu busy=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_VEHICLE_GROUND_EFFECT_FAST",
                "HALO2_REFERENCE_VEHICLE_GROUND_EFFECT_FAST",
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
        if (!native_motion_transfer::admit_depths(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 0x900u || (top & 3u) || top - 0x900u < owner_.low || top > owner_.high - 4u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        const Word ebp = top - 8u;
        const Word aligned_sp = (ebp & 0xfffffff8u) - 0x8ccu;
        const Word low_sp = aligned_sp - 12u;
        std::uint8_t enabled{};
        if (!owner_.bank.try_write_extent(top - 8u, 8u) ||
            !owner_.unwatched(owner_.receipts, top - 8u, 8u) ||
            !owner_.bank.try_write_extent(low_sp, 0x48u) ||
            !owner_.unwatched(owner_.receipts, low_sp, 0x48u) ||
            !try_u8(0x51daeeu, enabled)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word arg0{}, pool{}, headers{}, tags{}, obj_ptr{}, tag_datum{}, tag_def{}, effect_tag{};
        Word speed_bits{}, eps_bits{};
        int path = 0; // 0: disabled, 1: no effect_tag, 2: speed <= eps
        if (enabled != 0u) {
            if (!try_u32(top, arg0) ||
                !try_u32(0x4ecbd0u, pool) ||
                !try_u32(pool + 0x44u, headers) ||
                !try_u32(0x4f0414u, tags) ||
                !try_u32(headers + (arg0 & 0xffffu) * 12u + 8u, obj_ptr) ||
                !try_u32(obj_ptr, tag_datum) ||
                !try_u32(tags + ((tag_datum & 0xffffu) << 4u) + 8u, tag_def) ||
                !try_u32(tag_def + 0x2a0u, effect_tag)) {
                if (stats) ++stats->policy;
                return false;
            }
            if (effect_tag == 0xffffffffu) {
                path = 1;
            } else {
                if (!try_u32(obj_ptr + 0x25cu, speed_bits) ||
                    !try_u32(0x46a0e8u, eps_bits)) {
                    if (stats) ++stats->policy;
                    return false;
                }
                const float spd = std::bit_cast<float>(speed_bits);
                const float eps = std::bit_cast<float>(eps_bits);
                // ucomiss spd, eps; jbe Lf8bc0  (cf || zf -> !(spd > eps))
                if (spd > eps) {
                    if (stats) ++stats->busy;
                    return false;
                }
                path = 2;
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
        s.push(0xf8850u, s.gp[5]);
        s.gp[5] = s.gp[4];
        s.gp[4] = s.flags.minus(s.flags.logic(s.gp[4] & 0xfffffff8u, 4), 0x8ccu, 4);
        s.push(0xf8863u, s.gp[3]);
        s.push(0xf8864u, s.gp[6]);
        s.push(0xf8865u, s.gp[7]);
        if (path == 0) {
            s.gp[0] = (s.gp[0] & 0xffffff00u) | 0u;
            s.flags.logic(0u, 1);
        } else {
            physics_step_detail::w(s.memory, s.observe, 0xf88a6u, s.gp[4] + 0x34u, 4u, obj_ptr);
            physics_step_detail::w(s.memory, s.observe, 0xf88aau, s.gp[4] + 0x30u, 4u, tag_def);
            s.gp[0] = obj_ptr;
            s.gp[1] = tag_def;
            s.gp[2] = arg0;
            if (path == 1) {
                s.flags.minus(effect_tag, 0xffffffffu, 4);
            } else {
                s.xmm[0] = _mm_set_ss(std::bit_cast<float>(speed_bits));
                s.flags.scalar_compare(s.xmm[0], _mm_set_ss(std::bit_cast<float>(eps_bits)), false);
            }
        }
        s.gp[7] = s.pop();
        s.gp[6] = s.pop();
        s.gp[3] = s.pop();
        s.gp[4] = s.gp[5];
        s.gp[5] = s.pop();
        s.pop();
        s.gp[4] += 4u;
        owner_.cursor = 0xf8bc6u;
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
} // namespace halo2::native_frame_vehicle_ground_effect_fast
