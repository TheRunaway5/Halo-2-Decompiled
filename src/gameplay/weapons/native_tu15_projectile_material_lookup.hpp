#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_projectile_material_lookup_tu15 {
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edi;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::esp;
using physics_step_detail::r;
using physics_step_detail::si;
using physics_world_runtime_detail::WorldState;

// The projectile's first matching authored response wins at each material.
// A miss takes the material's parent, with the initialized source fallback
// row used when the material hierarchy ends.
inline void lookup(WorldState& state) {
    constexpr std::uint32_t material_globals = 0x4ecc1cu;
    constexpr std::uint32_t default_response = 0x5564f0u;
    constexpr unsigned material_count_offset = 0x150u, material_rows_offset = 0x154u;
    constexpr unsigned material_stride = 0xb4u, material_parent_offset = 8u;
    constexpr unsigned response_count_offset = 0x19cu, response_rows_offset = 0x1a0u;
    constexpr unsigned response_stride = 0x58u, response_material_offset = 0x10u;

    auto& gp = state.gp;
    auto& result = gp[eax];
    auto& index = gp[ecx];
    auto& row = gp[edx];
    auto& response_count = gp[ebx];
    auto& globals = gp[ebp];
    auto& source_material = gp[esi];
    auto& material_record = gp[edi];
    const auto at = [&](std::uint32_t pc) { state.instruction_literal(pc); };
    const auto read = [&](std::uint32_t pc, std::uint32_t address, unsigned width = 4) {
        at(pc);
        return r(state.memory, address, width);
    };
    const auto save = [&](std::uint32_t pc, unsigned reg) {
        at(pc);
        native_two_bone_solve::push_word(state, pc, gp[reg]);
    };
    const auto finish = [&](std::uint32_t first_pop) {
        constexpr std::array regs{edi, esi, ebp, ebx};
        for (unsigned offset = 0; offset < regs.size(); ++offset) {
            at(first_pop + offset);
            gp[regs[offset]] = state.pop();
        }
        at(first_pop + 4u);
        state.pop();
        gp[esp] += 8u;
    };

    index = read(0x1024c0u, gp[esp] + 4u);
    save(0x1024c4u, ebx);
    response_count = read(0x1024c5u, index + response_count_offset);
    save(0x1024cbu, ebp);
    globals = read(0x1024ccu, material_globals);
    save(0x1024d2u, esi);
    state.set(esi, read(0x1024d3u, gp[esp] + 0x14u, 2), 2);
    save(0x1024d8u, edi);
    at(0x1024d9u);
    result = state.flags.logic(0, 4);
    at(0x1024dbu);

    for (;;) {
        const auto material_bits = std::uint16_t(source_material);
        const auto material = std::bit_cast<std::int16_t>(material_bits);
        at(0x1024e0u);
        state.flags.minus(material_bits, 0xffffu, 2);
        at(0x1024e4u);
        if (material == -1) break;
        at(0x1024e6u);
        state.flags.logic(material_bits, 2);
        at(0x1024e9u);
        if (material < 0) break;

        row = read(0x1024ebu, globals + material_count_offset);
        at(0x1024f1u);
        index = std::uint32_t(material);
        at(0x1024f4u);
        state.flags.minus(index, row, 4);
        at(0x1024f6u);
        if (material >= si(row)) break;
        row = read(0x1024f8u, globals + material_rows_offset);
        at(0x1024feu);
        index = state.flags.product(index, material_stride);
        at(0x102504u);
        material_record = row + index;
        at(0x102507u);
        state.flags.logic(material_record, 4);
        at(0x102509u);
        if (material_record == 0) break;

        at(0x10250bu);
        index = state.flags.logic(0, 4);
        at(0x10250du);
        state.flags.logic(response_count, 4);
        at(0x10250fu);
        if (si(response_count) > 0) {
            const auto projectile_definition = read(0x102511u, gp[esp] + 0x14u);
            row = projectile_definition;
            row = read(0x102515u, projectile_definition + response_rows_offset);
            at(0x10251bu);
            bool match = false;
            do {
                const auto authored_material = read(0x102520u, row + response_material_offset, 2);
                state.flags.minus(authored_material, material_bits, 2);
                at(0x102524u);
                if (authored_material == material_bits) {
                    at(0x102530u);
                    result = row;
                    match = true;
                    break;
                }
                at(0x102526u);
                index = state.flags.increment(index, 4, false);
                at(0x102527u);
                row = state.flags.plus(row, response_stride, 4);
                at(0x10252au);
                state.flags.minus(index, response_count, 4);
                at(0x10252cu);
            } while (index < response_count);
            if (!match) at(0x10252eu);
        }

        at(0x102532u);
        state.flags.logic(result, 4);
        state.set(esi, read(0x102534u, material_record + material_parent_offset, 2), 2);
        at(0x102538u);
        if (result != 0) {
            finish(0x10253au);
            return;
        }
    }

    at(0x102541u);
    state.flags.logic(0, 4);
    at(0x102543u);
    at(0x102545u);
    result = default_response;
    finish(0x10254au);
}
}
