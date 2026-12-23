#pragma once
// Boundary adapter for object loop audio DSP block commit (226370).
// ABI: custom(eax=byte_size, [esp+4]=buffer), RET 4.
#include "audio/native_tu15_object_loop_audio_commit_dsp_blocks_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>

namespace halo2::native_object_loop_audio_commit_dsp_blocks_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_object_loop_audio_commit_dsp_blocks;
using Outcome = logic::object_loop_audio_commit_dsp_blocks::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_OBJECT_LOOP_AUDIO_COMMIT_DSP_BLOCKS");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_OBJECT_LOOP_AUDIO_COMMIT_DSP_BLOCKS");
    return v;
}
enum Branch : unsigned {
    empty_or_null,
    skipped_records,
    immediate_upload,
    shadow_out_of_range,
    shadow_unchanged,
    shadow_delta_uploaded,
    branch_count,
};
static_assert(unsigned(Outcome::shadow_delta_uploaded) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Object loop audio commit DSP blocks"}; return v; }

template<class State, class Dispatch>
struct Adapter : Port<State> {
    Dispatch &dispatch_fn;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch_fn(d) {}

    Outcome commit_blocks() {
        auto &gp = this->gp;
        auto &flags = this->flags;

        gp[esp] = flags.minus(gp[esp], 0x18u, 4);
        this->push(0x226373u, gp[esi]);
        gp[esi] = this->read(0x226374u, gp[esp] + 0x20u, 4);
        flags.logic(gp[esi] & gp[esi], 4);
        if (flags.zf) {
            gp[esi] = this->pop(0x2263fdu);
            gp[esp] = flags.plus(gp[esp], 0x18u, 4);
            this->ret(0x226401u, 4u);
            this->publish(0x226401u);
            return Outcome::empty_or_null;
        }
        flags.logic(gp[eax] & gp[eax], 4);
        if (flags.zf) {
            gp[esi] = this->pop(0x2263fdu);
            gp[esp] = flags.plus(gp[esp], 0x18u, 4);
            this->ret(0x226401u, 4u);
            this->publish(0x226401u);
            return Outcome::empty_or_null;
        }

        gp[eax] = flags.plus(gp[eax], 0xfffffffcu, 4);
        gp[eax] = flags.right(gp[eax], 2u, 4, false);
        this->push(0x22638au, gp[ebp]);
        gp[ebp] = flags.logic(gp[ebp] ^ gp[ebp], 4);
        flags.logic(gp[eax] & gp[eax], 4);
        this->store(0x22638fu, gp[esp] + 0x1cu, 4, gp[eax]);
        if (flags.zf || (flags.sf != flags.of)) {
            gp[ebp] = this->pop(0x2263fcu);
            gp[esi] = this->pop(0x2263fdu);
            gp[esp] = flags.plus(gp[esp], 0x18u, 4);
            this->ret(0x226401u, 4u);
            this->publish(0x226401u);
            return Outcome::empty_or_null;
        }

        this->push(0x226395u, gp[ebx]);
        this->push(0x226396u, gp[edi]);
        Outcome outcome = Outcome::skipped_records;

        for (;;) {
            flags.logic(this->read(0x226397u, gp[esi] + gp[ebp] * 4u + 8u, 1) & 2u, 1);
            if (flags.zf) {
                gp[edi] = this->read(0x22639eu, gp[esi] + gp[ebp] * 4u + 4u, 4);
                this->store(0x2263a2u, gp[esp] + 0x14u, 4, gp[edi]);
                this->store(0x2263a6u, gp[esp] + 0x18u, 4, 0xffffffffu);

                for (;;) {
                    gp[eax] = this->read(0x2263b4u, gp[esp] + 0x18u, 4);
                    gp[eax] = flags.increment(gp[eax], 4, false);
                    flags.minus(gp[eax], 0x20u, 4);
                    if (!flags.cf) break;

                    bool hit_bit = false;
                    for (;;) {
                        gp[edx] = 1u;
                        gp[ecx] = gp[eax];
                        gp[edx] = flags.shift(gp[edx], gp[ecx] & 0xffu, 4);
                        flags.minus(gp[edi], gp[edx], 4);
                        if (flags.cf) break;
                        flags.logic(gp[edi] & gp[edx], 4);
                        if (!flags.zf) {
                            hit_bit = true;
                            break;
                        }
                        gp[eax] = flags.increment(gp[eax], 4, false);
                        flags.minus(gp[eax], 0x20u, 4);
                        if (!flags.cf) break;
                    }
                    if (!hit_bit) break;

                    flags.logic(this->read(0x226404u, gp[esi] + gp[ebp] * 4u + 8u, 1) & 1u, 1);
                    this->store(0x226409u, gp[esp] + 0x18u, 4, gp[eax]);
                    if (!flags.zf) {
                        outcome = Outcome::immediate_upload;
                        this->push(0x22640fu, 0u);
                        gp[ecx] = gp[esi] + gp[ebp] * 4u + 0x10u;
                        this->push(0x226415u, gp[ecx]);
                        this->push(0x226416u, gp[eax]);
                        this->call(0x226417u, 0x22641cu, logic::kUploadRawTarget,
                                   [&](auto &v) { dispatch_fn(v, logic::kUploadRawTarget, 0x226417u); });
                    } else {
                        gp[edi] = this->read(0x22641eu, logic::globals::kDspStatePtr, 4);
                        gp[edi] = this->read(0x226424u, gp[edi], 4);
                        gp[edx] = this->read(0x226426u, gp[esi] + gp[ebp] * 4u + 0xeu, 2);
                        gp[ebx] = this->read(0x22642bu, gp[esi] + gp[ebp] * 4u + 0xcu, 2);
                        gp[ecx] = flags.shift(gp[eax], 5u, 4);
                        gp[ecx] = flags.plus(gp[ecx], gp[edi], 4);
                        this->store(0x226437u, gp[esp] + 0x10u, 4, gp[ecx]);
                        gp[ecx] = this->read(0x22643bu, gp[ecx] + 0x14u, 4);
                        gp[edi] = gp[ebx] + gp[edx];
                        gp[ecx] = flags.shift(gp[ecx], 2u, 4);
                        flags.minus(gp[edi], gp[ecx], 4);
                        if (!flags.cf && !flags.zf) {
                            outcome = Outcome::shadow_out_of_range;
                        } else {
                            gp[edi] = this->read(0x22644cu, gp[esp] + 0x10u, 4);
                            gp[edi] = this->read(0x226450u, gp[edi] + 0x10u, 4);
                            gp[edi] = flags.plus(gp[edi], gp[ebx], 4);
                            gp[esi] = gp[esi] + gp[ebp] * 4u + 0x10u;
                            gp[ecx] = gp[edx];
                            gp[ebx] = flags.logic(gp[ebx] ^ gp[ebx], 4);
                            const std::uint32_t delta = (this->s.other_flags & 0x400u) ? 0xffffffffu : 1u;
                            while (gp[ecx]) {
                                const auto lhs = this->read(0x22645du, gp[esi], 1);
                                const auto rhs = this->read(0x22645du, gp[edi], 1);
                                flags.minus(lhs, rhs, 1);
                                gp[esi] += delta;
                                gp[edi] += delta;
                                --gp[ecx];
                                if (!flags.zf) break;
                            }
                            gp[esi] = this->read(0x22645fu, gp[esp] + 0x2cu, 4);
                            if (flags.zf) {
                                outcome = Outcome::shadow_unchanged;
                            } else {
                                outcome = Outcome::shadow_delta_uploaded;
                                this->push(0x226469u, gp[ebx]);
                                this->push(0x22646au, gp[edx]);
                                gp[edx] = this->read(0x22646bu, logic::globals::kDspDeviceTablePtr, 4);
                                gp[ecx] = gp[esi] + gp[ebp] * 4u + 0x10u;
                                this->push(0x226475u, gp[ecx]);
                                gp[ecx] = this->read(0x226476u, gp[esi] + gp[ebp] * 4u + 0xcu, 2);
                                this->push(0x22647bu, gp[ecx]);
                                this->push(0x22647cu, gp[eax]);
                                gp[eax] = this->read(0x22647du, gp[edx] + logic::kDeviceContextOff, 4);
                                this->push(0x226483u, gp[eax]);
                                this->call(0x226484u, 0x226489u, logic::kUploadDeltaTarget,
                                           [&](auto &v) { dispatch_fn(v, logic::kUploadDeltaTarget, 0x226484u); });
                            }
                        }
                        gp[edi] = this->read(0x2263b0u, gp[esp] + 0x14u, 4);
                    }
                }

                gp[eax] = this->read(0x2263d7u, logic::globals::kDspStatePtr, 4);
                gp[ecx] = (gp[ecx] & 0xffff0000u) | (this->read(0x2263dcu, gp[esi] + gp[ebp] * 4u + 4u, 2) & 0xffffu);
                const auto merged = flags.logic(
                    this->read(0x2263e1u, gp[eax] + logic::kDirtyMaskOff, 2) | (gp[ecx] & 0xffffu), 2);
                this->store(0x2263e1u, gp[eax] + logic::kDirtyMaskOff, 2, merged);
                gp[eax] = this->read(0x2263e5u, gp[esp] + 0x24u, 4);
            }

            gp[edx] = this->read(0x2263e9u, gp[esi] + gp[ebp] * 4u + 0xeu, 2);
            gp[edx] = flags.plus(gp[edx], 0xfu, 4);
            gp[edx] = flags.right(gp[edx], 2u, 4, true);
            gp[ebp] = flags.plus(gp[ebp], gp[edx], 4);
            flags.minus(gp[ebp], gp[eax], 4);
            if (flags.sf == flags.of) break;
        }

        gp[edi] = this->pop(0x2263fau);
        gp[ebx] = this->pop(0x2263fbu);
        gp[ebp] = this->pop(0x2263fcu);
        gp[esi] = this->pop(0x2263fdu);
        gp[esp] = flags.plus(gp[esp], 0x18u, 4);
        this->ret(0x226401u, 4u);
        this->publish(0x226401u);
        return outcome;
    }

    void run() {
        const auto outcome = logic::object_loop_audio_commit_dsp_blocks::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch>
inline bool bridge(State &s, Reference reference, Dispatch dispatch_fn) {
    return run_owner(
        s, 0x226370u, 0x226401u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>{v, c, t, dispatch_fn}; });
}
} // namespace halo2::native_object_loop_audio_commit_dsp_blocks_detail
