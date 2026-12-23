#pragma once
// Boundary adapter for campaign player camera update loop (1720E0).
// ABI: stdcall(float dt), RET 4.
#include "campaign/native_tu15_campaign_camera_update_player_cameras_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_campaign_camera_update_player_cameras_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_camera_update_player_cameras;
using Outcome = logic::campaign_camera_update_player_cameras::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_CAMERA_UPDATE_PLAYER_CAMERAS");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_CAMPAIGN_CAMERA_UPDATE_PLAYER_CAMERAS");
    return v;
}
enum Branch : unsigned {
    no_active_players,
    updated_cinematic_suppressed,
    updated_pvs_full,
    updated_pvs_incremental,
    branch_count,
};
static_assert(unsigned(Outcome::updated_pvs_incremental) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign camera update player cameras"}; return v; }

template<class State, class Dispatch>
struct Adapter : Port<State> {
    Dispatch &dispatch_fn;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch_fn(d) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t bits_f32(float v) { return std::bit_cast<std::uint32_t>(v); }
    static std::uint32_t sign_ext16(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(v))));
    }
    static void set_low_word(std::uint32_t &reg, std::uint32_t v) {
        reg = (reg & 0xffff0000u) | (v & 0xffffu);
    }
    static void set_high_byte(std::uint32_t &reg, std::uint32_t v) {
        reg = (reg & 0xffff00ffu) | ((v & 0xffu) << 8);
    }

    Outcome update_player_cameras() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;

        xmm[0] = _mm_set_ss(as_f32(this->read(0x1720e0u, logic::globals::kCameraTimeScale, 4)));
        xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x1720e8u, gp[esp] + 0x4u, 4))));
        this->push(0x1720eeu, gp[ebx]);
        this->push(0x1720efu, gp[ebp]);
        this->push(0x1720f0u, gp[esi]);
        this->push(0x1720f1u, gp[edi]);
        gp[edi] = flags.logic(gp[edi] ^ gp[edi], 4);
        this->store(0x1720f4u, logic::globals::kCameraDtFloat, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        gp[ebp] = logic::layout::kPlayerUserStartOffset;
        gp[esi] = logic::globals::kCameraPosFirstSlot;
        gp[ebx] = flags.logic(gp[ebx] ^ gp[ebx], 4);

        Outcome outcome = Outcome::no_active_players;
        for (;;) {
            flags.minus(gp[ebx], logic::layout::kInvalidScaledIndex, 4);
            bool active = !flags.zf;
            if (active) {
                gp[eax] = this->read(0x17211cu, logic::globals::kPlayerMappingGlobalsPtr, 4);
                flags.minus(this->read(0x172121u, gp[eax] + gp[ebp], 4), 0xffffffffu, 4);
                set_low_byte(gp[eax], !flags.zf ? 1u : 0u);
                flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
                active = !flags.zf;
            }

            if (active) {
                this->push(0x172130u, gp[edi]);
                this->store(0x172131u, gp[esi] + 0xfffffffcu, 1, 1u);
                this->call(0x172135u, 0x17213au, logic::kStepCameraModeTarget,
                           [&](auto &v) { dispatch_fn(v, logic::kStepCameraModeTarget, 0x172135u); });

                xmm[0] = _mm_set_ss(as_f32(this->read(0x17213au, logic::globals::kCameraDtFloat, 4)));
                flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(0x172142u, logic::globals::kCameraDtZeroConst, 4))), true);
                set_high_byte(gp[eax], flags.bits() | 2u);
                flags.logic(((gp[eax] >> 8) & 0xffu) & 0x44u, 1);
                if (flags.pf) {
                    this->call(0x17214fu, 0x172154u, logic::kTickControllerTarget,
                               [&](auto &v) { dispatch_fn(v, logic::kTickControllerTarget, 0x17214fu); });
                }

                this->push(0x172154u, gp[edi]);
                this->call(0x172155u, 0x17215au, logic::kResolveCollisionTarget,
                           [&](auto &v) { dispatch_fn(v, logic::kResolveCollisionTarget, 0x172155u); });

                gp[eax] = gp[edi];
                this->call(0x17215cu, 0x172161u, logic::kApplyCameraShakeTarget,
                           [&](auto &v) { dispatch_fn(v, logic::kApplyCameraShakeTarget, 0x17215cu); });

                gp[eax] = flags.logic(gp[eax] | 0xffffffffu, 4);
                flags.minus(this->read(0x172164u, logic::globals::kCurrentBspIndexWord, 2), gp[eax] & 0xffffu, 2);
                if (!flags.zf) {
                    gp[ecx] = this->read(0x17216du, logic::globals::kCollisionBspPtr, 4);
                    gp[edx] = gp[esi];
                    gp[eax] = flags.logic(gp[eax] ^ gp[eax], 4);
                    this->call(0x172177u, 0x17217cu, logic::kBspFindLeafTarget,
                               [&](auto &v) { dispatch_fn(v, logic::kBspFindLeafTarget, 0x172177u); });
                    flags.minus(gp[eax], 0xffffffffu, 4);
                    if (flags.zf) {
                        set_low_word(gp[eax], flags.logic((gp[eax] & 0xffffu) | 0xffffu, 2));
                    } else {
                        gp[ecx] = this->read(0x172181u, logic::globals::kStructureBspPtr, 4);
                        gp[edx] = this->read(0x172187u, gp[ecx] + logic::layout::kBspLeavesPtrOffset, 4);
                        set_low_word(gp[eax], this->read(0x17218au, gp[edx] + gp[eax] * 8u, 2));
                    }
                }

                gp[ecx] = this->read(0x172194u, logic::globals::kCinematicGlobalsPtr, 4);
                flags.logic(gp[ecx] & gp[ecx], 4);
                bool suppressed = false;
                if (!flags.zf) {
                    set_low_byte(gp[edx], this->read(0x17219eu, gp[ecx] + logic::layout::kCinematicActiveByteOffset, 1));
                    flags.logic((gp[edx] & 0xffu) & (gp[edx] & 0xffu), 1);
                    if (!flags.zf) suppressed = true;
                }

                if (suppressed) {
                    if (outcome == Outcome::no_active_players) outcome = Outcome::updated_cinematic_suppressed;
                } else {
                    set_low_byte(gp[ecx], this->read(0x1721a5u, logic::globals::kForceFullPvsFlagByte, 1));
                    flags.logic((gp[ecx] & 0xffu) & (gp[ecx] & 0xffu), 1);
                    if (!flags.zf) {
                        flags.minus(gp[eax] & 0xffffu, 0xffffu, 2);
                        if (!flags.zf) {
                            gp[eax] = sign_ext16(gp[eax]);
                            this->call(0x1721b8u, 0x1721bdu, logic::kActivateClusterPvsTarget,
                                       [&](auto &v) { dispatch_fn(v, logic::kActivateClusterPvsTarget, 0x1721b8u); });
                            outcome = Outcome::updated_pvs_full;
                        } else if (outcome == Outcome::no_active_players) {
                            outcome = Outcome::updated_cinematic_suppressed;
                        }
                    } else {
                        gp[eax] = sign_ext16(gp[eax]);
                        this->call(0x1721c2u, 0x1721c7u, logic::kActivateClusterIncrementalTarget,
                                   [&](auto &v) { dispatch_fn(v, logic::kActivateClusterIncrementalTarget, 0x1721c2u); });
                        outcome = Outcome::updated_pvs_incremental;
                    }
                }
            }

            gp[esi] = flags.plus(gp[esi], logic::layout::kCameraSlotStride, 4);
            gp[edi] = flags.increment(gp[edi], 4, false);
            gp[ebx] = flags.plus(gp[ebx], logic::layout::kCameraSlotStride, 4);
            gp[ebp] = flags.plus(gp[ebp], 4u, 4);
            flags.minus(gp[esi], logic::globals::kCameraPosEndSlot, 4);
            if (flags.sf == flags.of) break;
        }

        gp[edi] = this->pop(0x1721e3u);
        gp[esi] = this->pop(0x1721e4u);
        gp[ebp] = this->pop(0x1721e5u);
        this->store(0x1721e6u, logic::globals::kForceFullPvsFlagByte, 1, 0u);
        gp[ebx] = this->pop(0x1721edu);
        this->ret(0x1721eeu, 4u);
        this->publish(0x1721eeu);
        return outcome;
    }
    void run() { this->reached(unsigned(update_player_cameras())); }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference &&reference, Dispatch &&dispatch) {
    return run_owner(
        s, 0x1720e0u, 0x1721eeu, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>{v, c, t, dispatch}; });
}
} // namespace halo2::native_campaign_camera_update_player_cameras_detail
