#pragma once

#include "campaign/native_tu15_level_handles_populate_campaign_systems.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_level_handle_comparator {

template<SourcePhysicsContactImage Image>
constexpr std::uint32_t lookup_entry = Image == SourcePhysicsContactImage::TitleUpdate15 ? 0x1a5e30u : 0x19fb80u;

template<SourcePhysicsContactImage Image>
constexpr std::uint32_t compare_entry = Image == SourcePhysicsContactImage::TitleUpdate15 ? 0x1a61e0u : 0x19ff30u;

// Find the first scenario campaign row whose full handle matches the input.
// Block presence, count and data remain live throughout the scan.
template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State>
void find_scenario_row(State& state) {
    using namespace native_object_tick_detail::boundary;
    using native_level_handles_populate_campaign::ScenarioMetadataHeader;
    using native_level_handles_populate_campaign::CampaignBlockHeader;
    using native_level_handles_populate_campaign::CampaignLevelEntry;
    constexpr auto entry = lookup_entry<Image>;
    constexpr auto scenario_global = Image == SourcePhysicsContactImage::TitleUpdate15 ? 0x4ecc1cu : 0x4e791cu;
    constexpr auto present = offsetof(ScenarioMetadataHeader, campaign_present);
    constexpr auto block = offsetof(ScenarioMetadataHeader, campaign_block);
    constexpr auto count = offsetof(CampaignBlockHeader, count);
    constexpr auto data = offsetof(CampaignBlockHeader, data);
    constexpr auto row_size = sizeof(CampaignLevelEntry);
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    auto& flags = port.flags;
    const auto at = [&](std::uint32_t offset) { port.at(entry+offset); };
    const auto read = [&](std::uint32_t address) { return physics_step_detail::r(state.memory, address); };
    const auto push = [&](std::uint32_t offset, unsigned reg) {
        at(offset); native_crt_stack::push(state, entry+offset, g[reg]);
    };
    const auto finish = [&] {
        g[ebp] = port.pop(entry+0x74u);
        port.ret(entry+0x75u, 4u);
    };
    const auto restore_iteration = [&] {
        g[edi] = port.pop(entry+0x72u);
        g[ebx] = port.pop(entry+0x73u);
        finish();
    };

    push(0u, ebp);
    at(1u); g[ebp] = read(scenario_global);
    at(7u); g[eax] = read(g[ebp]+present);
    at(0xdu); flags.logic(g[eax], 4);
    at(0xfu);
    if (flags.zf) {
        at(0x19u); g[ecx] = flags.logic(0u, 4);
    } else {
        at(0x11u); g[ecx] = read(g[ebp]+block);
        at(0x17u);
    }
    at(0x1bu); g[eax] = flags.logic(0u, 4);
    at(0x1du); flags.logic(g[ecx], 4);
    at(0x1fu);
    if (flags.zf) {
        finish();
        return;
    }

    push(0x21u, ebx);
    at(0x22u); g[ebx] = read(g[ecx]+count);
    push(0x25u, edi);
    at(0x26u); g[edi] = flags.logic(0u, 4);
    at(0x28u); flags.logic(g[ebx], 4);
    at(0x2au);
    if (flags.zf || flags.sf != flags.of) {
        restore_iteration();
        return;
    }

    at(0x2cu); g[eax] = read(g[ebp]+present);
    push(0x32u, esi);
    at(0x33u); g[esi] = flags.logic(0u, 4);
    for (;;) {
        at(0x35u); flags.logic(g[eax], 4);
        at(0x37u);
        if (flags.zf) {
            at(0x41u); g[edx] = flags.logic(0u, 4);
        } else {
            at(0x39u); g[edx] = read(g[ebp]+block);
            at(0x3fu);
        }
        at(0x43u); g[ecx] = flags.logic(0u, 4);
        at(0x45u); flags.logic(g[edx], 4);
        at(0x47u);
        if (!flags.zf) {
            at(0x49u); flags.minus(read(g[edx]+count), g[ecx], 4);
            at(0x4cu);
            if (!flags.zf && flags.sf == flags.of) {
                at(0x4eu); g[ecx] = read(g[edx]+data);
                at(0x51u); g[ecx] = flags.plus(g[ecx], g[esi], 4);
            }
        }
        at(0x53u); g[edx] = read(g[esp]+0x14u);
        at(0x57u); flags.minus(read(g[ecx]), g[edx], 4);
        at(0x59u);
        if (flags.zf) {
            at(0x6fu); g[eax] = g[ecx];
            g[esi] = port.pop(entry+0x71u);
            restore_iteration();
            return;
        }
        at(0x5bu); g[edi] = flags.increment(g[edi], 4, false);
        at(0x5cu); g[esi] = flags.plus(g[esi], row_size, 4);
        at(0x62u); flags.minus(g[edi], g[ebx], 4);
        at(0x64u);
        if (flags.sf == flags.of) break;
    }
    g[esi] = port.pop(entry+0x66u);
    g[edi] = port.pop(entry+0x67u);
    g[ebx] = port.pop(entry+0x68u);
    at(0x69u); g[eax] = flags.logic(0u, 4);
    g[ebp] = port.pop(entry+0x6bu);
    port.ret(entry+0x6cu, 4u);
}

// Sort two full campaign handles by the signed rank of their scenario rows.
// The lookup callee consumes its one argument. The comparator uses cdecl.
template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Lookup>
void compare_scenario_rows(State& state, Lookup lookup) {
    using namespace native_object_tick_detail::boundary;
    constexpr auto entry = compare_entry<Image>;
    constexpr auto rank = 0xc4cu;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    auto& flags = port.flags;
    const auto at = [&](std::uint32_t offset) { port.at(entry+offset); };
    const auto read = [&](std::uint32_t address) { return physics_step_detail::r(state.memory, address); };
    const auto push = [&](std::uint32_t offset, unsigned reg) {
        at(offset); native_crt_stack::push(state, entry+offset, g[reg]);
    };
    const auto find_row = [&](std::uint32_t offset) {
        at(offset);
        native_crt_stack::push(state, entry+offset, entry+offset+5u);
        lookup(state, lookup_entry<Image>, entry+offset);
    };

    at(0u); g[eax] = read(g[esp]+4u);
    at(4u); g[ecx] = read(g[eax]);
    push(6u, esi);
    push(7u, ecx);
    find_row(8u);
    at(0xdu); g[edx] = read(g[esp]+0xcu);
    at(0x11u); g[esi] = g[eax];
    at(0x13u); g[eax] = read(g[edx]);
    push(0x15u, eax);
    find_row(0x16u);
    at(0x1bu); g[ecx] = read(g[esi]+rank);
    at(0x21u); g[eax] = read(g[eax]+rank);
    at(0x27u); flags.minus(g[ecx], g[eax], 4);
    g[esi] = port.pop(entry+0x29u);
    at(0x2au);
    if (!flags.zf && flags.sf == flags.of) {
        at(0x2cu); g[eax] = 1u;
        port.ret(entry+0x31u, 0u);
        return;
    }
    at(0x32u); g[edx] = flags.logic(0u, 4);
    at(0x34u); flags.minus(g[ecx], g[eax], 4);
    at(0x36u); set_low_byte(g[edx], flags.sf == flags.of);
    at(0x39u); g[edx] = flags.increment(g[edx], 4, true);
    at(0x3au); g[eax] = g[edx];
    port.ret(entry+0x3cu, 0u);
}

} // namespace halo2::native_tu15_level_handle_comparator
