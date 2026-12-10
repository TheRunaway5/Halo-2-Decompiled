#pragma once

#include "physics/runtime/native_tu15_codec_format_four_math.hpp"
#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_tu15_melee_impact {

enum class Provider : std::uint32_t {
    origin = 0xcd4a0u,
    perpendicular = 0x11f9c0u,
    normalize = 0x30bd0u,
    ray = 0x16c620u,
};

template<class State>
class MeleeImpact {
public:
    explicit MeleeImpact(State &state) : state_(state) {}

    template<class Dispatch>
    bool begin(Dispatch dispatch) {
        enter_frame();
        const bool armed = gp()[0] != none;
        initialize_candidate();
        mark(0xd1974u);
        if (!armed) return false;

        select_weapon_definition();
        address(0xd19aau, 0, gp()[4] + 0xf8u);
        save(0xd19b1u, 0x24u, none);
        call(dispatch, 0xd19b9u, Provider::origin, 0xd19beu);
        address(0xd19beu, 7, gp()[3] + forward_offset);
        address(0xd19c4u, 0, gp()[4] + 0x3cu);
        address(0xd19c8u, 1, gp()[7]);
        call(dispatch, 0xd19cau, Provider::perpendicular, 0xd19cfu);
        call(dispatch, 0xd19cfu, Provider::normalize, 0xd19d4u);
        build_grid_basis();
        mark(0xd1a97u);
        return true;
    }

    template<class Dispatch>
    void cast(Dispatch dispatch) {
        load(0xd1ac0u, 2, gp()[4] + unit_argument);
        mark(0xd1ac7u);
        x()[0] = _mm_cvtsi32_ss(x()[0], physics_step_detail::si(gp()[0]));
        copy(0xd1acbu, 2, 1);
        scale_word(0xd1aceu, 2, gp()[4] + 0x3cu);
        copy(0xd1ad4u, 3, 0);
        scale_word(0xd1ad7u, 3, gp()[4] + 0x30u);
        add(0xd1addu, 2, 3);
        load_scalar(0xd1ae1u, 3, gp()[7]);
        scale_word(0xd1ae5u, 3, gp()[6] + reach_offset);
        add(0xd1aedu, 2, 3);

        address(0xd1af1u, 1, gp()[4] + 0x9cu);
        push(0xd1af8u, gp()[1]);
        mark(0xd1af9u);
        gp()[5] = flags().logic(none, 4);
        push(0xd1afcu, gp()[5]);
        save_scalar(0xd1afdu, 0x98u, 2);

        copy(0xd1b06u, 2, 0);
        scale_word(0xd1b09u, 2, gp()[4] + 0x3cu);
        scale_word(0xd1b0fu, 0, gp()[4] + 0x40u);
        copy(0xd1b15u, 3, 1);
        scale_word(0xd1b18u, 3, gp()[4] + 0x48u);
        scale_word(0xd1b1eu, 1, gp()[4] + 0x4cu);
        push(0xd1b24u, gp()[2]);
        address(0xd1b25u, 0, gp()[4] + 0x9cu);
        add(0xd1b2cu, 2, 3);
        load_scalar(0xd1b30u, 3, gp()[3] + forward_offset + 4u);
        scale_word(0xd1b38u, 3, gp()[6] + reach_offset);
        add(0xd1b40u, 0, 1);
        load_scalar(0xd1b44u, 1, gp()[3] + forward_offset + 8u);
        scale_word(0xd1b4cu, 1, gp()[6] + reach_offset);
        push(0xd1b54u, gp()[0]);
        address(0xd1b55u, 1, gp()[4] + 0x108u);
        push(0xd1b5cu, gp()[1]);
        add(0xd1b5du, 2, 3);
        add(0xd1b61u, 0, 1);
        push(0xd1b65u, melee_ray_flags);
        save(0xd1b6au, 0xd8u, gp()[5], 2);
        save_scalar(0xd1b72u, 0xacu, 2);
        save_scalar(0xd1b7bu, 0xb0u, 0);
        call(dispatch, 0xd1b84u, Provider::ray, 0xd1b89u);
    }

private:
    static constexpr std::uint32_t none = 0xffffffffu;
    static constexpr std::uint32_t tag_rows = 0x4f0414u;
    static constexpr std::uint32_t object_rows = 0x4ecbd0u;
    static constexpr std::uint32_t forward_offset = 0x168u;
    static constexpr std::uint32_t reach_offset = 0x1b8u;
    static constexpr std::uint32_t unit_argument = 0x190u;
    static constexpr std::uint32_t melee_ray_flags = 0x2480000fu;
    State &state_;

    auto &gp() { return state_.gp; }
    auto &flags() { return state_.flags; }
    auto &x() { return state_.xmm; }
    void mark(std::uint32_t pc) { state_.instruction_literal(pc); }
    static std::uint32_t signed_byte(std::uint32_t value) {
        return std::uint32_t(std::int32_t(std::int8_t(value)));
    }
    std::uint32_t read(std::uint32_t address, unsigned width = 4) {
        return physics_step_detail::r(state_.memory, address, width);
    }
    void address(std::uint32_t pc, unsigned destination, std::uint32_t value) {
        mark(pc);
        gp()[destination] = value;
    }
    void load(std::uint32_t pc, unsigned destination, std::uint32_t location) {
        mark(pc);
        gp()[destination] = read(location);
    }
    void save(std::uint32_t pc, std::uint32_t offset, std::uint32_t value, unsigned width = 4) {
        mark(pc);
        physics_step_detail::w(state_.memory, state_.observe, pc, gp()[4] + offset, width, value);
    }
    void push(std::uint32_t pc, std::uint32_t value) {
        mark(pc);
        state_.push(pc, value);
    }
    template<class Dispatch>
    void call(Dispatch &dispatch, std::uint32_t pc, Provider target, std::uint32_t resume) {
        push(pc, resume);
        dispatch(state_, target, pc);
    }
    __m128 scalar(std::uint32_t address) {
        return _mm_set_ss(physics_step_detail::f(read(address)));
    }
    void load_scalar(std::uint32_t pc, unsigned destination, std::uint32_t address) {
        mark(pc);
        x()[destination] = scalar(address);
    }
    void save_scalar(std::uint32_t pc, std::uint32_t offset, unsigned source) {
        save(pc, offset, physics_step_detail::u(_mm_cvtss_f32(x()[source])));
    }
    void copy(std::uint32_t pc, unsigned destination, unsigned source) {
        mark(pc);
        x()[destination] = x()[source];
    }
    void scale(std::uint32_t pc, unsigned destination, __m128 source) {
        mark(pc);
        x()[destination] = native_codec_format_four_math_detail::multiply_scalar(x()[destination], source);
    }
    void scale_word(std::uint32_t pc, unsigned destination, std::uint32_t source) {
        mark(pc);
        x()[destination] = native_codec_format_four_math_detail::multiply_scalar(x()[destination], scalar(source));
    }
    void add(std::uint32_t pc, unsigned destination, unsigned source) {
        mark(pc);
        x()[destination] = native_codec_format_four_math_detail::add_scalar(x()[destination], x()[source]);
    }
    void subtract(std::uint32_t pc, unsigned destination, unsigned source) {
        mark(pc);
        x()[destination] = _mm_sub_ss(x()[destination], x()[source]);
    }
    void enter_frame() {
        mark(0xd18c0u);
        gp()[4] = flags().minus(gp()[4], 0x17cu, 4);
        load(0xd18c6u, 0, gp()[4] + 0x180u);
        push(0xd18cdu, gp()[3]);
        push(0xd18ceu, gp()[5]);
        push(0xd18cfu, gp()[6]);
        load(0xd18d0u, 6, tag_rows);
        mark(0xd18d6u);
        gp()[0] = flags().logic(gp()[0] & 0xffffu, 4);
        push(0xd18dbu, gp()[7]);
        load(0xd18dcu, 7, object_rows);
        load(0xd18e2u, 1, gp()[7] + 0x44u);
        address(0xd18e5u, 0, gp()[0] * 3u);
        load(0xd18e8u, 3, gp()[1] + gp()[0] * 4u + 8u);
        load(0xd18ecu, 2, gp()[3]);
        mark(0xd18eeu);
        state_.set(1, signed_byte(read(gp()[3] + 0x212u, 1)), 2, 0);
        mark(0xd18f6u);
        gp()[2] = flags().logic(gp()[2] & 0xffffu, 4);
        mark(0xd18fcu);
        gp()[2] = flags().shift(gp()[2], 4u, 4);
        load(0xd18ffu, 0, gp()[2] + gp()[6] + 8u);
        mark(0xd1903u);
        gp()[5] = flags().logic(none, 4);
        mark(0xd1906u);
        flags().minus(gp()[1], gp()[5], 2);
        save(0xd1909u, 0x58u, gp()[0]);
        address(0xd190du, 0, gp()[5]);
        mark(0xd190fu);
        if (!flags().zf) {
            address(0xd1911u, 1, std::uint32_t(std::int32_t(std::int16_t(gp()[1]))));
            load(0xd1914u, 0, gp()[3] + gp()[1] * 4u + 0x218u);
        }
    }
    void initialize_candidate() {
        mark(0xd191bu);
        flags().minus(gp()[0], none, 4);
        mark(0xd191eu);
        state_.set(2, read(0x48a0b0u, 2), 2, 0);
        save(0xd1925u, 0x14u, gp()[2], 2);
        address(0xd192au, 1, gp()[3] + 0x64u);
        load(0xd192du, 2, gp()[1]);
        save(0xd192fu, 0x5cu, gp()[2]);
        load(0xd1933u, 2, gp()[1] + 4u);
        load(0xd1936u, 1, gp()[1] + 8u);
        save(0xd1939u, 0x60u, gp()[2]);
        load(0xd193du, 2, 0x474d10u);
        save(0xd1943u, 0x64u, gp()[1]);
        load(0xd1947u, 1, gp()[2]);
        save(0xd1949u, 0x68u, gp()[1]);
        load(0xd194du, 1, gp()[2] + 4u);
        load(0xd1950u, 2, gp()[2] + 8u);
        save(0xd1953u, 0x18u, none);
        save(0xd1957u, 0x13u, 3, 1);
        save(0xd195cu, 0x1cu, none);
        save(0xd1960u, 0x2cu, none);
        save(0xd1964u, 0x54u, none);
        save(0xd1968u, 0x48u, none);
        save(0xd196cu, 0x6cu, gp()[1]);
        save(0xd1970u, 0x70u, gp()[2]);
    }
    void select_weapon_definition() {
        load(0xd197au, 1, gp()[7] + 0x44u);
        mark(0xd197du);
        gp()[0] = flags().logic(gp()[0] & 0xffffu, 4);
        address(0xd1982u, 0, gp()[0] * 3u);
        load(0xd1985u, 2, gp()[1] + gp()[0] * 4u + 8u);
        load(0xd1989u, 0, gp()[2]);
        load(0xd198bu, 1, gp()[4] + unit_argument);
        mark(0xd1992u);
        gp()[0] = flags().logic(gp()[0] & 0xffffu, 4);
        mark(0xd1997u);
        gp()[0] = flags().shift(gp()[0], 4u, 4);
        load(0xd199au, 6, gp()[0] + gp()[6] + 8u);
        mark(0xd199eu);
        state_.set(0, read(gp()[6] + 0x1fcu, 1), 1, 0);
        mark(0xd19a4u);
        state_.set(0, flags().logic(gp()[0] & 0x3fu, 1), 1, 0);
        save(0xd19a6u, 0x13u, gp()[0], 1);
    }
    void build_grid_basis() {
        const auto forward = gp()[7];
        const auto stack = gp()[4];
        load_scalar(0xd19d4u, 4, stack + 0x44u);
        load_scalar(0xd19dau, 5, stack + 0x40u);
        load_scalar(0xd19e0u, 6, stack + 0x3cu);
        load_scalar(0xd19e6u, 1, forward + 4u);
        load_scalar(0xd19ebu, 0, forward + 8u);
        load_scalar(0xd19f0u, 2, forward + 8u);
        load_scalar(0xd19f5u, 3, forward);
        scale(0xd19f9u, 0, x()[5]);
        scale(0xd19fdu, 1, x()[4]);
        subtract(0xd1a01u, 1, 0);
        load_scalar(0xd1a05u, 0, forward);
        scale(0xd1a09u, 0, x()[4]);
        scale(0xd1a0du, 2, x()[6]);
        subtract(0xd1a11u, 2, 0);
        load_scalar(0xd1a15u, 0, forward + 4u);
        scale(0xd1a1au, 0, x()[6]);
        scale(0xd1a1eu, 3, x()[5]);
        subtract(0xd1a22u, 3, 0);

        load_scalar(0xd1a26u, 0, gp()[6] + 0x1b0u);
        scale_word(0xd1a2eu, 0, 0x46a0ccu);
        copy(0xd1a36u, 7, 0);
        scale(0xd1a39u, 7, x()[6]);
        copy(0xd1a3du, 6, 0);
        scale(0xd1a40u, 0, x()[4]);
        save_scalar(0xd1a44u, 0x44u, 0);
        load_scalar(0xd1a4au, 0, gp()[6] + 0x1b4u);
        scale_word(0xd1a52u, 0, 0x46a0ccu);
        copy(0xd1a5au, 4, 0);
        scale(0xd1a5du, 4, x()[1]);
        copy(0xd1a61u, 1, 0);
        address(0xd1a64u, 1, 0xfffffffeu);
        scale(0xd1a69u, 6, x()[5]);
        scale(0xd1a6du, 1, x()[2]);
        scale(0xd1a71u, 0, x()[3]);
        save_scalar(0xd1a75u, 0x3cu, 7);
        save_scalar(0xd1a7bu, 0x40u, 6);
        save_scalar(0xd1a81u, 0x30u, 4);
        save_scalar(0xd1a87u, 0x34u, 1);
        save_scalar(0xd1a8du, 0x38u, 0);
        save(0xd1a93u, 0x50u, gp()[1]);
    }
};

} // namespace halo2::native_tu15_melee_impact
