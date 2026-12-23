#pragma once
// Boundary adapter for campaign director cinematic camera mode switch (158560).
// ABI: stdcall(uint8 enabled), RET 4.
#include "campaign/native_tu15_campaign_camera_set_director_cinematic_mode_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_campaign_camera_set_director_cinematic_mode_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_camera_set_director_cinematic_mode;
using Outcome = logic::campaign_camera_set_director_cinematic_mode::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_CAMERA_SET_DIRECTOR_CINEMATIC_MODE");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_CAMPAIGN_CAMERA_SET_DIRECTOR_CINEMATIC_MODE");
    return v;
}
enum Branch : unsigned {
    enabled_cinematic_mode,
    disabled_with_unit_camera,
    disabled_with_default_camera,
    branch_count,
};
static_assert(unsigned(Outcome::disabled_with_default_camera) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign camera set director cinematic mode"}; return v; }

template<class State, class Dispatch>
struct Adapter : Port<State> {
    Dispatch &dispatch_fn;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch_fn(d) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t bits_f32(float v) { return std::bit_cast<std::uint32_t>(v); }
    static void set_low_word(std::uint32_t &reg, std::uint32_t v) {
        reg = (reg & 0xffff0000u) | (v & 0xffffu);
    }

    Outcome set_director_cinematic_mode() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;

        gp[esp] = flags.minus(gp[esp], 0x8u, 4);
        gp[ecx] = this->read(0x158563u, logic::globals::kDirectorCinematicStatePtr, 4);
        set_low_byte(gp[eax], this->read(0x158569u, gp[esp] + 0xcu, 1));
        xmm[2] = _mm_set_ss(as_f32(this->read(0x15856du, logic::globals::kFloatOne, 4)));
        xmm[1] = _mm_xor_ps(xmm[1], xmm[1]);
        this->push(0x158578u, gp[ebx]);
        this->push(0x158579u, gp[ebp]);
        gp[ebp] = this->read(0x15857au, logic::globals::kPlayerMappingGlobalsPtr, 4);
        this->push(0x158580u, gp[esi]);
        this->push(0x158581u, gp[edi]);
        gp[edi] = flags.logic(gp[edi] ^ gp[edi], 4);
        this->store(0x158584u, gp[ecx], 1, gp[eax] & 0xffu);
        gp[ebp] = flags.plus(gp[ebp], 0xcu, 4);
        gp[esi] = logic::globals::kDirectorSlotFirst;
        this->store(0x15858eu, gp[esp] + 0x14u, 4, gp[edi]);

        Outcome outcome = Outcome::disabled_with_default_camera;
        for (;;) {
            flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
            if (!flags.zf) {
                outcome = Outcome::enabled_cinematic_mode;
                this->store(0x158596u, gp[esi] + 0xfffffffau, 4, logic::layout::kScriptedCameraFuncAddr);
                this->store(0x15859du, gp[esi] + 0xfau, 4, bits_f32(_mm_cvtss_f32(xmm[2])));
                this->store(0x1585a5u, gp[esi] + 0xf6u, 1, 0u);
            } else {
                flags.minus(this->read(0x1585b1u, gp[esp] + 0x14u, 4), logic::layout::kInvalidScaledSlot, 4);
                bool has_player = !flags.zf;
                if (has_player) {
                    gp[eax] = this->read(0x1585bbu, gp[ebp], 4);
                    flags.minus(gp[eax], 0xffffffffu, 4);
                    set_low_byte(gp[ecx], !flags.zf ? 1u : 0u);
                    flags.logic((gp[ecx] & 0xffu) & (gp[ecx] & 0xffu), 1);
                    has_player = !flags.zf;
                }
                if (has_player) {
                    gp[edx] = this->read(0x1585c8u, logic::globals::kPlayersDataTablePtr, 4);
                    gp[ecx] = this->read(0x1585ceu, gp[edx] + logic::layout::kPlayersTableDataOffset, 4);
                    gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
                    gp[eax] = flags.product(gp[eax], logic::layout::kPlayerRecordStride);
                    gp[eax] = this->read(0x1585dcu, gp[eax] + gp[ecx] + logic::layout::kPlayerUnitHandleOffset, 4);
                } else {
                    gp[eax] = flags.logic(gp[eax] | 0xffffffffu, 4);
                }

                gp[edx] = gp[esp] + 0x10u;
                this->push(0x1585e9u, gp[edx]);
                gp[ebx] = gp[eax];
                this->call(0x1585ecu, 0x1585f1u, logic::kClassifyDirectorModeTarget,
                           [&](auto &v) { dispatch_fn(v, logic::kClassifyDirectorModeTarget, 0x1585ecu); });
                flags.minus(gp[eax] & 0xffffu, 1u, 2);
                if (flags.zf) {
                    outcome = Outcome::disabled_with_unit_camera;
                    gp[eax] = flags.logic(gp[eax] ^ gp[eax], 4);
                    gp[ecx] = flags.logic(gp[ecx] | 0xffffffffu, 4);
                    this->store(0x1585fcu, gp[esi] + 0xfffffffeu, 1, gp[eax] & 0xffu);
                    this->store(0x1585ffu, gp[esi] + 0xffffffffu, 1, gp[eax] & 0xffu);
                    this->store(0x158602u, gp[esi] + 0x0u, 1, gp[eax] & 0xffu);
                    this->store(0x158604u, gp[esi] + 0x1u, 1, gp[eax] & 0xffu);
                    this->store(0x158607u, gp[esi] + 0x4u, 2, gp[eax] & 0xffffu);
                    this->store(0x15860bu, gp[esi] + 0x6u, 4, gp[ecx]);
                    this->store(0x15860eu, gp[esi] + 0xau, 2, gp[ecx] & 0xffffu);
                    this->store(0x158612u, gp[esi] + 0x12u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
                    this->store(0x158617u, gp[esi] + 0xeu, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
                    this->store(0x15861cu, gp[esi] + 0x16u, 4, bits_f32(_mm_cvtss_f32(xmm[2])));
                    this->store(0x158621u, gp[esi] + 0x2u, 1, gp[eax] & 0xffu);
                    this->push(0x158624u, gp[eax]);
                    gp[edx] = logic::layout::kUnitCameraFuncAddr;
                } else {
                    this->store(0x15862cu, gp[esi] + 0xfffffffeu, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
                    this->store(0x158631u, gp[esi] + 0x2u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
                    this->push(0x158636u, 0u);
                    gp[edx] = logic::layout::kDefaultCameraFuncAddr;
                }
                gp[eax] = gp[edi];
                this->call(0x15863fu, 0x158644u, logic::kInstallDirectorCameraTarget,
                           [&](auto &v) { dispatch_fn(v, logic::kInstallDirectorCameraTarget, 0x15863fu); });
                set_low_word(gp[eax], this->read(0x158644u, gp[esp] + 0x10u, 2));
                this->store(0x158649u, gp[esi] + 0x46u, 2, gp[eax] & 0xffffu);
                set_low_byte(gp[eax], this->read(0x15864du, gp[esp] + 0x1cu, 1));
            }

            gp[ecx] = this->read(0x158651u, logic::globals::kScriptedCameraGlobalsPtr, 4);
            this->store(0x158657u, gp[ecx] + 0x0u, 1, gp[eax] & 0xffu);
            this->store(0x158659u, gp[ecx] + 0x1u, 1, 1u);
            gp[ecx] = this->read(0x15865du, gp[esp] + 0x14u, 4);
            gp[ecx] = flags.plus(gp[ecx], logic::layout::kDirectorSlotStride, 4);
            gp[esi] = flags.plus(gp[esi], logic::layout::kDirectorSlotStride, 4);
            gp[edi] = flags.increment(gp[edi], 4, false);
            gp[ebp] = flags.plus(gp[ebp], 4u, 4);
            flags.minus(gp[esi], logic::globals::kDirectorSlotEnd, 4);
            this->store(0x158677u, gp[esp] + 0x14u, 4, gp[ecx]);
            if (flags.sf == flags.of) break;
        }

        gp[edi] = this->pop(0x158681u);
        gp[esi] = this->pop(0x158682u);
        gp[ebp] = this->pop(0x158683u);
        gp[ebx] = this->pop(0x158684u);
        gp[esp] = flags.plus(gp[esp], 0x8u, 4);
        this->ret(0x158688u, 4u);
        this->publish(0x158688u);
        return outcome;
    }
    void run() { this->reached(unsigned(set_director_cinematic_mode())); }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference &&reference, Dispatch &&dispatch) {
    return run_owner(
        s, 0x158560u, 0x158688u, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>{v, c, t, dispatch}; });
}
} // namespace halo2::native_campaign_camera_set_director_cinematic_mode_detail
