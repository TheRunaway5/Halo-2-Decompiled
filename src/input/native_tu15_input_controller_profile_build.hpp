#pragma once
// Boundary adapter for input controller profile builder, 193A4C
// (native_tu15_input_controller_profile_build_systems.hpp).
// ABI: EAX = controller_index -> builds and copies 0x1C-byte profile to
// 0x52D4A8 + controller_index * 0x1C, RET 0.
// HALO2_REFERENCE_INPUT_CONTROLLER_PROFILE_BUILD=1 restores the translated body.
// HALO2_VERIFY_INPUT_CONTROLLER_PROFILE_BUILD=1 records the native run and replays
// the unmodified translated body against it.
#include "input/native_tu15_input_controller_profile_build_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <utility>
#include <xmmintrin.h>

namespace halo2::native_input_controller_profile_build_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_input_controller_profile_build;
using Access = logic::input_controller_profile_build::Access;
using Outcome = logic::input_controller_profile_build::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_INPUT_CONTROLLER_PROFILE_BUILD"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_INPUT_CONTROLLER_PROFILE_BUILD"); return v; }
enum Branch : unsigned {
    layout_default,
    layout_case_1,
    layout_case_2,
    layout_case_3,
    branch_count,
};
static_assert(unsigned(Outcome::layout_case_3) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Input controller profile build"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x193a6du, 0x193a9fu, 0x193aabu, 0x193ab0u, 0x193ab9u,
    0x193abeu, 0x193ac5u, 0x193ad1u, 0x193ad5u,
    0x193ae5u, 0x193ae9u, 0x193aeeu, 0x193af2u, 0x193af7u, 0x193afau,
    0x193afeu, 0x193b05u, 0x193b08u, 0x193b18u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::local_flight_write) + 1u);

template<class State, class Route, bool PublishInstructions = false>
struct Adapter : Port<State, PublishInstructions> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State, PublishInstructions>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t ebp_off(std::int32_t d) const { return this->gp[ebp] + std::uint32_t(d); }
    std::uint32_t xmm0_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0])); }
    void set_xmm0(std::uint32_t b) { this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(b)); }
    std::uint8_t cl_val() const { return std::uint8_t(this->gp[ecx] & 0xffu); }
    std::uint8_t bl_val() const { return std::uint8_t(this->gp[ebx] & 0xffu); }

    std::uint32_t prologue_and_call_init(std::uint32_t fbytes, std::uint32_t stride, std::uint32_t base, std::uint32_t target) {
        this->push(0x193a4cu, this->gp[ebp]);
        this->at(0x193a4du);
        this->gp[ebp] = this->gp[esp];
        this->at(0x193a4fu);
        this->gp[esp] = this->flags.minus(this->gp[esp], fbytes, 4);
        this->push(0x193a52u, this->gp[ebx]);
        this->push(0x193a53u, this->gp[esi]);
        this->push(0x193a54u, this->gp[edi]);
        this->at(0x193a55u);
        this->gp[edi] = this->gp[eax];
        this->at(0x193a57u);
        this->gp[esi] = this->gp[edi];
        this->at(0x193a59u);
        this->gp[esi] = this->flags.product(this->gp[esi], stride);
        this->at(0x193a5fu);
        this->gp[eax] = this->gp[ebp] - 0x1cu;
        this->at(0x193a62u);
        this->gp[esi] = this->flags.plus(this->gp[esi], base, 4);
        this->call_routed(route, 0x193a68u, 0x193a6du, target);
        return this->gp[esi];
    }
    std::pair<std::uint32_t, std::uint32_t> clamp_sensitivities(std::uint8_t raw, std::uint32_t max_v) {
        this->gp[eax] = (this->gp[eax] & ~0xffu) | raw;
        this->at(0x193a70u);
        this->gp[ebx] = this->flags.logic(this->gp[ebx] ^ this->gp[ebx], 4);
        this->at(0x193a72u);
        this->gp[ebx] = this->flags.increment(this->gp[ebx], 4, false);
        this->at(0x193a73u);
        this->flags.minus(raw, std::uint8_t(this->gp[ebx] & 0xffu), 1);
        this->push(0x193a75u, max_v);
        this->gp[edx] = this->pop(0x193a77u);
        this->at(0x193a78u);
        if (this->flags.cf) {
            this->at(0x193a7au);
            this->gp[ecx] = this->gp[ebx];
            this->at(0x193a7cu);
        } else {
            this->at(0x193a7eu);
            this->flags.minus(raw, std::uint8_t(this->gp[edx] & 0xffu), 1);
            this->at(0x193a80u);
            this->gp[ecx] = this->gp[edx];
            this->at(0x193a82u);
            if (this->flags.cf || this->flags.zf) {
                this->at(0x193a84u);
                this->gp[ecx] = raw;
            }
        }
        this->at(0x193a87u);
        this->gp[ecx] = this->flags.increment(this->gp[ecx], 4, true);

        this->at(0x193a88u);
        this->flags.minus(raw, std::uint8_t(this->gp[ebx] & 0xffu), 1);
        this->at(0x193a8au);
        if (this->flags.cf) {
            this->at(0x193a8cu);
            this->gp[eax] = this->gp[ebx];
            this->at(0x193a8eu);
        } else {
            this->at(0x193a90u);
            this->flags.minus(raw, std::uint8_t(this->gp[edx] & 0xffu), 1);
            this->at(0x193a92u);
            if (!this->flags.cf && !this->flags.zf) {
                this->at(0x193a94u);
                this->gp[eax] = this->gp[edx];
                this->at(0x193a96u);
            } else {
                this->at(0x193a98u);
                this->gp[eax] = raw;
            }
        }
        this->at(0x193a9bu);
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, true);
        this->at(0x193a9cu);
        this->gp[ecx] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(this->gp[ecx] & 0xffffu))));
        const std::uint32_t pitch_i = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(this->gp[eax] & 0xffffu))));
        return {this->gp[ecx], pitch_i};
    }
    void set_xmm0_and_sext_eax(std::uint32_t yaw_bits) {
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(yaw_bits));
        this->at(0x193aa8u);
        this->gp[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(this->gp[eax] & 0xffffu))));
    }
    bool cmp_preset_gt(std::uint8_t preset, std::uint8_t max_p) {
        this->gp[eax] = (this->gp[eax] & ~0xffu) | preset;
        this->at(0x193abcu);
        this->flags.minus(preset, max_p, 1);
        return !this->flags.cf && !this->flags.zf;
    }
    std::uint16_t zero_extend_al_to_ax() {
        this->at(0x193acdu);
        const std::uint16_t v = std::uint16_t(this->gp[eax] & 0xffu);
        this->gp[eax] = (this->gp[eax] & ~0xffffu) | v;
        return v;
    }
    unsigned classify_stick_layout(std::uint8_t layout, std::uint32_t dwords) {
        this->gp[eax] = layout;
        this->at(0x193ad9u);
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, true);
        this->push(0x193adau, dwords);
        this->gp[ecx] = this->pop(0x193adcu);
        this->at(0x193addu);
        if (this->flags.zf) return 1u;
        this->at(0x193adfu);
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, true);
        this->at(0x193ae0u);
        if (this->flags.zf) return 2u;
        this->at(0x193ae2u);
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, true);
        this->at(0x193ae3u);
        if (this->flags.zf) return 3u;
        return 0u;
    }
    std::uint8_t mul_dst_and_mask_invert(std::uint8_t fl8, std::uint32_t dst_stride) {
        this->gp[eax] = (this->gp[eax] & ~0xffu) | fl8;
        this->at(0x193b00u);
        this->gp[edi] = this->flags.product(this->gp[edi], dst_stride);
        this->at(0x193b03u);
        const std::uint8_t m = std::uint8_t(this->flags.logic(fl8 & std::uint8_t(this->gp[ebx] & 0xffu), 1) & 0xffu);
        this->gp[eax] = (this->gp[eax] & ~0xffu) | m;
        return m;
    }
    std::uint8_t extract_flight_and_prep_copy(std::uint32_t fl32, std::uint32_t dst_base) {
        this->at(0x193b0au);
        this->gp[eax] = this->flags.right(fl32, 2u, 4, false);
        this->at(0x193b0du);
        const std::uint8_t m = std::uint8_t(this->flags.logic((this->gp[eax] & 0xffu) & (this->gp[ebx] & 0xffu), 1) & 0xffu);
        this->gp[eax] = (this->gp[eax] & ~0xffu) | m;
        this->at(0x193b0fu);
        this->gp[edi] = this->flags.plus(this->gp[edi], dst_base, 4);
        this->at(0x193b15u);
        this->gp[esi] = this->gp[ebp] - 0x1cu;
        return m;
    }
    void rep_movsd_and_finish() {
        const std::uint32_t delta = (this->s.other_flags & 1024u) ? 4294967292u : 4u;
        while (this->gp[ecx]) {
            const std::uint32_t x = this->read(0x193b1bu, this->gp[esi], 4);
            if constexpr (PublishInstructions)
                physics_step_detail::w(this->s.memory, this->s.observe, 0x193b1bu, this->gp[edi], 4, x);
            else
                this->store(0x193b1bu, this->gp[edi], 4, x);
            this->gp[esi] += delta;
            this->gp[edi] += delta;
            --this->gp[ecx];
        }
        this->gp[edi] = this->pop(0x193b1du);
        this->gp[esi] = this->pop(0x193b1eu);
        this->gp[ebx] = this->pop(0x193b1fu);
        if constexpr (PublishInstructions) {
            this->at(0x193b20u);
            this->gp[esp] = this->gp[ebp];
            this->gp[ebp] = this->s.pop();
        } else {
            this->gp[esp] = this->gp[ebp];
            this->gp[ebp] = this->pop(0x193b20u);
        }
        this->ret(0x193b21u, 0u);
        this->publish(0x193b21u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        if (a == Access::flags_full_read)
            this->gp[eax] = value;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::input_controller_profile_build::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Route>
void run_native(State &s, Route route) {
    Adapter<State, Route, true> owner(s, nullptr, nullptr, route);
    owner.run();
}

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x193a4cu, 0x193b21u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_input_controller_profile_build_detail
