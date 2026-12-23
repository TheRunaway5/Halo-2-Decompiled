#pragma once
// Boundary adapter for light visibility flag propagation, 31650
// (native_tu15_light_portal_apply_light_flags_systems.hpp).
// ABI: custom register + stdcall (EAX=light_handle, ECX=tag_index, ESI=lists, 4 stack args), RET 16.
// HALO2_REFERENCE_LIGHT_PORTAL_APPLY_LIGHT_FLAGS=1 restores the translated body.
// HALO2_VERIFY_LIGHT_PORTAL_APPLY_LIGHT_FLAGS=1 records the native run and replays
// the unmodified translated body against it.
#include "pstencil/native_tu15_light_portal_apply_light_flags_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_light_portal_apply_light_flags_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_light_portal_apply_light_flags;
using Outcome = logic::light_portal_apply_light_flags::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_LIGHT_PORTAL_APPLY_LIGHT_FLAGS");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_LIGHT_PORTAL_APPLY_LIGHT_FLAGS");
    return v;
}
enum Branch : unsigned {
    no_flags_active,
    primary_lists_updated,
    secondary_list_updated,
    cluster_masks_updated,
    activated_light_and_marked,
    branch_count,
};
static_assert(unsigned(Outcome::activated_light_and_marked) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Light portal apply light flags"}; return v; }

template<class State>
struct Adapter : Port<State> {
    static void set_low_word(std::uint32_t &reg, std::uint32_t v) { reg = (reg & 0xffff0000u) | (v & 0xffffu); }
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t as_u32(float v) { return std::bit_cast<std::uint32_t>(v); }
    static std::uint32_t sign_extend16(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::int16_t(v & 0xffffu)));
    }

    void prologue_and_lookup_light() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[esp] = flags.minus(gp[esp], logic::kFrameBytes, 4);
        gp[edx] = this->read(0x31653u, logic::globals::kLightPoolPtr, 4);
        gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
        gp[eax] = flags.product(gp[eax], logic::kLightStride);
        this->push(0x31664u, gp[ebx]);
        gp[eax] = flags.plus(gp[eax], this->read(0x31665u, 0x44u + gp[edx], 4), 4);
        gp[ecx] = flags.logic(gp[ecx] & 0xffffu, 4);
        this->store(0x3166eu, 8u + gp[esp], 4, gp[eax]);
        gp[eax] = this->read(0x31672u, logic::globals::kTagTablePtr, 4);
        gp[ecx] = flags.shift(gp[ecx], 4u, 4);
        gp[eax] = this->read(0x3167au, 8u + gp[ecx] + gp[eax], 4);
        flags.logic(this->read(0x3167eu, gp[eax], 4) & 0x10000u, 4);
        this->push(0x31684u, gp[ebp]);
        gp[ebp] = this->read(0x31685u, 0x14u + gp[esp], 4);
        this->push(0x31689u, gp[edi]);
        this->store(0x3168au, 0xcu + gp[esp], 4, gp[eax]);
    }

    bool update_primary_lists_if_flagged() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        if (flags.zf) return false;
        gp[ecx] = this->read(0x31690u, 0xcu + gp[esi], 4);
        gp[edx] = flags.logic(0u, 4);
        flags.minus(this->read(0x31695u, 4u + gp[ecx], 2), gp[edx] & 0xffffu, 2);
        if (!flags.zf && (flags.sf == flags.of)) {
            do {
                gp[ecx] = this->read(0x316a0u, 8u + gp[ecx], 4);
                gp[edi] = sign_extend16(gp[edx]);
                gp[ecx] = gp[ecx] + gp[edi] * 2u;
                gp[edi] = flags.logic(0u, 4);
                set_low_word(gp[edi], this->read(0x316abu, gp[ecx], 2));
                gp[edi] = flags.logic(gp[edi] & 0xdfffu, 4);
                gp[edi] = flags.logic(gp[edi] | 0x1000u, 4);
                this->store(0x316bau, gp[ecx], 2, gp[edi] & 0xffffu);
                gp[ecx] = this->read(0x316bdu, 0xcu + gp[esi], 4);
                gp[edi] = sign_extend16(this->read(0x316c0u, 4u + gp[ecx], 2));
                gp[edx] = flags.increment(gp[edx], 4, false);
                flags.minus(gp[edx], gp[edi], 4);
            } while (flags.sf != flags.of);
        }
        gp[ecx] = this->read(0x316c9u, 0x18u + gp[esi], 4);
        gp[edx] = flags.logic(0u, 4);
        flags.minus(this->read(0x316ceu, 4u + gp[ecx], 2), gp[edx] & 0xffffu, 2);
        if (!flags.zf && (flags.sf == flags.of)) {
            do {
                gp[ecx] = this->read(0x316d4u, 8u + gp[ecx], 4);
                gp[edi] = sign_extend16(gp[edx]);
                gp[ecx] = gp[ecx] + gp[edi] * 2u;
                gp[edi] = flags.logic(0u, 4);
                set_low_word(gp[edi], this->read(0x316dfu, gp[ecx], 2));
                gp[edi] = flags.logic(gp[edi] & 0xdfffu, 4);
                gp[edi] = flags.logic(gp[edi] | 0x1000u, 4);
                this->store(0x316eeu, gp[ecx], 2, gp[edi] & 0xffffu);
                gp[ecx] = this->read(0x316f1u, 0x18u + gp[esi], 4);
                gp[edi] = sign_extend16(this->read(0x316f4u, 4u + gp[ecx], 2));
                gp[edx] = flags.increment(gp[edx], 4, false);
                flags.minus(gp[edx], gp[edi], 4);
            } while (flags.sf != flags.of);
        }
        return true;
    }

    bool update_secondary_list_if_flagged() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        flags.logic(this->read(0x316fdu, gp[eax], 4) & 0x20000u, 4);
        if (flags.zf) return false;
        gp[ecx] = this->read(0x31705u, 0x14u + gp[esi], 4);
        gp[edx] = flags.logic(0u, 4);
        flags.minus(this->read(0x3170au, 4u + gp[ecx], 2), gp[edx] & 0xffffu, 2);
        if (!flags.zf && (flags.sf == flags.of)) {
            do {
                gp[ecx] = this->read(0x31710u, 8u + gp[ecx], 4);
                gp[edi] = sign_extend16(gp[edx]);
                gp[ecx] = gp[ecx] + gp[edi] * 2u;
                gp[edi] = flags.logic(0u, 4);
                set_low_word(gp[edi], this->read(0x3171bu, gp[ecx], 2));
                gp[edi] = flags.logic(gp[edi] & 0xdfffu, 4);
                gp[edi] = flags.logic(gp[edi] | 0x1000u, 4);
                this->store(0x3172au, gp[ecx], 2, gp[edi] & 0xffffu);
                gp[ecx] = this->read(0x3172du, 0x14u + gp[esi], 4);
                gp[edi] = sign_extend16(this->read(0x31730u, 4u + gp[ecx], 2));
                gp[edx] = flags.increment(gp[edx], 4, false);
                flags.minus(gp[edx], gp[edi], 4);
            } while (flags.sf != flags.of);
        }
        return true;
    }

    bool update_cluster_masks_if_flagged() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[edx] = this->read(0x31740u, gp[eax], 4);
        flags.logic(((gp[edx] >> 8u) & 0xffu) & 0x38u, 1);
        if (flags.zf) return false;

        gp[ecx] = gp[edx];
        gp[ebx] = gp[edx];
        gp[ebx] = flags.right(gp[ebx], 0xbu, 4, false);
        gp[edx] = flags.right(gp[edx], 0xcu, 4, false);
        gp[ecx] = flags.right(gp[ecx], 0xdu, 4, false);
        set_low_byte(gp[ecx], (~gp[ecx]) & 0xffu);
        set_low_byte(gp[ebx], (~gp[ebx]) & 0xffu);
        set_low_byte(gp[edx], (~gp[edx]) & 0xffu);
        set_low_byte(gp[ebx], flags.logic((gp[ebx] & 0xffu) | (gp[ecx] & 0xffu), 1));
        set_low_byte(gp[edx], flags.logic((gp[edx] & 0xffu) | (gp[ecx] & 0xffu), 1));
        gp[ecx] = this->read(0x31762u, 0x14u + gp[esi], 4);
        gp[edi] = flags.logic(0u, 4);
        set_low_byte(gp[ebx], flags.logic((gp[ebx] & 0xffu) & 1u, 1));
        set_low_byte(gp[edx], flags.logic((gp[edx] & 0xffu) & 1u, 1));
        flags.minus(this->read(0x3176du, 4u + gp[ecx], 2), gp[edi] & 0xffffu, 2);
        this->store(0x31771u, 0x18u + gp[esp], 4, gp[edi]);
        if (!flags.zf && (flags.sf == flags.of)) {
            do {
                bool match = false;
                flags.minus(gp[ebp], 0xffffffffu, 4);
                if (flags.zf) {
                    match = true;
                } else {
                    gp[eax] = sign_extend16(gp[edi]);
                    gp[edi] = this->read(0x3177fu, 0xcu + gp[ecx], 4);
                    flags.minus(gp[ebp], this->read(0x31782u, gp[edi] + gp[eax] * 4u, 4), 4);
                    gp[edi] = this->read(0x31785u, 0x18u + gp[esp], 4);
                    match = flags.zf;
                }
                if (match) {
                    gp[ecx] = this->read(0x3178bu, 8u + gp[ecx], 4);
                    gp[eax] = sign_extend16(gp[edi]);
                    gp[ecx] = gp[ecx] + gp[eax] * 2u;
                    gp[eax] = flags.logic(0u, 4);
                    flags.logic(gp[edx] & 0xffu, 1);
                    set_low_word(gp[eax], this->read(0x31798u, gp[ecx], 2));
                    if (!flags.zf) gp[eax] = flags.logic(gp[eax] | 0x2000u, 4);
                    else gp[eax] = flags.logic(gp[eax] & 0xffffdfffu, 4);
                    flags.logic(gp[ebx] & 0xffu, 1);
                    if (!flags.zf) gp[eax] = flags.logic(gp[eax] | 0x1000u, 4);
                    else gp[eax] = flags.logic(gp[eax] & 0xffffefffu, 4);
                    this->store(0x317b9u, gp[ecx], 2, gp[eax] & 0xffffu);
                }
                gp[ecx] = this->read(0x317bcu, 0x14u + gp[esi], 4);
                gp[eax] = sign_extend16(this->read(0x317bfu, 4u + gp[ecx], 2));
                gp[edi] = flags.increment(gp[edi], 4, false);
                flags.minus(gp[edi], gp[eax], 4);
                this->store(0x317c6u, 0x18u + gp[esp], 4, gp[edi]);
            } while (flags.sf != flags.of);
        }

        gp[eax] = this->read(0x317ccu, 0x1cu + gp[esp], 4);
        flags.minus(gp[ebp], gp[eax], 4);
        if (!flags.zf) {
            gp[ecx] = this->read(0x317d4u, 0x14u + gp[esi], 4);
            gp[edi] = flags.logic(0u, 4);
            flags.minus(this->read(0x317d9u, 4u + gp[ecx], 2), gp[edi] & 0xffffu, 2);
            this->store(0x317ddu, 0x18u + gp[esp], 4, gp[edi]);
            if (!flags.zf && (flags.sf == flags.of)) {
                do {
                    bool match = false;
                    flags.minus(gp[eax], 0xffffffffu, 4);
                    if (flags.zf) {
                        match = true;
                    } else {
                        gp[ebp] = this->read(0x317e8u, 0xcu + gp[ecx], 4);
                        gp[edi] = sign_extend16(gp[edi]);
                        flags.minus(gp[eax], this->read(0x317eeu, gp[ebp] + gp[edi] * 4u, 4), 4);
                        gp[edi] = this->read(0x317f2u, 0x18u + gp[esp], 4);
                        match = flags.zf;
                    }
                    if (match) {
                        gp[ecx] = this->read(0x317f8u, 8u + gp[ecx], 4);
                        gp[eax] = sign_extend16(gp[edi]);
                        gp[ecx] = gp[ecx] + gp[eax] * 2u;
                        gp[eax] = flags.logic(0u, 4);
                        flags.logic(gp[edx] & 0xffu, 1);
                        set_low_word(gp[eax], this->read(0x31805u, gp[ecx], 2));
                        if (!flags.zf) gp[eax] = flags.logic(gp[eax] | 0x2000u, 4);
                        else gp[eax] = flags.logic(gp[eax] & 0xffffdfffu, 4);
                        flags.logic(gp[ebx] & 0xffu, 1);
                        if (!flags.zf) gp[eax] = flags.logic(gp[eax] | 0x1000u, 4);
                        else gp[eax] = flags.logic(gp[eax] & 0xffffefffu, 4);
                        this->store(0x31826u, gp[ecx], 2, gp[eax] & 0xffffu);
                        gp[eax] = this->read(0x31829u, 0x1cu + gp[esp], 4);
                    }
                    gp[ecx] = this->read(0x3182du, 0x14u + gp[esi], 4);
                    gp[ebp] = sign_extend16(this->read(0x31830u, 4u + gp[ecx], 2));
                    gp[edi] = flags.increment(gp[edi], 4, false);
                    flags.minus(gp[edi], gp[ebp], 4);
                    this->store(0x31837u, 0x18u + gp[esp], 4, gp[edi]);
                } while (flags.sf != flags.of);
            }
        }
        return true;
    }

    bool activate_light_if_flagged() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[edx] = this->read(0x31840u, 0xcu + gp[esi], 4);
        set_low_word(gp[eax], this->read(0x31843u, 4u + gp[edx], 2));
        flags.logic(gp[eax] & 0xffffu, 2);
        if (flags.zf || (flags.sf != flags.of)) return false;
        gp[ecx] = this->read(0x3184cu, 0xcu + gp[esp], 4);
        flags.logic(this->read(0x31850u, gp[ecx], 1) & 4u, 1);
        if (flags.zf) return false;
        flags.minus(gp[eax] & 0xffffu, 1u, 2);
        if (flags.zf || (flags.sf != flags.of)) return false;
        gp[edx] = this->read(0x3185bu, 0x10u + gp[esp], 4);
        this->s.xmm[0] = _mm_set_ss(as_f32(this->read(0x3185fu, logic::globals::kOneFloat, 4)));
        this->store(0x31867u, 0xf8u + gp[edx], 4, as_u32(_mm_cvtss_f32(this->s.xmm[0])));
        gp[edx] = this->read(0x3186fu, 0x24u + gp[esp], 4);
        flags.logic(gp[edx], 4);
        if (!flags.zf) return false;
        set_low_byte(gp[eax], this->read(0x31877u, 0x20u + gp[esp], 1));
        flags.logic(gp[eax] & 0xffu, 1);
        if (!flags.zf) return false;
        gp[eax] = this->read(0x3187fu, 0xcu + gp[esi], 4);
        gp[ecx] = flags.logic(0u, 4);
        flags.minus(this->read(0x31884u, 4u + gp[eax], 2), gp[ecx] & 0xffffu, 2);
        if (!flags.zf && (flags.sf == flags.of)) {
            do {
                gp[eax] = this->read(0x31890u, 8u + gp[eax], 4);
                gp[edi] = sign_extend16(gp[ecx]);
                const std::uint32_t hi = this->read(0x31896u, 1u + gp[eax] + gp[edi] * 2u, 1);
                this->store(0x31896u, 1u + gp[eax] + gp[edi] * 2u, 1, flags.logic(hi | 0x30u, 1));
                gp[eax] = gp[eax] + gp[edi] * 2u;
                gp[eax] = this->read(0x3189eu, 0xcu + gp[esi], 4);
                gp[edi] = sign_extend16(this->read(0x318a1u, 4u + gp[eax], 2));
                gp[ecx] = flags.increment(gp[ecx], 4, false);
                flags.minus(gp[ecx], gp[edi], 4);
            } while (flags.sf != flags.of);
        }
        this->store(0x318aau, gp[edx], 1, 1u);
        return true;
    }

    void epilogue() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x318adu);
        gp[ebp] = this->pop(0x318aeu);
        gp[ebx] = this->pop(0x318afu);
        gp[esp] = this->flags.plus(gp[esp], logic::kFrameBytes, 4);
    }

    void run() {
        const auto outcome = logic::light_portal_apply_light_flags::apply(*this);
        this->reached(unsigned(outcome));
        this->ret(0x318b3u, 16u);
        this->publish(0x318b3u);
    }
};

template<class State, class Reference>
inline bool bridge(State &s, Reference &&reference) {
    return run_owner(
        s, 0x31650u, 0x318b3u, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State>{v, c, t};
        });
}
} // namespace halo2::native_light_portal_apply_light_flags_detail
