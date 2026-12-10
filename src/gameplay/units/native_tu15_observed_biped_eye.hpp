#pragma once

#include "gameplay/units/native_tu15_unit_camera_position_systems.hpp"
#include "gameplay/weapons/native_tu15_weapon_reload.hpp"

namespace halo2::native_tu15_observed_biped_eye {
using namespace native_tu15_weapon_reload;
namespace logic = native_unit_camera_position;

enum class Route { complete, seat, marker, rays };

template<class State, class Dispatch>
struct Eye : Frame<State> {
    Dispatch dispatch;
    auto value(std::uint32_t pc, std::uint32_t address) {
        return _mm_set_ss(f(this->read(pc, address)));
    }
    void store_scalar(std::uint32_t pc, std::uint32_t address, __m128 value) {
        this->store(pc, address, 4, u(_mm_cvtss_f32(value)));
    }
    void call(std::uint32_t pc, std::uint32_t target) {
        this->child(pc, pc + 5u, [&](State &state) { dispatch(state, target, pc); });
    }

    std::uint32_t &accumulator = this->gp[eax], &lookup = this->gp[ecx], &scratch = this->gp[edx];
    std::uint32_t &datum = this->gp[ebx], &stack = this->gp[esp], &definition = this->gp[ebp];
    std::uint32_t &output = this->gp[esi], &unit = this->gp[edi];
    decltype(State::xmm) &x = this->state.xmm;

    Route locate_unit() {
        auto &flags = this->flags;
        this->at(0xcd4a0u);
        stack = flags.minus(stack, logic::local::size, 4);
        this->push(0xcd4a6u, datum);
        this->push(0xcd4a7u, definition);
        this->push(0xcd4a8u, output);
        this->at(0xcd4a9u);
        output = accumulator;
        accumulator = this->read(0xcd4abu, object_pool);
        definition = this->read(0xcd4b0u, accumulator + object_rows);
        this->at(0xcd4b3u);
        datum = lookup;
        this->at(0xcd4b5u);
        accumulator = datum;
        this->at(0xcd4b7u);
        accumulator = flags.logic(accumulator & logic::handle_mask, 4);
        this->at(0xcd4bcu);
        lookup = accumulator * (object_stride / 4u);
        this->push(0xcd4bfu, unit);
        unit = this->read(0xcd4c0u, definition + lookup * 4u + row_body);

        scratch = this->read(0xcd4c4u, unit + logic::unit::tag);
        lookup = this->read(0xcd4c6u, tag_pool);
        this->at(0xcd4ccu);
        scratch = flags.logic(scratch & logic::handle_mask, 4);
        this->at(0xcd4d2u);
        scratch = flags.shift(scratch, 4u, 4);
        accumulator = this->read(0xcd4d5u, scratch + lookup + row_body);
        this->store(0xcd4d9u, stack + logic::local::definition, 4, accumulator);
        accumulator = this->read(0xcd4ddu, unit + logic::unit::parent);
        this->at(0xcd4e0u);
        flags.minus(accumulator, logic::none, 4);
        this->at(0xcd4e3u);
        if (!flags.zf) return Route::seat;

        this->state.set(edx, this->read(0xcd4e9u, unit + logic::unit::object_flags, 1), 1);
        this->at(0xcd4efu);
        this->state.set(edx, flags.right(this->state.reg(edx, 1), logic::unit::controlled_bit, 1, false), 1);
        this->at(0xcd4f2u);
        flags.logic(scratch & 1u, 1);
        this->at(0xcd4f5u);
        if (!flags.zf) return Route::marker;
        this->state.set(edx, this->read(0xcd4fbu, unit + logic::unit::type, 1), 1);
        this->at(0xcd501u);
        flags.logic(this->state.reg(edx, 1), 1);
        this->at(0xcd503u);
        return flags.zf ? Route::complete : Route::marker;
    }

    void place_eye() {
        auto &flags = this->flags;
        accumulator = this->read(0xcd509u, unit + logic::unit::tag);
        this->at(0xcd50bu);
        accumulator = flags.logic(accumulator & logic::handle_mask, 4);
        this->at(0xcd510u);
        accumulator = flags.shift(accumulator, 4u, 4);
        definition = this->read(0xcd513u, accumulator + lookup + row_body);
        this->at(0xcd517u);
        accumulator = datum;
        call(0xcd519u, 0xbbe00u);
        this->at(0xcd51eu);
        accumulator = datum;
        call(0xcd520u, 0xe3310u);
        this->at(0xcd525u);
        flags.logic(accumulator & 0xffu, 1);
        this->at(0xcd527u);
        x[0] = _mm_xor_ps(x[0], x[0]);
        this->at(0xcd52au);
        if (flags.zf) x[0] = value(0xcd52cu, unit + logic::unit::crouch);

        x[1] = value(0xcd534u, logic::globals::one);
        x[2] = value(0xcd53cu, definition + logic::definition::crouching_height);
        this->at(0xcd544u);
        x[1] = _mm_sub_ss(x[1], x[0]);
        x[1] = _mm_mul_ss(x[1], value(0xcd548u, definition + logic::definition::standing_height));
        this->at(0xcd550u);
        x[2] = _mm_mul_ss(x[2], x[0]);
        this->at(0xcd554u);
        x[1] = native_world_leaves_detail::ordered_add_ss(x[1], x[2]);
        x[1] = _mm_mul_ss(x[1], value(0xcd558u, unit + logic::unit::scale));
        x[1] = native_world_leaves_detail::ordered_add_ss(x[1], value(0xcd560u, output + 8u));
        store_scalar(0xcd565u, output + 8u, x[1]);
    }

    void move_eye() {
        this->at(0xcd56au);
        lookup = output;
        scratch = this->read(0xcd56cu, lookup);
        accumulator = this->read(0xcd56eu, lookup + 4u);
        lookup = this->read(0xcd571u, lookup + 8u);
        this->at(0xcd574u);
        unit = this->flags.plus(unit, logic::unit::aim, 4);
        this->store(0xcd57au, stack + 0x10u, 4, scratch);
        scratch = this->read(0xcd57eu, unit);
        this->store(0xcd580u, stack + 0x14u, 4, accumulator);
        accumulator = this->read(0xcd584u, unit + 4u);
        this->store(0xcd587u, stack + 0x18u, 4, lookup);
        lookup = this->read(0xcd58bu, unit + 8u);
        this->store(0xcd58eu, stack + 0x1cu, 4, scratch);
        this->store(0xcd592u, stack + 0x24u, 4, lookup);
        this->at(0xcd596u);
        scratch = stack + 0x28u;
        this->at(0xcd59au);
        lookup = stack + 0x1cu;
        this->store(0xcd59eu, stack + 0x68u, 2, logic::no_material);
        this->store(0xcd5a5u, stack + 0x20u, 4, accumulator);
        call(0xcd5a9u, 0x11fa50u);
        this->at(0xcd5aeu);
        accumulator = lookup;
        this->push(0xcd5b0u, scratch);
        this->push(0xcd5b1u, accumulator);
        this->at(0xcd5b2u);
        lookup = stack + 0x18u;
        this->push(0xcd5b6u, lookup);
        this->at(0xcd5b7u);
        accumulator = datum;
        call(0xcd5b9u, 0xe18d0u);
    }

    Route measure_move() {
        x[0] = value(0xcd5beu, stack + 0x10u);
        x[0] = _mm_sub_ss(x[0], value(0xcd5c4u, output));
        store_scalar(0xcd5c8u, stack + 0x34u, x[0]);
        x[0] = value(0xcd5ceu, stack + 0x14u);
        x[0] = _mm_sub_ss(x[0], value(0xcd5d4u, output + 4u));
        store_scalar(0xcd5d9u, stack + 0x38u, x[0]);
        x[0] = value(0xcd5dfu, stack + 0x18u);
        x[0] = _mm_sub_ss(x[0], value(0xcd5e5u, output + 8u));
        this->at(0xcd5eau);
        accumulator = stack + 0x34u;
        store_scalar(0xcd5eeu, accumulator + 8u, x[0]);
        call(0xcd5f4u, 0x30bd0u);
        this->flags.scalar_compare(x[0], value(0xcd5f9u, logic::globals::epsilon), false);
        this->at(0xcd600u);
        if (!this->flags.cf && !this->flags.zf) return Route::rays;

        this->pop(0xcd8f9u, edi);
        this->pop(0xcd8fau, esi);
        this->pop(0xcd8fbu, ebp);
        this->pop(0xcd8fcu, ebx);
        this->at(0xcd8fdu);
        stack = this->flags.plus(stack, logic::local::size, 4);
        this->finish(0xcd903u, 0u);
        return Route::complete;
    }

    Route resolve() {
        const auto route = locate_unit();
        if (route != Route::complete) return route;
        place_eye();
        move_eye();
        return measure_move();
    }
};

template<class State, class Dispatch>
Route resolve(State &state, Dispatch dispatch) {
    return Eye<State, Dispatch>{{state},dispatch}.resolve();
}

} // namespace halo2::native_tu15_observed_biped_eye
