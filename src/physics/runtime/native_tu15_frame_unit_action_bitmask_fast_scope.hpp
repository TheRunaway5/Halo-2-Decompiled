#pragma once

#include "physics/runtime/native_tu15_frame_unit_action_bitmask_fast.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_unit_action_bitmask_fast {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, busy{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame unit action bitmask fast: calls=%llu direct=%llu busy=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_UNIT_ACTION_BITMASK_FAST",
                "HALO2_REFERENCE_UNIT_ACTION_BITMASK_FAST",
                "HALO2_REFERENCE_WORLD_LEAVES", "HALO2_VERIFY_WORLD_LEAVES",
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
    bool try_u16(Word addr, std::uint16_t &out) const {
        if (addr > 0xffffffffu - 1u) return false;
        const auto v = owner_.bank.try_read_view(addr, 2u);
        if (!v) return false;
        std::memcpy(&out, v->data(), 2u);
        return true;
    }
    static bool overlaps(Word a, Word asz, Word b, Word bsz) {
        return a < b + bsz && b < a + asz;
    }
    bool invoke(State &s, Request req) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const Word top = req.gp[4];
        if (!native_motion_transfer::admit_depths(world_, owner_, live_, s, req.cursor) ||
            std::endian::native != std::endian::little ||
            top < 24u || (top & 3u) || top - 24u < owner_.low || top > owner_.high - 4u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word arg0{}, pool{}, headers{}, obj_ptr{}, flags0{}, flags1{};
        std::uint16_t off16{};
        if (!owner_.bank.try_write_extent(top - 24u, 24u) ||
            !owner_.unwatched(owner_.receipts, top - 24u, 24u) ||
            !try_u32(top, arg0) ||
            !try_u32(0x4ecbd0u, pool) ||
            !try_u32(pool + 0x44u, headers)) {
            if (stats) ++stats->policy;
            return false;
        }
        const Word idx = arg0 & 0xffffu;
        if (!try_u32(headers + idx * 12u + 8u, obj_ptr) ||
            !try_u16(obj_ptr + 0x346u, off16)) {
            if (stats) ++stats->policy;
            return false;
        }
        const Word block = obj_ptr + static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(off16)));
        if (overlaps(block + 4u, 8u, top - 24u, 24u) ||
            !try_u32(block + 4u, flags0) ||
            !try_u32(block + 8u, flags1)) {
            if (stats) ++stats->policy;
            return false;
        }
        bool any_set_null_cb = false;
        const Word mask0 = flags0;
        const Word mask1 = flags1 & 0x0fffffffu; // bits 32..59 (0..0x3b)
        if ((mask0 | mask1) != 0u) {
            for (Word bit = 0u; bit < 0x3cu; ++bit) {
                const Word w = (bit < 32u) ? mask0 : mask1;
                if ((w & (1u << (bit & 31u))) == 0u) continue;
                Word desc{}, cb{};
                if (!try_u32(0x473d28u + bit * 4u, desc) ||
                    overlaps(desc + 4u, 4u, top - 24u, 24u) ||
                    !try_u32(desc + 4u, cb)) {
                    if (stats) ++stats->policy;
                    return false;
                }
                if (cb != 0u) {
                    if (stats) ++stats->busy;
                    return false;
                }
                any_set_null_cb = true;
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
        s.push(0xe8d80u, s.gp[1]);
        s.push(0xe8d93u, s.gp[3]);
        s.push(0xe8da2u, s.gp[5]);
        s.push(0xe8da3u, s.gp[6]);
        s.push(0xe8da6u, s.gp[7]);
        physics_step_detail::w(s.memory, s.observe, 0xe8da7u, s.gp[4] + 0x13u, 1u, 0u);
        s.flags.minus(0x3cu, 0x3cu, 4);
        s.gp[0] = any_set_null_cb ? 0u : (obj_ptr & 0xffffff00u);
        s.gp[2] = headers;
        s.gp[7] = s.pop();
        s.gp[6] = s.pop();
        s.gp[5] = s.pop();
        s.gp[3] = s.pop();
        s.gp[1] = s.pop();
        s.pop();
        s.gp[4] += 4u;
        owner_.cursor = 0xe8e06u;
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
} // namespace halo2::native_frame_unit_action_bitmask_fast
