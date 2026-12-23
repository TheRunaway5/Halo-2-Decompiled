#pragma once

#include "physics/runtime/native_tu15_frame_unit_weapon_action_fast.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_unit_weapon_action_fast {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts {
    unsigned long long calls{}, direct{}, busy{}, policy{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame unit weapon action fast: calls=%llu direct=%llu busy=%llu policy=%llu\n",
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
                "HALO2_REFERENCE_FRAME_UNIT_WEAPON_ACTION_FAST",
                "HALO2_REFERENCE_UNIT_WEAPON_ACTION_FAST",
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
            top < 20u || (top & 3u) || top - 20u < owner_.low || top > owner_.high - 12u ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        Word unit_handle{}, weapon_handle{}, action{};
        if (!owner_.bank.try_write_extent(top - 20u, 20u) ||
            !owner_.unwatched(owner_.receipts, top - 20u, 20u) ||
            !try_u32(top + 0u, unit_handle) ||
            !try_u32(top + 4u, weapon_handle) ||
            !try_u32(top + 8u, action)) {
            if (stats) ++stats->policy;
            return false;
        }
        if (action == 0u) {
            s.gp = req.gp;
            s.flags.cf = req.flags.cf;
            s.flags.pf = req.flags.pf;
            s.flags.af = req.flags.af;
            s.flags.zf = req.flags.zf;
            s.flags.sf = req.flags.sf;
            s.flags.of = req.flags.of;
            owner_.cursor = req.site;
            s.push(req.site, req.resume);
            s.gp[0] = 0u;
            s.flags.logic(0u, 4);
            s.push(0xcc1e6u, s.gp[5]);
            s.gp[5] = s.pop();
            s.pop();
            s.gp[4] += 12u;
            owner_.cursor = 0xcc306u;
            s.fp.status = s.fp.word();
            if (stats) ++stats->direct;
            return true;
        }
        Word pool{}, headers{}, obj_ptr{};
        std::uint8_t slot0_u8{}, slot1_u8{};
        const Word idx = unit_handle & 0xffffu;
        if (!try_u32(0x4ecbd0u, pool) ||
            !try_u32(pool + 0x44u, headers) ||
            !try_u32(headers + idx * 12u + 8u, obj_ptr) ||
            !try_u8(obj_ptr + 0x212u, slot0_u8) ||
            !try_u8(obj_ptr + 0x213u, slot1_u8)) {
            if (stats) ++stats->policy;
            return false;
        }
        const std::int8_t slot0 = static_cast<std::int8_t>(slot0_u8);
        const std::int8_t slot1 = static_cast<std::int8_t>(slot1_u8);
        Word w0 = 0xffffffffu, w1 = 0xffffffffu;
        if (slot0 != -1) {
            if (!try_u32(obj_ptr + 0x218u + static_cast<Word>(static_cast<std::int32_t>(slot0)) * 4u, w0)) {
                if (stats) ++stats->policy;
                return false;
            }
        }
        if (slot1 != -1) {
            if (!try_u32(obj_ptr + 0x218u + static_cast<Word>(static_cast<std::int32_t>(slot1)) * 4u, w1)) {
                if (stats) ++stats->policy;
                return false;
            }
        }
        const bool is_primary = (weapon_handle == w0);
        const bool is_dual = (weapon_handle == w1);
        const Word dec_action = action - 1u;
        if (is_primary) {
            if (dec_action <= 7u) {
                Word tgt{};
                if (!try_u32(0xcc30cu + dec_action * 4u, tgt)) {
                    if (stats) ++stats->policy;
                    return false;
                }
                if (tgt != 0xcc303u) {
                    if (stats) ++stats->busy;
                    return false;
                }
            }
        } else if (is_dual) {
            if (dec_action <= 7u) {
                Word tgt{};
                if (!try_u32(0xcc32cu + dec_action * 4u, tgt)) {
                    if (stats) ++stats->policy;
                    return false;
                }
                if (tgt != 0xcc303u) {
                    if (stats) ++stats->busy;
                    return false;
                }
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
        s.push(0xcc1e6u, s.gp[5]);
        s.push(0xcc1f5u, s.gp[6]);
        s.push(0xcc1feu, s.gp[7]);
        s.push(0xcc23bu, s.gp[3]);
        s.gp[3] = s.pop();
        Word final_ecx = (slot1 == -1)
            ? ((obj_ptr & 0xffff0000u) | static_cast<std::uint16_t>(static_cast<std::int16_t>(slot1)))
            : static_cast<Word>(static_cast<std::int32_t>(slot1));
        Word final_edx = w1;
        Word final_eax{};
        if (is_primary || is_dual) {
            s.flags.logic(1u, 1); // sets CF=0 before dec_action
            s.flags.increment(action, 4, true);
            s.flags.minus(dec_action, 7u, 4);
            final_eax = dec_action;
        } else {
            s.flags.logic(0u, 1);
            final_eax = (obj_ptr & 0xffffff00u) | 0u;
        }
        s.gp[0] = final_eax;
        s.gp[1] = final_ecx;
        s.gp[2] = final_edx;
        s.gp[7] = s.pop();
        s.gp[6] = s.pop();
        s.gp[5] = s.pop();
        s.pop();
        s.gp[4] += 12u;
        owner_.cursor = 0xcc306u;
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
} // namespace halo2::native_frame_unit_weapon_action_fast
