#pragma once
// Boundary adapter for campaign animated camera track startup (16EDD0).
// ABI: custom(eax=anim_graph_tag, ebx=anim_name_id, [esp+4]=attach_object, [esp+8]=flag_index), RET 8.
#include "campaign/native_tu15_campaign_camera_start_animated_camera_track_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_campaign_camera_start_animated_camera_track_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_camera_start_animated_camera_track;
using Outcome = logic::campaign_camera_start_animated_camera_track::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_CAMERA_START_ANIMATED_CAMERA_TRACK");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_CAMPAIGN_CAMERA_START_ANIMATED_CAMERA_TRACK");
    return v;
}
enum Branch : unsigned {
    invalid_tag_index,
    animation_not_found,
    animation_clip_missing,
    started_world_space,
    started_attached_object,
    branch_count,
};
static_assert(unsigned(Outcome::started_attached_object) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign camera start animated camera track"}; return v; }

template<class State, class Dispatch>
struct Adapter : Port<State> {
    Dispatch &dispatch_fn;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch_fn(d) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t bits_f32(float v) { return std::bit_cast<std::uint32_t>(v); }
    static std::int32_t as_i32(std::uint32_t v) { return std::bit_cast<std::int32_t>(v); }
    static std::uint32_t sign_ext16(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(v))));
    }
    static void set_low_word(std::uint32_t &reg, std::uint32_t v) {
        reg = (reg & 0xffff0000u) | (v & 0xffffu);
    }

    Outcome destroy_and_return(Outcome outcome) {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[eax] = gp[esp] + 0x14u;
        this->call(0x16eef4u, 0x16eef9u, logic::kAnimChannelDestroyTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kAnimChannelDestroyTarget, 0x16eef4u); });
        gp[esi] = this->pop(0x16eef9u);
        gp[edi] = this->pop(0x16eefau);
        gp[ebp] = this->pop(0x16eefbu);
        gp[esp] = flags.plus(gp[esp], 0x98u, 4);
        this->ret(0x16ef02u, 8u);
        this->publish(0x16ef02u);
        return outcome;
    }

    Outcome start_animated_camera_track() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        auto &fp = this->s.fp;

        gp[esp] = flags.minus(gp[esp], 0x98u, 4);
        this->push(0x16edd6u, gp[ebp]);
        gp[ebp] = this->read(0x16edd7u, gp[esp] + 0xa0u, 4);
        this->push(0x16eddeu, gp[edi]);
        gp[edi] = gp[eax];
        flags.minus(gp[edi], logic::layout::kInvalidIndex, 4);
        if (flags.zf) {
            gp[edi] = this->pop(0x16eefau);
            gp[ebp] = this->pop(0x16eefbu);
            gp[esp] = flags.plus(gp[esp], 0x98u, 4);
            this->ret(0x16ef02u, 8u);
            this->publish(0x16ef02u);
            return Outcome::invalid_tag_index;
        }

        this->push(0x16edeau, gp[esi]);
        gp[eax] = gp[esp] + 0x14u;
        this->call(0x16edefu, 0x16edf4u, logic::kAnimChannelInitTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kAnimChannelInitTarget, 0x16edefu); });
        this->push(0x16edf4u, 1u);
        gp[edx] = flags.logic(gp[edx] | logic::layout::kInvalidIndex, 4);
        gp[esi] = gp[eax];
        this->call(0x16edfbu, 0x16ee00u, logic::kAnimChannelBindTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kAnimChannelBindTarget, 0x16edfbu); });

        gp[esi] = this->read(0x16ee00u, gp[esp] + 0x7cu, 4);
        gp[ecx] = this->read(0x16ee04u, logic::globals::kTagInstancesBase, 4);
        gp[esi] = flags.logic(gp[esi] & 0xffffu, 4);
        this->push(0x16ee10u, gp[ebx]);
        gp[eax] = gp[esp] + 0x10u;
        gp[esi] = flags.shift(gp[esi], 4u, 4);
        gp[edx] = this->read(0x16ee18u, gp[esi] + gp[ecx] + 0x8u, 4);
        this->push(0x16ee1cu, gp[eax]);
        this->call(0x16ee1du, 0x16ee22u, logic::kAnimGraphFindTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kAnimGraphFindTarget, 0x16ee1du); });

        flags.minus(this->read(0x16ee22u, gp[esp] + 0xeu, 2), 0xffffu, 2);
        if (flags.zf) return destroy_and_return(Outcome::animation_not_found);

        gp[edx] = this->read(0x16ee2eu, logic::globals::kTagInstancesBase, 4);
        gp[eax] = this->read(0x16ee34u, gp[esp] + 0xcu, 4);
        gp[edx] = this->read(0x16ee38u, gp[esi] + gp[edx] + 0x8u, 4);
        this->push(0x16ee3cu, gp[eax]);
        this->call(0x16ee3du, 0x16ee42u, logic::kAnimGraphGetClipTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kAnimGraphGetClipTarget, 0x16ee3du); });
        flags.logic(gp[eax] & gp[eax], 4);
        if (flags.zf) return destroy_and_return(Outcome::animation_clip_missing);

        gp[esi] = this->read(0x16ee4au, logic::globals::kScriptedCameraGlobalsPtr, 4);
        set_low_word(gp[ecx], this->read(0x16ee50u, gp[esp] + 0xacu, 2));
        this->store(0x16ee58u, gp[esi] + 0x2u, 2, logic::layout::kAnimatedCameraMode);
        this->store(0x16ee5eu, gp[esi] + 0x1u, 1, 1u);
        set_low_word(gp[eax], this->read(0x16ee62u, gp[eax] + 0x14u, 2));
        this->store(0x16ee66u, gp[esi] + 0x4cu, 2, gp[ecx] & 0xffffu);
        gp[ecx] = this->read(0x16ee6au, logic::globals::kGameTimeGlobalsPtr, 4);
        this->store(0x16ee70u, gp[esi] + 0x44u, 4, gp[edi]);
        this->store(0x16ee73u, gp[esi] + 0x48u, 4, gp[ebx]);
        gp[edx] = this->read(0x16ee76u, gp[ecx] + 0x8u, 4);
        gp[eax] = sign_ext16(gp[eax]);
        this->store(0x16ee7cu, gp[esi] + 0x40u, 4, gp[edx]);
        gp[ecx] = sign_ext16(this->read(0x16ee7fu, gp[ecx] + 0x2u, 2));
        xmm[0] = _mm_cvtsi32_ss(xmm[0], as_i32(gp[eax]));
        xmm[0] = _mm_sub_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x16ee87u, logic::globals::kFloatOne, 4))));
        xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x16ee8fu, logic::globals::kSecondsPerTick, 4))));
        xmm[1] = _mm_cvtsi32_ss(xmm[1], as_i32(gp[ecx]));
        xmm[0] = _mm_mul_ss(xmm[0], xmm[1]);
        this->store(0x16ee9fu, gp[esp] + 0xcu, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        fp.push(static_cast<long double>(as_f32(this->read(0x16eea5u, gp[esp] + 0xcu, 4))));
        fp.status &= ~0x200u;
        this->store(0x16eea9u, gp[esp] + 0x10u, 4, native_tu15_x87::integer_spill(fp.st(0), fp.status));
        fp.pop();
        flags.minus(gp[ebp], logic::layout::kInvalidIndex, 4);
        gp[edx] = this->read(0x16eeb0u, gp[esp] + 0x10u, 4);
        this->store(0x16eeb4u, gp[esi] + 0x14u, 4, gp[edx]);

        bool attached = false;
        if (!flags.zf) {
            this->push(0x16eeb9u, logic::layout::kObjectLookupTypeMask);
            gp[eax] = gp[ebp];
            this->call(0x16eebdu, 0x16eec2u, logic::kObjectTryAndGetTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kObjectTryAndGetTarget, 0x16eebdu); });
            flags.logic(gp[eax] & gp[eax], 4);
            if (!flags.zf) {
                gp[ecx] = gp[ebp];
                this->call(0x16eec8u, 0x16eecdu, logic::kObjectHasValidModelTarget,
                           [&](auto &v) { dispatch_fn(v, logic::kObjectHasValidModelTarget, 0x16eec8u); });
                flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
                if (!flags.zf) {
                    attached = true;
                    gp[eax] = gp[esp] + 0x14u;
                    this->store(0x16eed5u, gp[esi] + 0x3cu, 4, gp[ebp]);
                    this->call(0x16eed8u, 0x16eeddu, logic::kAnimChannelDestroyTarget,
                               [&](auto &v) { dispatch_fn(v, logic::kAnimChannelDestroyTarget, 0x16eed8u); });
                    gp[esi] = this->pop(0x16eeddu);
                    gp[edi] = this->pop(0x16eedeu);
                    gp[ebp] = this->pop(0x16eedfu);
                    gp[esp] = flags.plus(gp[esp], 0x98u, 4);
                    this->ret(0x16eee6u, 8u);
                    this->publish(0x16eee6u);
                    return Outcome::started_attached_object;
                }
            }
        }

        (void)attached;
        this->store(0x16eee9u, gp[esi] + 0x3cu, 4, logic::layout::kInvalidIndex);
        return destroy_and_return(Outcome::started_world_space);
    }
    void run() { this->reached(unsigned(start_animated_camera_track())); }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference &&reference, Dispatch &&dispatch) {
    return run_owner(
        s, 0x16edd0u, 0x16ef02u, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>{v, c, t, dispatch}; });
}
} // namespace halo2::native_campaign_camera_start_animated_camera_track_detail
