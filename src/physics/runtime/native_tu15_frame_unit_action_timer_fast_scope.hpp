#pragma once

#include "physics/runtime/native_tu15_frame_unit_action_timer_fast.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_unit_action_timer_fast {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, busy{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame unit action timer fast: calls=%llu direct=%llu busy=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_UNIT_ACTION_TIMER_FAST", "HALO2_REFERENCE_UNIT_ACTION_TIMER_FAST",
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
    bool try_u8(Word addr, std::uint8_t &out) const {
        const auto v = owner_.bank.try_read_view(addr, 1u);
        if (!v) return false;
        out = std::to_integer<std::uint8_t>((*v)[0]);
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
            top < 16u || (top & 3u) || top - 16u < owner_.low || top > owner_.high - 8u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word pool{}, headers{}, handle{}, obj_ptr{};
        std::uint16_t off16{};
        std::uint8_t counter{}, state_u8{}, limit_u8{};
        if (!owner_.bank.try_write_extent(top - 16u, 16u) ||
            !owner_.unwatched(owner_.receipts, top - 16u, 16u) ||
            !try_u32(0x4ecbd0u, pool) ||
            !try_u32(pool + 0x44u, headers) ||
            !try_u32(top, handle) ||
            !try_u32(headers + (handle & 0xffffu) * 12u + 8u, obj_ptr) ||
            !try_u16(obj_ptr + 0x346u, off16)) {
            if (stats) ++stats->policy;
            return false;
        }
        const Word sext_off = static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(off16)));
        const Word block = sext_off + obj_ptr;
        if (overlaps(block + 0xcu, 4u, top - 16u, 16u) ||
            !owner_.bank.try_write_extent(block + 0xeu, 1u) ||
            !owner_.unwatched(owner_.receipts, block + 0xeu, 1u) ||
            !try_u8(block + 0xcu, state_u8) ||
            !try_u8(block + 0xeu, counter) ||
            !try_u8(block + 0xfu, limit_u8)) {
            if (stats) ++stats->policy;
            return false;
        }
        const std::uint8_t next_counter = static_cast<std::uint8_t>(counter + 1u);
        const std::int32_t st = static_cast<std::int32_t>(static_cast<std::int8_t>(state_u8));
        if (st == 3) {
            if (stats) ++stats->busy;
            return false;
        }
        if (st == 1 && static_cast<std::int8_t>(next_counter) >= 2) {
            if (stats) ++stats->busy;
            return false;
        }
        if (st == 2 && static_cast<std::int8_t>(next_counter) >= static_cast<std::int8_t>(limit_u8)) {
            if (stats) ++stats->busy;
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
        s.push(0xea8d9u, s.gp[3]);
        s.push(0xea8dau, s.gp[5]);
        s.push(0xea8edu, s.gp[6]);
        s.flags.plus(sext_off, obj_ptr, 4);
        physics_step_detail::w(s.memory, s.observe, 0xea8fcu, block + 0xeu, 1u, next_counter);
        Word eax = static_cast<Word>(st);
        eax = s.flags.increment(eax, 4, true);
        if (st == 1) {
            s.flags.minus(next_counter, 2u, 1);
        } else {
            eax = s.flags.increment(eax, 4, true);
            if (st == 2) {
                s.flags.minus(next_counter, limit_u8, 1);
            } else {
                eax = s.flags.increment(eax, 4, true);
            }
        }
        s.gp[0] = (eax & 0xffffff00u) | 1u;
        s.gp[1] = (pool & 0xffffff00u) | next_counter;
        s.gp[2] = headers;
        s.gp[6] = s.pop();
        s.gp[5] = s.pop();
        s.gp[3] = s.pop();
        s.pop();
        s.gp[4] += 8u;
        owner_.cursor = 0xea964u;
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
} // namespace halo2::native_frame_unit_action_timer_fast
