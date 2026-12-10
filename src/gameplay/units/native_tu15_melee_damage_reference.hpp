#pragma once

#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_tu15_melee_damage_reference {

enum class Next { check_primary, check_target };

template<class State>
class MeleeDamageReference {
public:
    explicit MeleeDamageReference(State &state) : state_(state) {}

    Next select() {
        mark(0xd1cf8u);
        gp()[0] = stack(0x194u);
        const auto offset = reference_offset();
        if (offset == 0 || !read_weapon_pair(offset)) {
            mark(0xd1d6au);
            gp()[5] = read(gp()[6] + 0x190u);
        }

        mark(0xd1d70u);
        flags().minus(stack(secondary_reference), none, 4);
        mark(0xd1d75u);
        if (flags().zf) {
            mark(0xd1d77u);
            gp()[2] = read(gp()[6] + 0x198u);
            store_secondary(0xd1d7du, gp()[2]);
        }

        mark(0xd1d81u);
        flags().minus(gp()[5], none, 4);
        mark(0xd1d84u);
        gp()[1] = stack(0x18u);
        mark(0xd1d88u);
        gp()[6] = read(0x4f0414u);
        mark(0xd1d8eu);
        if (!flags().zf) return Next::check_target;

        mark(0xd1d94u);
        gp()[0] = stack(0x58u);
        mark(0xd1d98u);
        gp()[5] = read(gp()[0] + 0x168u);
        mark(0xd1d9eu);
        return Next::check_primary;
    }

private:
    static constexpr std::uint32_t none = 0xffffffffu;
    static constexpr std::uint32_t secondary_reference = 0x1cu;
    State &state_;

    auto &gp() { return state_.gp; }
    auto &flags() { return state_.flags; }
    void mark(std::uint32_t pc) { state_.instruction_literal(pc); }
    std::uint32_t read(std::uint32_t address) {
        return physics_step_detail::r(state_.memory, address, 4);
    }
    std::uint32_t stack(std::uint32_t offset) { return read(gp()[4] + offset); }
    void store_secondary(std::uint32_t pc, std::uint32_t reference) {
        mark(pc);
        physics_step_detail::w(state_.memory, state_.observe, pc, gp()[4] + secondary_reference, 4, reference);
    }
    bool equal() { return flags().zf; }
    bool less() { return flags().sf != flags().of; }
    bool greater() { return !equal() && !less(); }
    void compare_semantic(std::uint32_t instruction, std::uint32_t branch, std::uint32_t semantic) {
        mark(instruction);
        flags().minus(gp()[0], semantic, 4);
        mark(branch);
    }
    std::uint32_t reference_offset() {
        compare_semantic(0xd1cffu, 0xd1d04u, 0x0c000075u);
        if (greater()) {
            compare_semantic(0xd1d2du, 0xd1d32u, 0x0e00060au);
            if (greater()) {
                compare_semantic(0xd1d4au, 0xd1d4fu, 0x140005b3u);
                return equal() ? 0x1ecu : 0;
            }
            compare_semantic(0xd1d34u, 0xd1d39u, 0x0e000607u);
            if (!less()) return 0x1bcu;
            compare_semantic(0xd1d3bu, 0xd1d40u, 0x0c000077u);
            return equal() ? 0x1dcu : 0;
        }
        mark(0xd1d06u);
        if (equal()) return 0x1ccu;
        compare_semantic(0xd1d08u, 0xd1d0du, 0x0500000au);
        if (equal()) return 0x1bcu;
        compare_semantic(0xd1d0fu, 0xd1d14u, 0x0b0005b2u);
        if (equal()) return 0x1ecu;
        compare_semantic(0xd1d16u, 0xd1d1bu, 0x0c000073u);
        return equal() ? 0x1bcu : 0;
    }
    bool read_weapon_pair(std::uint32_t offset) {
        switch (offset) {
            case 0x1bcu: mark(0xd1d1du); break;
            case 0x1ccu: mark(0xd1d25u); break;
            case 0x1dcu: mark(0xd1d42u); break;
            default: mark(0xd1d51u); break;
        }
        gp()[0] = gp()[6] + offset;
        switch (offset) {
            case 0x1bcu: mark(0xd1d23u); break;
            case 0x1ccu: mark(0xd1d2bu); break;
            case 0x1dcu: mark(0xd1d48u); break;
            default: break;
        }

        mark(0xd1d57u);
        flags().logic(gp()[0], 4);
        mark(0xd1d59u);
        if (equal()) return false;
        mark(0xd1d5bu);
        gp()[5] = read(gp()[0] + 4u);
        mark(0xd1d5eu);
        flags().minus(gp()[5], none, 4);
        mark(0xd1d61u);
        gp()[1] = read(gp()[0] + 0xcu);
        store_secondary(0xd1d64u, gp()[1]);
        mark(0xd1d68u);
        return !equal();
    }
};

} // namespace halo2::native_tu15_melee_damage_reference
