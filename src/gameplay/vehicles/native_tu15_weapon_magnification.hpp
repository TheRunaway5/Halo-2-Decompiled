#pragma once

#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/vehicles/native_tu15_weapon_magnification_systems.hpp"
#include "physics/runtime/native_tu15_live_support_systems.hpp"
#include "physics/runtime/physics_solver_internal.hpp"
#include <bit>

namespace halo2::native_weapon_magnification_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = native_weapon_magnification;
namespace fp_math = physics_step_detail;
using logic::Access;
using logic::Local;

enum Branch : unsigned {
    negative_level, unavailable_level, single_level, multiple_levels,
    minimum_positive, minimum_default, maximum_positive, maximum_default, branch_count
};
inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{};
    return value;
}

inline __m128 scalar(std::uint32_t word) { return _mm_set_ss(fp_math::f(word)); }
inline std::uint32_t word(__m128 value) { return fp_math::u(_mm_cvtss_f32(value)); }
inline std::int32_t signed_word(std::uint32_t value) {
    return std::bit_cast<std::int16_t>(std::uint16_t(value));
}

template<class State, class Power, bool PublishInstructions=false, bool LiteralCallbacks=true>
struct Adapter : Port<State,PublishInstructions,LiteralCallbacks> {
    Power &power;
    bool single{};
    bool use_minimum{};

    Adapter(State &s, std::uint32_t *cursor, Trace<State> *trace, Power &child)
        : Port<State,PublishInstructions,LiteralCallbacks>(s, cursor, trace, {}), power(child) {}

    void observe_instruction(std::uint32_t pc) {
        if constexpr(PublishInstructions)this->at(pc);
    }

    std::uint32_t local(Local slot) const { return this->gp[esp] + std::uint32_t(slot); }
    std::uint32_t instruction(Access access, std::uint32_t) {
        auto &gp = this->gp;
        using enum Access;
        switch (access) {
        case objects: return 0x106160u;
        case headers: return 0x106166u;
        case one: return 0x106169u;
        case weapon:
            observe_instruction(0x106171u);gp[eax]=this->flags.logic(gp[eax]&logic::layout::handle_mask,4);
            observe_instruction(0x106176u);gp[eax]*=3u;
            return 0x106179u;
        case tag: return 0x10617du;
        case definitions: return 0x10617fu;
        case definition:
            observe_instruction(0x106184u);gp[edx]=this->flags.logic(gp[edx]&logic::layout::handle_mask,4);
            observe_instruction(0x10618au);gp[edx]=this->flags.shift(gp[edx],4u,4);
            return 0x10618du;
        case level_count: return 0x10619du;
        case store_fraction: return single ? 0x1061cdu : 0x1061c5u;
        case minimum: return 0x1061d3u;
        case store_minimum: return use_minimum ? 0x1061e0u : 0x1061e7u;
        case maximum: return 0x1061ecu;
        case store_maximum: return 0x1061fcu;
        case ratio_maximum: return 0x106202u;
        case ratio_minimum: return 0x106206u;
        case ratio_fraction: return 0x106209u;
        case result_minimum: return 0x106212u;
        case result: return 0x106219u;
        }
        return 0;
    }
    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        auto &x = this->s.xmm;
        using enum Access;
        switch (access) {
        case objects:
        case headers:
        case tag: gp[edx] = value; break;
        case one:
        case result: x[0] = scalar(value); break;
        case weapon:
        case definitions:
        case definition: gp[eax] = value; break;
        case level_count: gp[edx] = (gp[edx] & 0xffff0000u) | value; break;
        case minimum:
        case maximum: x[2] = scalar(value); break;
        default: break;
        }
    }
    void stored(Access access, std::uint32_t, std::uint32_t) {
        if constexpr(PublishInstructions) {
            if(access==Access::store_fraction && !single)observe_instruction(0x1061cbu);
            if(access==Access::store_minimum && use_minimum)observe_instruction(0x1061e5u);
        }
    }

    void reserve_locals() {
        observe_instruction(0x106191u);
        this->gp[esp] = this->flags.minus(this->gp[esp], 12u, 4);
    }
    bool level_is_negative(std::uint32_t level) {
        observe_instruction(0x106194u);
        this->flags.logic(level, 2);
        observe_instruction(0x106197u);
        if (this->flags.sf) this->reached(negative_level);
        return this->flags.sf;
    }
    bool level_is_available(std::uint32_t level, std::uint32_t count) {
        observe_instruction(0x1061a4u);
        this->flags.minus(level, count, 2);
        observe_instruction(0x1061a7u);
        const bool valid = this->flags.sf != this->flags.of;
        if (!valid) this->reached(unavailable_level);
        return valid;
    }
    std::uint32_t fraction(std::uint32_t level, std::uint32_t count) {
        auto &x = this->s.xmm;
        observe_instruction(0x1061a9u);
        this->flags.minus(count, 1u, 2);
        observe_instruction(0x1061adu);
        x[1] = _mm_setzero_ps();
        observe_instruction(0x1061b0u);
        single = this->flags.zf || this->flags.sf != this->flags.of;
        this->reached(single ? single_level : multiple_levels);
        if (single) return 0;
        auto &gp = this->gp;
        observe_instruction(0x1061b2u);
        gp[edx] = std::uint32_t(signed_word(count));
        observe_instruction(0x1061b5u);
        gp[ecx] = std::uint32_t(signed_word(level));
        observe_instruction(0x1061b8u);
        gp[edx] = this->flags.increment(gp[edx], 4, true);
        observe_instruction(0x1061b9u);
        x[2] = _mm_cvtsi32_ss(x[2], signed_word(level));
        observe_instruction(0x1061bdu);
        x[3] = _mm_cvtsi32_ss(x[3], fp_math::si(gp[edx]));
        observe_instruction(0x1061c1u);
        x[2] = _mm_div_ss(x[2], x[3]);
        return word(x[2]);
    }
    bool endpoint_is_positive(std::uint32_t compare_site) {
        const auto &x = this->s.xmm;
        observe_instruction(compare_site);
        this->flags.scalar_compare(x[2], x[1], false);
        observe_instruction(compare_site+3u);
        return !this->flags.cf && !this->flags.zf;
    }
    bool minimum_is_positive() {
        use_minimum = endpoint_is_positive(0x1061dbu);
        this->reached(use_minimum ? minimum_positive : minimum_default);
        return use_minimum;
    }
    std::uint32_t maximum_or_default(std::uint32_t maximum, std::uint32_t default_scale) {
        const bool use_maximum = endpoint_is_positive(0x1061f4u);
        this->reached(use_maximum ? maximum_positive : maximum_default);
        if (use_maximum) {
            observe_instruction(0x1061f9u);
            this->s.xmm[0] = this->s.xmm[2];
        }
        return use_maximum ? maximum : default_scale;
    }

    void push_float(std::uint32_t value) { this->s.fp.push(fp_math::ext(fp_math::f(value))); }
    void divide_by(std::uint32_t minimum) {
        auto &top = this->s.fp.st(0);
        top = physics_solver_detail::divide(top, fp_math::ext(fp_math::f(minimum)));
    }
    void raise_ratio() { this->call(0x10620du, 0x106212u, 0x37cde8u, power); }
    void multiply_by(std::uint32_t minimum) {
        auto &top = this->s.fp.st(0);
        top = fp_math::mul(top, fp_math::ext(fp_math::f(minimum)));
    }
    std::uint32_t round_result() {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        auto &fp = this->s.fp;
        const auto rounded = native_live_support::x87::store_single(fp.st(0));
        fp.status = (fp.status & ~0x200u) | (rounded.rounded_up ? 0x200u : 0u);
        return std::uint32_t(rounded.bits);
#else
        throw std::runtime_error("Required TU1.5 FSTP32 backend unavailable");
#endif
    }
    void spill_result() {
        constexpr std::uint32_t site=0x106215u;
        this->at(site);
        const auto rounded=round_result();
        if constexpr(PublishInstructions)
            fp_math::w(this->s.memory,this->s.observe,site,local(Local::fraction),4u,rounded);
        else
            this->store(site,local(Local::fraction),4u,rounded);
        this->s.fp.pop();
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::compute(memory, *this, this->gp[eax], this->gp[ecx] & 0xffffu);
        observe_instruction(0x10621fu);
        this->gp[esp] = this->flags.plus(this->gp[esp], 12u, 4);
        this->ret(0x106222u, 0);
        this->publish(0x106222u);
    }
};

template<bool LiteralCallbacks=true,class State,class Power> void run_native(State &s,Power power) {
    Adapter<State,Power,true,LiteralCallbacks>{s,nullptr,nullptr,power}.run();
}

// The power helper consumes ST(0) and ST(1), leaving its result on ST(0).
// Keep that call on its original route and spill the result with source rounding.
template<class State, class Reference, class Power>
bool bridge(State &s, Reference reference, Power power) {
    static const bool use_reference = native_small_queries_detail::flag("HALO2_REFERENCE_WEAPON_MAGNIFICATION");
    static const bool verify = native_small_queries_detail::flag("HALO2_VERIFY_WEAPON_MAGNIFICATION");
    static VerifySummary summary{"Weapon magnification"};
    return run_owner(s, 0x106160u, 0x106222u, use_reference, verify, coverage(), summary, reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Power>(v, c, t, power); });
}
} // namespace halo2::native_weapon_magnification_detail
