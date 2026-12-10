#pragma once
#include "halo2/physics_world_runtime.hpp"
#include <bit>
#include <cstdint>

namespace halo2::campaign_ai_special_link {
using U = std::uint32_t;

struct Decision {
    U link, table, bit, masked;
    bool device_link, checked;

    bool blocked() const { return checked && !masked; }
};

struct ValueFrame {
    void save() const {}
    void enter_device_field() const {}
    void leave_device_field() const {}
};

// 202970 selects the first kind-7 link. Its 186E30 child resolves the
// device's bit field from the current BSP's signed device group.
template<class Port, class Frame>
Decision decide(const Port &p, U sector, U navigation, const Frame &frame) {
    constexpr U none = 0xffffffffu;
    const auto signed_link = [&](U at) {
        return U(std::bit_cast<std::int16_t>(std::uint16_t(p.r16(at))));
    };
    auto link = signed_link(sector + 2u);
    if (link == none) return {none, navigation, 0, 0, false, false};
    const auto links = p.r32(navigation + 0x3cu);
    U record;
    for (;;) {
        record = links + link * 20u;
        if (p.r16(record) == 7u) break;
        link = signed_link(record + 2u);
        if (link == none) return {none, links, 0, 0, false, false};
    }

    const auto devices = p.r32(p.r32(p.r32(0x4ecc18u) + 0x18u) + 0x2cu);
    frame.save();
    const auto device = devices + p.r32(record + 4u) * 8u;
    if (!(p.r8(device + 4u) & 8u)) return {record, device, 0, 0, true, false};
    const auto argument = p.r32(record + 8u);
    const auto bit = p.r8(device + 5u);
    frame.enter_device_field();
    const auto group = signed_link(0x474c24u);
    const auto base = p.r32(0x4f9b50u);
    const auto field = argument == none ? (group << 5u) + base + 1u
                                        : (group << 10u) + base + argument + 0x201u;
    frame.leave_device_field();
    const auto masked = p.r32(field + (bit >> 5u) * 4u) & (1u << (bit & 31u));
    return {record, device, bit, masked, true, true};
}

// The obstacle probe owns a retained source frame. Its call boundary
// preserves the real saved words and leaves its caller the original AL.
template<class Port>
void call(const Port &p, SourcePhysicsWorldRuntimeAbi &abi) {
    const U stack = abi.gp[4];
    struct Frame {
        const Port &p;
        U stack, ebx, esi;

        void save() const {
            p.w32(0x2029a3u, stack - 4u, ebx);
            p.w32(0x2029a4u, stack - 8u, esi);
        }
        void enter_device_field() const { p.w32(0x2029bbu, stack - 12u, 0x2029c0u); }
        void leave_device_field() const { (void)p.r32(stack - 12u); }
    };
    auto &gp = abi.gp;
    const auto result = decide(p, gp[1], gp[2], Frame{p, stack, gp[3], gp[6]});
    gp[0] &= 0xffffff00u;
    gp[1] = result.link;
    gp[2] = result.table;
    constexpr U arithmetic_flags = 0x8d5u;
    if (result.checked) {
        gp[0] = ((0u - result.masked) & 0xffffff00u) | U(result.blocked());
        gp[1] = result.bit & 31u;
        gp[2] = result.bit >> 5u;
        abi.eflags = (abi.eflags & ~arithmetic_flags) | (result.masked ? 0x55u : 0u);
    } else {
        // CMP on the absent-link arm defines AF. TEST on the disabled
        // device arm leaves AF unspecified.
        const U defined = result.device_link ? arithmetic_flags & ~0x10u : arithmetic_flags;
        abi.eflags = (abi.eflags & ~defined) | 0x44u;
    }
    if (result.device_link) {
        gp[6] = p.r32(stack - 8u);
        gp[3] = p.r32(stack - 4u);
    }
    (void)p.r32(stack);
    gp[4] += 4u;
}

} // namespace halo2::campaign_ai_special_link
