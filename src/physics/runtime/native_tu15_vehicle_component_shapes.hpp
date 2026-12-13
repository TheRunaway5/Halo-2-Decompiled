#pragma once

#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_vehicle_component_shapes {
using namespace native_object_tick_detail::boundary;
using native_object_tick_detail::width_mask;

// Vehicle refresh 1DD9A0 constructs the rigid-body groups first. A valid
// group can carry two independent phantoms, each with its own descriptor,
// allocation, constructor and transient-property lifetime.
template<bool LiteralCallbacks, class State, class Route>
class Refresh final {
    Port<State, true, LiteralCallbacks> frame;
    State &state;
    Route &route;
    typename Port<State, true, LiteralCallbacks>::GeneralRegisters &g = frame.gp;
    typename Port<State, true, LiteralCallbacks>::Flags &flags = frame.flags;

    void set(std::uint32_t at, Register reg, std::uint32_t value) {
        frame.at(at);
        g[reg] = value;
    }
    void load(std::uint32_t at, Register reg, std::uint32_t address, unsigned bytes = 4u) {
        const auto value = frame.read(at, address, bytes);
        state.set(reg, value, bytes);
    }
    void test(std::uint32_t at, Register reg, unsigned bytes = 4u) {
        frame.at(at);
        flags.logic(g[reg] & width_mask(bytes), bytes);
    }
    void load_lane(std::uint32_t at, unsigned lane, std::uint32_t offset) {
        state.xmm[lane] = _mm_castsi128_ps(_mm_cvtsi32_si128(
            std::bit_cast<std::int32_t>(frame.read(at, g[esp] + offset, 4u))));
    }
    void store_lane(std::uint32_t at, unsigned lane, std::uint32_t offset) {
        const auto bits = _mm_cvtsi128_si32(_mm_castps_si128(state.xmm[lane]));
        frame.store(at, g[esp] + offset, 4u, std::bit_cast<std::uint32_t>(bits));
    }
    void call(std::uint32_t at, std::uint32_t next, std::uint32_t target) {
        frame.call_routed(route, at, next, target);
    }
    void call_virtual(std::uint32_t at, std::uint32_t next, Register table, std::uint32_t offset) {
        const auto target = frame.read(at, g[table] + offset, 4u);
        state.push(at, next);
        frame.enter(target, [&](State &live) { route(live, target, at); });
    }

    void build_groups() {
        frame.push(0x1dd9a0u, g[ebp]);
        set(0x1dd9a1u, ebp, g[esp]);
        frame.at(0x1dd9a3u);
        g[esp] = flags.logic(g[esp] & ~15u, 4u);
        frame.at(0x1dd9a6u);
        g[esp] = flags.minus(g[esp], 0xc4u, 4u);

        load(0x1dd9acu, ecx, 0x4ecbd0u);
        load(0x1dd9b2u, edx, g[ecx] + 0x44u);
        frame.push(0x1dd9b5u, g[ebx]);
        frame.push(0x1dd9b6u, g[esi]);
        frame.push(0x1dd9b7u, g[edi]);
        set(0x1dd9b8u, edi, g[eax]);

        // Follow the component's object datum to the vehicle definition.
        load(0x1dd9bau, eax, g[edi] + 8u);
        frame.at(0x1dd9bdu);
        g[eax] = flags.logic(g[eax] & 0xffffu, 4u);
        set(0x1dd9c2u, eax, g[eax] * 3u);
        load(0x1dd9c5u, eax, g[edx] + g[eax] * 4u + 8u);
        load(0x1dd9c9u, ecx, g[eax]);
        load(0x1dd9cbu, eax, g[eax] + 0x348u, 1u);
        load(0x1dd9d1u, edx, 0x4f0414u);
        frame.at(0x1dd9d7u);
        g[ecx] = flags.logic(g[ecx] & 0xffffu, 4u);
        frame.at(0x1dd9ddu);
        set_low_byte(g[eax], flags.right(low_byte(g[eax]), 2u, 1u, false));
        frame.at(0x1dd9e0u);
        g[ecx] = flags.shift(g[ecx], 4u, 4u);
        load(0x1dd9e3u, esi, g[edx] + g[ecx] + 8u);
        frame.at(0x1dd9e7u);
        set_low_byte(g[eax], flags.logic(g[eax] & 1u, 1u));
        frame.push(0x1dd9e9u, 1u);
        // The one-byte source flag shares the original argument word with
        // three existing stack bytes. Preserve those bytes at the boundary.
        frame.store(0x1dd9ebu, g[esp] + 0x18u, 1u, low_byte(g[eax]));
        load(0x1dd9efu, ecx, g[esp] + 0x18u);
        frame.push(0x1dd9f3u, 0u);
        frame.push(0x1dd9f5u, g[ecx]);
        frame.push(0x1dd9f6u, g[edi]);
        call(0x1dd9f7u, 0x1dd9fcu, 0x1ddbf0u);
        frame.store(0x1dd9fcu, g[edi] + 0x1cu, 1u, low_byte(g[eax]));
    }

    bool has_root_group() {
        load(0x1dd9ffu, eax, g[edi] + 0x18u, 1u);
        test(0x1dda02u, eax, 1u);
        frame.at(0x1dda04u);
        if (flags.sf != flags.of) return false;
        load(0x1dda0au, ecx, g[edi] + 0x74u);
        const auto index = native_object_tick_detail::sx8(low_byte(g[eax]));
        set(0x1dda0du, edx, index);
        frame.at(0x1dda10u);
        flags.minus(g[edx], g[ecx], 4u);
        frame.at(0x1dda12u);
        if (flags.sf == flags.of) return false;
        frame.at(0x1dda18u);
        state.set(eax, index, 2u);
        frame.at(0x1dda1cu);
        flags.minus(g[eax] & 0xffffu, 0xffffu, 2u);
        frame.at(0x1dda20u);
        return !flags.zf;
    }

    struct PropertyReleaseSites {
        std::uint32_t capacity, test, skip, allocator, vtable, mask, category, size, push_size;
        std::uint32_t data, push_data, release, next;
    };
    void release_properties(std::uint32_t capacity_offset, const PropertyReleaseSites &site) {
        load(site.capacity, eax, g[esp] + capacity_offset);
        test(site.test, eax);
        frame.at(site.skip);
        if (flags.sf) return;
        load(site.allocator, ecx, 0x48c938u);
        load(site.vtable, edx, g[ecx]);
        frame.at(site.mask);
        g[eax] = flags.logic(g[eax] & 0x7fffffffu, 4u);
        frame.push(site.category, 0x12u);
        frame.at(site.size);
        g[eax] = flags.shift(g[eax], 3u, 4u);
        frame.push(site.push_size, g[eax]);
        // The two pushes move the data pointer into the old capacity slot.
        load(site.data, eax, g[esp] + capacity_offset);
        frame.push(site.push_data, g[eax]);
        call_virtual(site.release, site.next, edx, 0x14u);
    }

    void build_shape_phantom() {
        load(0x1dda3au, esi, g[ebx] + 0x50u);
        load(0x1dda3du, eax, g[esi] + 0x38u);
        test(0x1dda40u, eax);
        frame.at(0x1dda42u);
        if (flags.zf || flags.sf != flags.of) return;
        load(0x1dda48u, eax, g[esi]);
        set(0x1dda4au, ecx, g[esi]);
        call_virtual(0x1dda4cu, 0x1dda4fu, eax, 0x28u);
        frame.at(0x1dda4fu);
        flags.minus(g[eax], 1u, 4u);
        frame.at(0x1dda52u);
        if (flags.zf || flags.sf != flags.of) {
            frame.at(0x1dda54u);
            g[esi] = flags.plus(g[esi], 0x60u, 4u);
        }
        test(0x1dda57u, esi);
        frame.at(0x1dda59u);
        if (flags.zf) return;

        set(0x1dda5fu, ecx, g[esp] + 0x70u);
        call(0x1dda63u, 0x1dda68u, 0x315700u);
        set(0x1dda68u, ecx, g[esp] + 0x30u);
        frame.push(0x1dda6cu, g[ecx]);
        call(0x1dda6du, 0x1dda72u, 0x1dc610u);
        load(0x1dda72u, edx, g[edi] + 8u);
        frame.at(0x1dda75u);
        g[edx] = flags.increment(g[edx], 4u, false);
        frame.at(0x1dda76u);
        g[edx] = flags.shift(g[edx], 16u, 4u);
        frame.at(0x1dda79u);
        g[edx] = flags.logic(g[edx] | 0xcu, 4u);
        set(0x1dda7cu, ecx, g[esp] + 0x30u);
        set(0x1dda80u, eax, g[esp] + 0x90u);
        frame.store(0x1dda87u, g[esp] + 0x74u, 4u, g[esi]);
        frame.store(0x1dda8bu, g[esp] + 0x70u, 4u, g[edx]);
        call(0x1dda8fu, 0x1dda94u, 0x184e20u);

        load(0x1dda94u, ecx, 0x48c938u);
        load(0x1dda9au, eax, g[ecx]);
        frame.push(0x1dda9cu, 0x2cu);
        frame.push(0x1dda9eu, 0xd0u);
        call_virtual(0x1ddaa3u, 0x1ddaa6u, eax, 0x10u);
        set(0x1ddaa6u, ecx, g[esp] + 0x70u);
        frame.push(0x1ddaaau, g[ecx]);
        set(0x1ddaabu, ecx, g[eax]);
        frame.store(0x1ddaadu, g[eax] + 4u, 2u, 0xd0u);
        call(0x1ddab3u, 0x1ddab8u, 0x315ba0u);
        frame.store(0x1ddab8u, g[edi] + 0x98u, 4u, g[eax]);
        release_properties(0x84u, {0x1ddabeu, 0x1ddac5u, 0x1ddac7u, 0x1ddac9u, 0x1ddacfu,
            0x1ddad1u, 0x1ddad6u, 0x1ddad8u, 0x1ddadbu, 0x1ddadcu, 0x1ddae3u, 0x1ddae4u, 0x1ddae7u});
    }

    bool authored_bounds() {
        load(0x1ddae7u, eax, g[ebx] + 0x4cu);
        test(0x1ddaeau, eax);
        frame.at(0x1ddaecu);
        if (flags.zf) return false;
        load(0x1ddaeeu, ecx, g[ebx] + 0x50u);
        load(0x1ddaf1u, edx, g[ecx] + 0x3cu);
        frame.at(0x1ddaf4u);
        g[edx] = flags.right(g[edx], 1u, 4u, false);
        frame.at(0x1ddaf6u);
        set_low_byte(g[edx], flags.logic(g[edx] & 1u, 1u));
        frame.store(0x1ddaf9u, g[esp] + 0x13u, 1u, low_byte(g[edx]));
        frame.at(0x1ddafdu);
        return !flags.zf;
    }

    void fill_bounds_descriptor() {
        load_lane(0x1ddb2bu, 0u, 0x18u);
        load(0x1ddb31u, eax, g[edi] + 8u);
        load_lane(0x1ddb34u, 1u, 0x1cu);
        load(0x1ddb3au, ecx, 0x48c938u);
        store_lane(0x1ddb40u, 0u, 0x50u);
        load_lane(0x1ddb46u, 0u, 0x20u);
        frame.at(0x1ddb4cu);
        g[eax] = flags.increment(g[eax], 4u, false);
        store_lane(0x1ddb4du, 0u, 0x54u);
        load_lane(0x1ddb53u, 0u, 0x28u);
        store_lane(0x1ddb59u, 1u, 0x60u);
        load_lane(0x1ddb5fu, 1u, 0x24u);
        frame.at(0x1ddb65u);
        g[eax] = flags.shift(g[eax], 16u, 4u);
        store_lane(0x1ddb68u, 0u, 0x58u);
        frame.at(0x1ddb6eu);
        state.xmm[0] = _mm_setzero_ps();
        store_lane(0x1ddb71u, 1u, 0x64u);
        load_lane(0x1ddb77u, 1u, 0x2cu);
        frame.at(0x1ddb7du);
        g[eax] = flags.logic(g[eax] | 0xcu, 4u);
        frame.push(0x1ddb80u, 0x2cu);
        // From here ESP is four bytes lower, so these are descriptor lanes
        // 0x5c, 0x68, and 0x6c relative to the aligned local frame.
        store_lane(0x1ddb82u, 0u, 0x60u);
        store_lane(0x1ddb88u, 1u, 0x6cu);
        store_lane(0x1ddb8eu, 0u, 0x70u);
        frame.store(0x1ddb94u, g[esp] + 0x34u, 4u, g[eax]);
    }

    void build_bounds_phantom(bool authored) {
        if (!authored) {
            load(0x1ddaffu, eax, g[edi] + 8u);
            call(0x1ddb02u, 0x1ddb07u, 0xf3880u);
            test(0x1ddb07u, eax, 1u);
            frame.at(0x1ddb09u);
            if (!flags.zf) return;
        }
        set(0x1ddb0fu, ecx, g[esp] + 0x18u);
        set(0x1ddb13u, edx, g[ebx]);
        call(0x1ddb15u, 0x1ddb1au, 0x20d7d0u);
        test(0x1ddb1au, eax, 1u);
        frame.at(0x1ddb1cu);
        if (flags.zf) return;

        set(0x1ddb22u, ecx, g[esp] + 0x30u);
        call(0x1ddb26u, 0x1ddb2bu, 0x31c3b0u);
        fill_bounds_descriptor();
        load(0x1ddb98u, edx, g[ecx]);
        frame.push(0x1ddb9au, 0x90u);
        call_virtual(0x1ddb9fu, 0x1ddba2u, edx, 0x10u);
        set(0x1ddba2u, ecx, g[esp] + 0x30u);
        frame.push(0x1ddba6u, g[ecx]);
        set(0x1ddba7u, ecx, g[eax]);
        frame.store(0x1ddba9u, g[eax] + 4u, 2u, 0x90u);
        call(0x1ddbafu, 0x1ddbb4u, 0x3154e0u);
        frame.store(0x1ddbb4u, g[edi] + 0x9cu, 4u, g[eax]);
        release_properties(0x44u, {0x1ddbbau, 0x1ddbbeu, 0x1ddbc0u, 0x1ddbc2u, 0x1ddbc8u,
            0x1ddbcau, 0x1ddbcfu, 0x1ddbd1u, 0x1ddbd4u, 0x1ddbd5u, 0x1ddbd9u, 0x1ddbdau, 0x1ddbddu});
    }

public:
    Refresh(State &state, Route &route) : frame{state, nullptr, nullptr, {}}, state(state), route(route) {}

    void run() {
        build_groups();
        if (has_root_group()) {
            load(0x1dda26u, eax, g[esi] + 0x2f8u);
            test(0x1dda2cu, eax);
            set(0x1dda2eu, ebx, g[esi] + 0x2acu);
            frame.at(0x1dda34u);
            const bool shape_policy = !flags.zf;
            if (shape_policy) build_shape_phantom();
            build_bounds_phantom(shape_policy && authored_bounds());
        }
        g[edi] = frame.pop(0x1ddbddu);
        g[esi] = frame.pop(0x1ddbdeu);
        g[ebx] = frame.pop(0x1ddbdfu);
        set(0x1ddbe0u, esp, g[ebp]);
        g[ebp] = frame.pop(0x1ddbe2u);
        frame.ret(0x1ddbe3u, 0u);
    }
};

template<bool LiteralCallbacks, class State, class Route>
void run(State &state, Route route) {
    Refresh<LiteralCallbacks, State, Route>{state, route}.run();
}
}
