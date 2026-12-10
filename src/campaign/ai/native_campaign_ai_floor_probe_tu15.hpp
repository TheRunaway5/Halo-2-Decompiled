#pragma once
#include "halo2/native_campaign_ai_navigation_lookup_tu15.hpp"
#include "native_campaign_ai_goal_port_tu15.hpp"

#ifdef HALO2_NATIVE_GOAL_EVALUATION_X86
namespace halo2::campaign_ai_floor_probe {
using namespace goal_tu15;

// 276E10 offsets the requested point along the up vector and casts back
// through it. The resulting floor sector and optional point use the existing
// navigation owners. Only 276EAC delegates to world collision.
class FloorProbe {
    const Port &p_;
    SourcePhysicsWorldRuntimeAbi &abi_;
    std::array<u32, 8> &g_{abi_.gp};
    NativeTu15PhysicsFrameFp fp_;
    const Simd simd_{fp_};
    const NativeCampaignAiPerformCalleeTu15 &ray_;

    static constexpr u32 none = 0xffffffffu;
    static constexpr u32 arithmetic_flags = 0x8d5u;

    template<class T>
    static u32 result_flags(T value) {
        return (value == 0 ? 0x40u : 0u) |
               (value >> (sizeof(T) * 8u - 1u) ? 0x80u : 0u) |
               (std::popcount(u8(value)) % 2 == 0 ? 4u : 0u);
    }
    template<class T>
    void compare_none(T value) {
        const auto result = T(value + 1u);
        const auto flags = result_flags(result) | (value != T(none) ? 1u : 0u) |
                           ((value ^ result ^ T(none)) & 0x10u) |
                           (value == T(T(1) << (sizeof(T) * 8u - 1u)) - 1u ? 0x800u : 0u);
        abi_.eflags = (abi_.eflags & ~arithmetic_flags) | flags;
    }
    template<class T>
    void test(T value) {
        // Logical operations leave AF undefined.
        abi_.eflags = (abi_.eflags & ~(arithmetic_flags & ~0x10u)) | result_flags(value);
    }
    void push(u32 site, u32 value) {
        g_[4] -= 4u;
        p_.w32(site, g_[4], value);
    }
    u32 pop() {
        const auto value = p_.r32(g_[4]);
        g_[4] += 4u;
        return value;
    }
    void restore_point_registers() {
        g_[7] = pop();
        g_[6] = pop();
    }
    void return_to_probe() {
        g_[3] = pop();
        const auto sp = g_[4], next = sp + 0x18u;
        const auto flags = result_flags(next) | (next < sp ? 1u : 0u) |
                           ((sp ^ next ^ 0x18u) & 0x10u) |
                           ((~(sp ^ 0x18u) & (sp ^ next)) >> 31u << 11u);
        abi_.eflags = (abi_.eflags & ~arithmetic_flags) | flags;
        (void)p_.r32(next);
        g_[4] = next + 8u;
    }
    void call_navigation(u32 site, u32 entry, u32 frame) {
        push(site, site + 5u);
        native_campaign_ai_navigation_lookup_call_tu15(p_.memory, entry, abi_, p_.observe);
        if (g_[4] != frame) throw std::runtime_error("Native floor navigation child returned another stack");
    }
    void cast_ray(u32 frame) {
        const auto up = g_[0];
        const auto raise = p_.r32(0x46a0ccu);
        auto shifted = p_.r32(up);
        push(0x276e1fu, g_[3]);
        push(0x276e20u, g_[5]);
        shifted = simd_.mul(shifted, raise);
        push(0x276e25u, g_[6]);
        push(0x276e26u, g_[7]);
        g_[7] = p_.r32(frame + 0x2cu);
        p_.w32(0x276e2fu, frame + 0x10u, simd_.add(shifted, p_.r32(g_[7])));
        shifted = simd_.mul(p_.r32(up + 4u), raise);
        p_.w32(0x276e43u, frame + 0x14u, simd_.add(shifted, p_.r32(g_[7] + 4u)));
        shifted = simd_.mul(p_.r32(up + 8u), raise);
        shifted = simd_.add(shifted, p_.r32(g_[7] + 8u));
        const auto drop = p_.r32(0x46a8d4u);
        p_.w32(0x276e5fu, frame + 0x18u, shifted);
        p_.w32(0x276e6du, frame + 0x1cu, simd_.mul(p_.r32(up), drop));
        auto delta = p_.r32(up + 4u);
        g_[6] = g_[1];
        push(0x276e7au, g_[6]);
        delta = simd_.mul(delta, drop);
        push(0x276e7fu, none);
        p_.w32(0x276e81u, frame + 0x20u, delta);
        delta = p_.r32(up + 8u);
        push(0x276e8cu, none);
        g_[0] = frame + 0x1cu;
        push(0x276e92u, g_[0]);
        g_[1] = frame + 0x10u;
        push(0x276e97u, g_[1]);
        delta = simd_.mul(delta, drop);
        push(0x276e9cu, 0x84000du);
        g_[3] = g_[2];
        g_[5] = none;
        test(none);
        abi_.xmm[0] = {drop, 0, 0, 0};
        abi_.xmm[1] = {delta, 0, 0, 0};
        p_.w32(0x276ea6u, frame + 0x24u, delta);
        push(0x276eacu, 0x276eb1u);
        abi_.floating_point = SourcePhysicsFactoryFloatingPoint{fp_.control_word, fp_.mxcsr};
        abi_.x87_status = fp_.status;
        ray_(0x276eacu, 0x16c620u, abi_);
        if (g_[4] != frame) throw std::runtime_error("Native floor collision returned another stack");
    }

    void world_point(u32 source, u32 x_store, u32 y_store) {
        g_[0] = p_.r32(source);
        g_[2] = g_[3];
        p_.w32(x_store, g_[2], g_[0]);
        g_[1] = p_.r32(source + 4u);
        p_.w32(y_store, g_[2] + 4u, g_[1]);
        g_[0] = p_.r32(source + 8u);
        p_.w32(0x276f83u, g_[2] + 8u, g_[0]);
        p_.w16(0x276f86u, g_[3] + 12u, none);
    }
    void hit_point(u32 frame) {
        g_[1] = p_.r32(g_[6] + 0x40u);
        if (g_[1] == none) {
            g_[6] += 8u;
            world_point(g_[6], 0x276eeau, 0x276eefu);
            return;
        }
        compare_none(g_[1]);
        g_[0] = p_.r32(g_[6] + 0x48u);
        call_navigation(0x276efdu, 0x2185e0u, frame);
        g_[6] += 8u;
        g_[7] = g_[0];
        if (u16(g_[7]) == 0xffffu) {
            g_[2] = p_.r32(g_[6]);
            g_[1] = g_[3];
            p_.w32(0x276f11u, g_[1], g_[2]);
            g_[0] = p_.r32(g_[6] + 4u);
            p_.w32(0x276f16u, g_[1] + 4u, g_[0]);
            g_[2] = p_.r32(g_[6] + 8u);
            p_.w16(0x276f1cu, g_[3] + 12u, g_[7]);
            restore_point_registers();
            g_[0] = g_[5];
            g_[5] = pop();
            p_.w32(0x276f25u, g_[1] + 8u, g_[2]);
            return;
        }
        compare_none(u16(g_[7]));
        g_[1] = g_[6];
        g_[0] = g_[7];
        call_navigation(0x276f33u, 0x218960u, frame);
        if (u8(g_[0])) {
            p_.w16(0x276f3cu, g_[3] + 12u, g_[7]);
            restore_point_registers();
            g_[0] = g_[5];
            g_[5] = pop();
            return;
        }
        g_[1] = p_.r32(g_[6]);
        g_[0] = g_[3];
        p_.w32(0x276f50u, g_[0], g_[1]);
        g_[2] = p_.r32(g_[6] + 4u);
        p_.w32(0x276f55u, g_[0] + 4u, g_[2]);
        g_[1] = p_.r32(g_[6] + 8u);
        restore_point_registers();
        p_.w32(0x276f5du, g_[0] + 8u, g_[1]);
        g_[0] = g_[5];
        g_[5] = pop();
        p_.w16(0x276f63u, g_[3] + 12u, none);
    }

public:
    FloorProbe(const Port &port, SourcePhysicsWorldRuntimeAbi &abi,
               const NativeCampaignAiPerformCalleeTu15 &ray)
        : p_(port), abi_(abi), fp_{abi.floating_point->x87_control_word, abi.x87_status,
                                  abi.floating_point->mxcsr}, ray_(ray) {}

    void run() {
        const auto frame = g_[4] - 0x28u;
        g_[4] -= 0x18u;
        cast_ray(frame);
        if (u8(g_[0])) {
            test(u8(g_[0]));
            g_[0] = p_.r32(g_[6] + 0x48u);
            g_[1] = p_.r32(g_[6] + 0x50u);
            g_[2] = frame + 0x10u;
            push(0x276ec3u, g_[2]);
            push(0x276ec4u, g_[0]);
            g_[0] = p_.r32(g_[6] + 0x3cu);
            push(0x276ec8u, g_[1]);
            g_[1] = p_.r32(g_[6] + 0x40u);
            call_navigation(0x276eccu, 0x202660u, frame);
            g_[5] = g_[0];
            if (g_[3]) hit_point(frame);
        } else if (g_[3]) {
            world_point(g_[7], 0x276f78u, 0x276f7du);
        }
        // The moving-frame branches return through distinct epilogues.
        if (g_[4] == frame) {
            restore_point_registers();
            g_[0] = g_[5];
            g_[5] = pop();
        }
        return_to_probe();
    }
};

inline void call(const Port &p, SourcePhysicsWorldRuntimeAbi &abi,
                 const NativeCampaignAiPerformCalleeTu15 &ray) {
    if (!abi.floating_point || abi.active_mmx || !ray)
        throw std::invalid_argument("Native floor probe requires retained FP and collision");
    FloorProbe(p, abi, ray).run();
}

} // namespace halo2::campaign_ai_floor_probe
#endif
