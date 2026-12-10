#pragma once

#include "physics/runtime/physics_step_internal.hpp"
#include <array>
#include <utility>

namespace halo2::native_tu15_damage_attribution_publish {

template<class State, class ObservePc, bool LiveLiteral = false>
class DamageAttributionPublish {
public:
    DamageAttributionPublish(State &state, ObservePc observe_pc)
        : state_(state), observe_pc_(std::move(observe_pc)) {}

    template<class TeamPolicy>
    void apply(TeamPolicy team_policy) {
        publish_source();
        record_amount_flags();
        apply_team_policy(team_policy);
    }

private:
    enum Register { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    State &state_;
    ObservePc observe_pc_;

    auto &gp() { return state_.gp; }
    auto &flags() { return state_.flags; }
    std::uint32_t image_address(std::uint32_t original, std::uint32_t update) const {
        return LiveLiteral || state_.image == SourcePhysicsContactImage::TitleUpdate15 ? update : original;
    }
    std::uint32_t mark(std::uint32_t actual) {
        if constexpr (LiveLiteral) {
            state_.instruction_literal(actual);
            return actual;
        } else {
            const auto site = observe_pc_(actual - 0xf50u, actual);
            if (state_.services.instruction) state_.services.instruction(site);
            return site;
        }
    }
    std::uint32_t read(std::uint32_t address, unsigned width = 4) {
        return physics_step_detail::r(state_.memory, address, width);
    }
    void store(std::uint32_t pc, std::uint32_t address, unsigned width, std::uint32_t value) {
        const auto site = mark(pc);
        physics_step_detail::w(state_.memory, state_.observe, site, address, width, value);
    }
    void or_response_flags(std::uint32_t pc, std::uint32_t mask) {
        const auto site = mark(pc);
        const auto address = gp()[esp] + 0x64u;
        const auto before = read(address);
        const auto value = flags().logic(before | mask, 4);
        std::array<std::byte, 4> old_bytes{}, new_bytes{};
        for (unsigned byte = 0; byte < new_bytes.size(); ++byte) {
            old_bytes[byte] = std::byte(before >> (byte * 8u));
            new_bytes[byte] = std::byte(value >> (byte * 8u));
        }
        state_.memory.write(address, new_bytes);
        if (state_.observe) {
            state_.observe({site, address, {old_bytes.begin(), old_bytes.end()},
                            {new_bytes.begin(), new_bytes.end()}});
        }
    }

    void publish_source() {
        mark(0xda427u);
        gp()[ecx] = read(image_address(0x4e78d0u, 0x4ecbd0u));
        mark(0xda42du);
        gp()[edx] = read(gp()[ecx] + 0x44u);
        mark(0xda430u);
        gp()[ecx] = read(gp()[ebp] + 0xcu);
        mark(0xda433u);
        gp()[ebx] = read(gp()[ebp] + 4u);
        mark(0xda436u);
        gp()[eax] = read(gp()[esp] + 0x30u);
        mark(0xda43au);
        gp()[eax] = read(gp()[edx] + gp()[eax] + 8u);
        store(0xda43eu, gp()[eax] + 0xc8u, 4, gp()[ecx]);
        mark(0xda444u);
        gp()[edx] = read(gp()[ebp] + 8u);
        store(0xda447u, gp()[eax] + 0xc4u, 4, gp()[edx]);
        mark(0xda44du);
        state_.set(ecx, read(gp()[ebp] + 0x10u, 2), 2, 0);
        mark(0xda451u);
        gp()[ebx] = flags().right(gp()[ebx], 2, 4, false);
        store(0xda454u, gp()[eax] + 0xc2u, 2, state_.reg(ecx, 2, 0));
    }

    void record_amount_flags() {
        mark(0xda45bu);
        state_.set(eax, read(gp()[esp] + 0x14u, 1), 1, 0);
        mark(0xda45fu);
        state_.set(ebx, flags().logic(state_.reg(ebx, 1, 0) & 1u, 1), 1, 0);
        mark(0xda462u);
        flags().logic(state_.reg(eax, 1, 0), 1);
        mark(0xda464u);
        if (!flags().zf) or_response_flags(0xda466u, 0x20u);
    }

    template<class TeamPolicy>
    void apply_team_policy(TeamPolicy &team_policy) {
        mark(0xda46bu);
        state_.set(esi, read(gp()[ebp] + 0x10u, 2), 2, 0);
        mark(0xda46fu);
        flags().minus(state_.reg(esi, 2, 0), 0xffffu, 2);
        mark(0xda473u);
        if (flags().zf) return;

        mark(0xda475u);
        gp()[eax] = read(gp()[esp] + 0x18u);
        mark(0xda479u);
        state_.set(ecx, read(gp()[eax] + 0xaau, 1), 1, 0);
        mark(0xda47fu);
        gp()[edx] = 1;
        mark(0xda484u);
        gp()[edx] = flags().shift(gp()[edx], state_.reg(ecx, 1, 0), 4);
        mark(0xda486u);
        flags().logic(state_.reg(edx, 1, 0) & 3u, 1);
        mark(0xda489u);
        if (flags().zf) return;

        mark(0xda48bu);
        gp()[ecx] = gp()[eax];
        mark(0xda48du);
        state_.set(ecx, read(gp()[ecx] + 0x138u, 2), 2, 0);
        state_.push(mark(0xda494u), image_address(0xd9549u, 0xda499u));
        team_policy(state_);
        mark(0xda499u);
        flags().logic(state_.reg(eax, 1, 0), 1);
        mark(0xda49bu);
        if (flags().zf) or_response_flags(0xda49du, 0x10u);
    }
};

template<class State, class TeamPolicy>
void publish_live(State &state, TeamPolicy team_policy) {
    DamageAttributionPublish<State, decltype(nullptr), true>{state, nullptr}.apply(team_policy);
}

} // namespace halo2::native_tu15_damage_attribution_publish
