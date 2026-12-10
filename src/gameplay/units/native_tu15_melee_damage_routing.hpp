#pragma once

#include "gameplay/units/native_tu15_melee_authority.hpp"

namespace halo2::native_tu15_melee_damage_routing {

enum class Route { none, local, replicated };

template<class State>
class MeleeDamageRouting {
public:
    explicit MeleeDamageRouting(State &state) : state_(state) {}

    Route prepare() {
        mark(0xd1f23u);
        gp()[edi] = stack(attacker);
        push(0xd1f2au, gp()[edi]);
        mark(0xd1f2bu);
        gp()[edx] = flags().logic(0, 4);
        push(0xd1f2du, 0xd1f32u);
        native_tu15_melee_authority::MeleePlayerAuthority{state_}.query(0xd1f32u);

        mark(0xd1f32u);
        flags().logic(gp()[eax], 1);
        mark(0xd1f34u);
        if (!flags().zf) {
            push(0xd1f36u, gp()[ebp]);
            mark(0xd1f37u);
            gp()[esi] = gp()[esp] + hit_record + 4;
            push(0xd1f3bu, 0xd1f40u);
            return Route::replicated;
        }

        mark(0xd1f42u);
        gp()[eax] = read(game_options);
        mark(0xd1f47u);
        flags().minus(read(gp()[eax] + 0xcu, 1), authority_mode, 1);
        mark(0xd1f4bu);
        if (flags().zf) return Route::none;

        mark(0xd1f4du);
        gp()[edx] = stack(attacker);
        mark(0xd1f54u);
        gp()[ecx] = gp()[esp] + hit_record;
        push(0xd1f58u, gp()[ecx]);
        push(0xd1f59u, gp()[ebp]);
        push(0xd1f5au, gp()[edx]);
        push(0xd1f5bu, 0xd1f60u);
        return Route::local;
    }

private:
    enum Register { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    static constexpr std::uint32_t attacker = 0x190u;
    static constexpr std::uint32_t hit_record = 0x74u;
    static constexpr std::uint32_t game_options = 0x4f3218u;
    static constexpr std::uint32_t authority_mode = 4u;
    State &state_;

    auto &gp() { return state_.gp; }
    auto &flags() { return state_.flags; }
    void mark(std::uint32_t pc) { state_.instruction_literal(pc); }
    std::uint32_t read(std::uint32_t address, unsigned width = 4) {
        return physics_step_detail::r(state_.memory, address, width);
    }
    std::uint32_t stack(std::uint32_t offset) { return read(gp()[esp] + offset); }
    void push(std::uint32_t pc, std::uint32_t value) {
        mark(pc);
        state_.push(pc, value);
    }
};

} // namespace halo2::native_tu15_melee_damage_routing
