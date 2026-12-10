#pragma once

#include "rendering/effects/native_tu15_particle_cleanup_251650.hpp"

namespace halo2::native_particle_retirement_detail {

using namespace native_object_tick_detail::boundary;

inline constexpr std::uint32_t none = 0xffffffffu;
inline constexpr std::uint32_t particle_pool = 0x52d714u;
inline constexpr std::uint32_t emitter_pool = 0x52d718u;
inline constexpr std::uint32_t location_pool = 0x52d71cu;
inline constexpr std::uint32_t pool_data = 0x44u;
inline constexpr std::uint32_t datum_index_mask = 0xffffu;

// This boundary preserves the stack, scratch registers and observation sites
// used by the existing particle frame and the shared datum allocator.
template<class State>
class Retirement {
    State &state_;

    void at(std::uint32_t site) { state_.instruction_literal(site); }

    std::uint32_t read(std::uint32_t site, std::uint32_t address) {
        at(site);
        return physics_step_detail::r(state_.memory, address);
    }

    void store(std::uint32_t site, std::uint32_t address, unsigned bytes, std::uint32_t value) {
        at(site);
        physics_step_detail::w(state_.memory, state_.observe, site, address, bytes, value);
    }

    void save(std::uint32_t site, std::uint32_t value) {
        at(site);
        native_particle_cleanup_251650_detail::push(state_, site, value);
    }

    std::uint32_t pop(std::uint32_t site) {
        at(site);
        return state_.pop();
    }

    template<class Child>
    void call(std::uint32_t site, std::uint32_t return_site, Child &child) {
        save(site, return_site);
        child(state_, site);
    }

public:
    explicit Retirement(State &state) : state_(state) {}

    // 2516C0. Fetch the next full handle before deleting the current datum.
    // The deletion owns the pool state and may invalidate the current row.
    template<class Delete>
    void clear_particles(Delete &delete_datum) {
        auto &gp = state_.gp;
        gp[eax] = read(0x2516c0u, gp[edi] + 4u);
        at(0x2516c3u);
        state_.flags.minus(gp[eax], none, 4);
        at(0x2516c6u);
        if (!state_.flags.zf) {
            gp[edx] = read(0x2516c8u, particle_pool);
            save(0x2516ceu, gp[esi]);
            at(0x2516cfu);
            do {
                gp[esi] = read(0x2516d0u, gp[edx] + pool_data);
                at(0x2516d3u);
                gp[ecx] = gp[eax];
                at(0x2516d5u);
                gp[ecx] = state_.flags.logic(gp[ecx] & datum_index_mask, 4);
                at(0x2516dbu);
                gp[ecx] = state_.flags.shift(gp[ecx], 6, 4);
                const auto particle = gp[esi] + gp[ecx];
                gp[esi] = read(0x2516deu, particle + 4u);
                call(0x2516e2u, 0x2516e7u, delete_datum);
                at(0x2516e7u);
                state_.flags.minus(gp[esi], none, 4);
                at(0x2516eau);
                gp[eax] = gp[esi];
                at(0x2516ecu);
            } while (!state_.flags.zf);
            gp[esi] = pop(0x2516eeu);
        }
        store(0x2516efu, gp[edi] + 2u, 2, 0u);
        store(0x2516f5u, gp[edi] + 4u, 4, none);
        (void)pop(0x2516fcu);
    }

    // 2519F0. Retire all particles in an emitter before deleting the emitter,
    // then retire the location after its emitter chain is empty.
    template<class Clear, class Delete>
    void delete_location(Clear &clear_particles, Delete &delete_datum) {
        auto &gp = state_.gp;
        gp[eax] = read(0x2519f0u, gp[esp] + 4u);
        gp[ecx] = read(0x2519f4u, location_pool);
        gp[edx] = read(0x2519fau, gp[ecx] + pool_data);
        at(0x2519fdu);
        gp[eax] = state_.flags.logic(gp[eax] & datum_index_mask, 4);
        at(0x251a02u);
        gp[eax] = state_.flags.product(gp[eax], 0x34u);
        save(0x251a05u, gp[esi]);
        gp[esi] = read(0x251a06u, gp[edx] + gp[eax] + 4u);
        at(0x251a0au);
        state_.flags.minus(gp[esi], none, 4);
        at(0x251a0du);
        if (!state_.flags.zf) {
            save(0x251a0fu, gp[ebx]);
            save(0x251a10u, gp[ebp]);
            gp[ebp] = read(0x251a11u, emitter_pool);
            save(0x251a17u, gp[edi]);
            at(0x251a18u);
            do {
                gp[ecx] = read(0x251a20u, gp[ebp] + pool_data);
                at(0x251a23u);
                gp[eax] = gp[esi];
                at(0x251a25u);
                gp[eax] = state_.flags.logic(gp[eax] & datum_index_mask, 4);
                at(0x251a2au);
                gp[eax] = state_.flags.product(gp[eax], 0x4cu);
                const auto emitter = gp[ecx] + gp[eax];
                gp[ebx] = read(0x251a2du, emitter + 8u);
                at(0x251a31u);
                gp[edi] = emitter;
                call(0x251a34u, 0x251a39u, clear_particles);
                at(0x251a39u);
                gp[eax] = gp[esi];
                at(0x251a3bu);
                gp[edx] = gp[ebp];
                call(0x251a3du, 0x251a42u, delete_datum);
                at(0x251a42u);
                state_.flags.minus(gp[ebx], none, 4);
                at(0x251a45u);
                gp[esi] = gp[ebx];
                at(0x251a47u);
            } while (!state_.flags.zf);
            gp[edi] = pop(0x251a49u);
            gp[ebp] = pop(0x251a4au);
            gp[ebx] = pop(0x251a4bu);
        }
        gp[eax] = read(0x251a4cu, gp[esp] + 8u);
        gp[edx] = read(0x251a50u, location_pool);
        call(0x251a56u, 0x251a5bu, delete_datum);
        gp[esi] = pop(0x251a5bu);
        (void)pop(0x251a5cu);
        gp[esp] += 4u;
    }
};

} // namespace halo2::native_particle_retirement_detail
