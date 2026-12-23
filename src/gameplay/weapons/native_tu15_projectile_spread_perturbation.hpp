#pragma once

#include "gameplay/weapons/native_tu15_weapon_reload.hpp"

namespace halo2::native_tu15_projectile_spread_perturbation {
using native_tu15_weapon_reload::Frame;
using native_tu15_weapon_reload::short_word;
using namespace native_world_leaves_detail;
using physics_step_detail::add;
using physics_step_detail::ext;
using physics_step_detail::f;
using physics_step_detail::mul;
using physics_step_detail::sub;
using physics_step_detail::u;
using physics_step_detail::w;
using physics_world_runtime_detail::root;

inline constexpr std::uint32_t random_multiplier = 0x19660du, random_increment = 0x3c6ef35fu;
inline constexpr std::uint32_t random_directions = 0x44b8e8u, direction_count = 0x402u;
inline constexpr std::uint32_t unit = 0x46a0d0u, zero = 0x46a0e8u, axis_epsilon = 0x46a0ecu;
inline constexpr std::uint32_t unsigned_bias = 0x46a0c8u, sample_to_fraction = 0x46a160u;

// The object and LiveSupport callers observe instruction sites and C1.
// Death Cycle has a different C1 contract and can borrow the direction
// across consecutive reads. Share the calculation and its exact sites.
template<class State>
struct Observed : Frame<State> {
    void clear_rounding() { this->state.fp.status &= ~0x200u; }
    void publish_spill(std::uint32_t pc, std::uint32_t at, std::uint32_t value) {
        w(this->state.memory, this->state.observe, pc, at, 4, value);
    }
    static __m128 product_ss(__m128 a, __m128 b) { return _mm_mul_ss(a, b); }
    static __m128 sum_ss(__m128 a, __m128 b) { return _mm_add_ss(a, b); }
};

template<class State, class Spill, class Sin, class Cos, class Port = Observed<State>>
struct Spread : Port {
    Spill store_float;
    Sin sine;
    Cos cosine;
    decltype(State::xmm) &x = this->state.xmm;
    std::uint32_t &destination = this->gp[eax], &direction = this->gp[ecx], &lookup = this->gp[edx];
    std::uint32_t &word = this->gp[ebx], &stack = this->gp[esp], &sample = this->gp[esi], &rng = this->gp[edi];

    float load(std::uint32_t pc, std::uint32_t address) { return f(this->read(pc, address)); }
    __m128 scalar_at(std::uint32_t pc, std::uint32_t address) { return _mm_set_ss(load(pc, address)); }
    void push_float(std::uint32_t pc, std::uint32_t address) {
        this->state.fp.push(ext(load(pc, address)));
        this->clear_rounding();
    }
    void spill(std::uint32_t pc, std::uint32_t address, bool pop = true) {
        auto &fp = this->state.fp;
        this->at(pc);
        this->publish_spill(pc, address, store_float(fp.st(0), fp.status));
        if (pop) fp.pop();
    }

    void sample_reference() {
        auto &flags = this->flags;
        sample = this->read(0x148e39u, rng);
        this->at(0x148e3bu);
        sample = flags.product(sample, random_multiplier);
        this->at(0x148e41u);
        sample = flags.plus(sample, random_increment, 4);
        this->at(0x148e47u);
        lookup = sample;
        this->at(0x148e49u);
        lookup = flags.right(lookup, 16u, 4, false);
        this->at(0x148e4cu);
        lookup = flags.product(lookup, direction_count);
        this->at(0x148e52u);
        lookup = flags.right(lookup, 16u, 4, false);
        this->at(0x148e55u);
        lookup = std::uint32_t(std::int32_t(short_word(lookup)));
        this->store(0x148e58u, rng, 4, sample);
        this->at(0x148e5au);
        lookup *= 3u;
        this->at(0x148e5du);
        lookup = random_directions + lookup * 4u;
        word = this->read(0x148e64u, lookup);
        this->store(0x148e66u, stack + 0x18u, 4, word);
        word = this->read(0x148e6au, lookup + 4u);
        lookup = this->read(0x148e6du, lookup + 8u);
        this->store(0x148e70u, stack + 0x20u, 4, lookup);
        this->store(0x148e74u, stack + 0x1cu, 4, word);
    }

    struct CrossSites {
        std::uint32_t first_ref, first_direction, second_ref, second_direction, difference, result;
    };

    // One component of direction × reference. Preserve the two x87
    // products and the explicit single-precision publication of each lane.
    void cross(CrossSites sites, unsigned first, unsigned second, unsigned to, bool pop = true) {
        auto &fp = this->state.fp;
        push_float(sites.first_ref, stack + 0x18u + second * 4u);
        fp.st(0) = mul(fp.st(0), ext(load(sites.first_direction, direction + first * 4u)));
        push_float(sites.second_ref, stack + 0x18u + first * 4u);
        fp.st(0) = mul(fp.st(0), ext(load(sites.second_direction, direction + second * 4u)));
        this->at(sites.difference);
        fp.st(1) = sub(fp.st(1), fp.st(0));
        fp.pop();
        spill(sites.result, stack + 0xcu + to * 4u, pop);
    }

    bool normalize_axis() {
        auto &fp = this->state.fp;
        auto &flags = this->flags;
        constexpr CrossSites first{0x148e78u,0x148e7cu,0x148e7fu,0x148e83u,0x148e86u,0x148e88u};
        constexpr CrossSites second{0x148e8cu,0x148e90u,0x148e93u,0x148e97u,0x148e99u,0x148e9bu};
        constexpr CrossSites third{0x148e9fu,0x148ea3u,0x148ea5u,0x148ea9u,0x148eacu,0x148eaeu};
        cross(first, 1u, 2u, 0u);
        cross(second, 2u, 0u, 1u);
        cross(third, 0u, 1u, 2u, false);

        // The third component is still extended for the first product.
        fp.st(0) = mul(fp.st(0), ext(load(0x148eb2u, stack + 0x14u)));
        push_float(0x148eb6u, stack + 0x10u);
        fp.st(0) = mul(fp.st(0), ext(load(0x148ebau, stack + 0x10u)));
        this->at(0x148ebeu);
        fp.st(1) = add(fp.st(1), fp.st(0));
        fp.pop();
        push_float(0x148ec0u, stack + 0xcu);
        fp.st(0) = mul(fp.st(0), ext(load(0x148ec4u, stack + 0xcu)));
        this->at(0x148ec8u);
        fp.st(1) = add(fp.st(1), fp.st(0));
        fp.pop();
        this->at(0x148ecau);
        fp.st(0) = root(fp.st(0));
        spill(0x148eccu, stack + 8u, false);
        this->at(0x148ed0u);
        fp.st(0) = std::fabs(fp.st(0));
        this->clear_rounding();
        push_float(0x148ed2u, axis_epsilon);
        this->at(0x148ed8u);
        this->state.compare_and_pop(fp.st(1));
        this->at(0x148edau);
        this->clear_rounding();
        fp.pop();
        this->at(0x148edcu);
        if (!flags.cf && !flags.zf) return false;

        x[4] = scalar_at(0x148ee2u, unit);
        x[5] = scalar_at(0x148eeau, stack + 8u);
        flags.scalar_compare(x[5], scalar_at(0x148ef0u, zero), false);
        x[1] = scalar_at(0x148ef7u, stack + 0xcu);
        x[2] = scalar_at(0x148efdu, stack + 0x10u);
        x[3] = scalar_at(0x148f03u, stack + 0x14u);
        this->at(0x148f09u);
        x[0] = x[4];
        this->at(0x148f0cu);
        x[0] = _mm_div_ss(x[0], x[5]);
        this->at(0x148f10u);
        x[1] = this->product_ss(x[1], x[0]);
        this->at(0x148f14u);
        x[2] = this->product_ss(x[2], x[0]);
        this->at(0x148f18u);
        x[3] = this->product_ss(x[3], x[0]);
        this->at(0x148f1cu);
        return !flags.cf && !flags.zf;
    }

    void sample_angle_fraction() {
        auto &fp = this->state.fp;
        auto &flags = this->flags;
        this->at(0x148f22u);
        sample = flags.product(sample, random_multiplier);
        this->at(0x148f28u);
        direction = sample + random_increment;
        this->store(0x148f2eu, rng, 4, direction);
        this->at(0x148f30u);
        direction = flags.right(direction, 16u, 4, false);
        this->at(0x148f33u);
        flags.logic(direction, 4);
        this->store(0x148f35u, stack + 8u, 4, direction);
        fp.push(static_cast<long double>(std::bit_cast<std::int32_t>(this->read(0x148f39u, stack + 8u))));
        this->clear_rounding();
        this->at(0x148f3du);
        if (flags.sf != flags.of) fp.st(0) = add(fp.st(0), ext(load(0x148f3fu, unsigned_bias)));
        fp.st(0) = mul(fp.st(0), ext(load(0x148f45u, sample_to_fraction)));
    }

    // Rotate by the sampled angle around the normalized cross product. The
    // direction, dot and cross terms keep their original scalar lane order.
    void rotate() {
        auto &fp = this->state.fp;
        auto &dot = x[0], &axis_x = x[1], &axis_y = x[2], &axis_z = x[3];
        auto &cross_y = x[4], &cross_z = x[5], &cos_or_cross_x = x[6], &out_x = x[7];
        dot = scalar_at(0x148f4bu, destination + 8u);
        push_float(0x148f50u, stack + 0x2cu);
        cross_z = scalar_at(0x148f54u, destination + 4u);
        fp.st(0) = sub(fp.st(0), ext(load(0x148f59u, stack + 0x28u)));
        out_x = scalar_at(0x148f5du, destination + 4u);
        this->at(0x148f62u); cross_z = this->product_ss(cross_z, axis_y);
        this->at(0x148f66u); fp.st(1) = mul(fp.st(1), fp.st(0)); fp.pop();
        this->at(0x148f68u); dot = this->product_ss(dot, axis_z);
        this->at(0x148f6cu); dot = this->sum_ss(dot, cross_z);
        fp.st(0) = add(fp.st(0), ext(load(0x148f70u, stack + 0x28u)));
        cross_z = scalar_at(0x148f74u, destination);
        this->at(0x148f78u); cross_z = this->product_ss(cross_z, axis_x);
        this->at(0x148f7cu); dot = this->sum_ss(dot, cross_z);

        this->at(0x148f80u); fp.push(fp.st(0)); this->clear_rounding();
        this->at(0x148f82u);
        std::uint16_t status;
        fp.st(0) = sine(fp.st(0), status);
        fp.status = (fp.status & ~0x600u) | (status & 0x600u);
        this->at(0x148f84u); out_x = this->product_ss(out_x, axis_x);
        this->at(0x148f88u); cross_z = axis_z;
        cross_z = this->product_ss(cross_z, scalar_at(0x148f8bu, destination));
        spill(0x148f8fu, stack + 0x2cu);
        this->at(0x148f93u);
        fp.st(0) = cosine(fp.st(0), status);
        fp.status = (fp.status & ~0x600u) | (status & 0x600u);
        spill(0x148f95u, stack + 0x28u);

        cos_or_cross_x = scalar_at(0x148f99u, stack + 0x28u);
        this->at(0x148f9fu); cross_y = _mm_sub_ss(cross_y, cos_or_cross_x);
        this->at(0x148fa3u); dot = this->product_ss(dot, cross_y);
        cross_y = scalar_at(0x148fa7u, destination + 8u);
        this->at(0x148facu); cross_y = this->product_ss(cross_y, axis_x);
        this->at(0x148fb0u); cross_y = _mm_sub_ss(cross_y, cross_z);
        cross_z = scalar_at(0x148fb4u, destination);
        this->at(0x148fb8u); cross_z = this->product_ss(cross_z, axis_y);
        this->at(0x148fbcu); cross_z = _mm_sub_ss(cross_z, out_x);
        out_x = scalar_at(0x148fc0u, destination);
        this->at(0x148fc4u); out_x = this->product_ss(out_x, cos_or_cross_x);
        cos_or_cross_x = scalar_at(0x148fc8u, destination + 4u);
        this->at(0x148fcdu); axis_x = this->product_ss(axis_x, dot);
        this->at(0x148fd1u); out_x = this->sum_ss(out_x, axis_x);
        axis_x = scalar_at(0x148fd5u, destination + 8u);
        this->at(0x148fdau); axis_x = this->product_ss(axis_x, axis_y);
        this->at(0x148fdeu); cos_or_cross_x = this->product_ss(cos_or_cross_x, axis_z);
        this->at(0x148fe2u); cos_or_cross_x = _mm_sub_ss(cos_or_cross_x, axis_x);
        axis_x = scalar_at(0x148fe6u, stack + 0x2cu);
        this->at(0x148fecu); cos_or_cross_x = this->product_ss(cos_or_cross_x, axis_x);
        this->at(0x148ff0u); out_x = _mm_sub_ss(out_x, cos_or_cross_x);
        cos_or_cross_x = scalar_at(0x148ff4u, stack + 0x28u);
        this->store(0x148ffau, destination, 4, u(_mm_cvtss_f32(out_x)));

        auto &out_y = x[7], &out_z = x[2];
        out_y = scalar_at(0x148ffeu, destination + 4u);
        this->at(0x149003u); axis_y = this->product_ss(axis_y, dot);
        this->at(0x149007u); out_y = this->product_ss(out_y, cos_or_cross_x);
        this->at(0x14900bu); out_y = this->sum_ss(out_y, axis_y);
        out_z = scalar_at(0x14900fu, destination + 8u);
        this->at(0x149014u); out_z = this->product_ss(out_z, cos_or_cross_x);
        this->at(0x149018u); axis_z = this->product_ss(axis_z, dot);
        this->at(0x14901cu); cross_y = this->product_ss(cross_y, axis_x);
        this->at(0x149020u); out_z = this->sum_ss(out_z, axis_z);
        this->at(0x149024u); cross_z = this->product_ss(cross_z, axis_x);
        this->at(0x149028u); out_y = _mm_sub_ss(out_y, cross_y);
        this->at(0x14902cu); out_z = _mm_sub_ss(out_z, cross_z);
        this->store(0x149030u, destination + 4u, 4, u(_mm_cvtss_f32(out_y)));
        this->store(0x149035u, destination + 8u, 4, u(_mm_cvtss_f32(out_z)));
    }

    void run() {
        this->at(0x148e20u);
        stack = this->flags.minus(stack, 0x1cu, 4);
        this->push(0x148e23u, word);
        this->push(0x148e24u, sample);
        this->at(0x148e25u);
        lookup = direction;
        word = this->read(0x148e27u, lookup);
        this->at(0x148e29u);
        sample = destination;
        this->store(0x148e2bu, sample, 4, word);
        word = this->read(0x148e2du, lookup + 4u);
        this->store(0x148e30u, sample + 4u, 4, word);
        lookup = this->read(0x148e33u, lookup + 8u);
        this->store(0x148e36u, sample + 8u, 4, lookup);
        sample_reference();
        if (normalize_axis()) {
            sample_angle_fraction();
            rotate();
        }
        this->pop(0x14903au, esi);
        this->pop(0x14903bu, ebx);
        this->at(0x14903cu);
        stack = this->flags.plus(stack, 0x1cu, 4);
        this->finish(0x14903fu, 8u);
    }
};

template<class State, class Spill, class Sin, class Cos>
void perturb(State &state, Spill spill_float, Sin sine, Cos cosine) {
    Spread<State, Spill, Sin, Cos>{{{state}},spill_float,sine,cosine}.run();
}

} // namespace halo2::native_tu15_projectile_spread_perturbation
