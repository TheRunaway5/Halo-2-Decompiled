#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_tu15_effect_transform_e7f30 {
using physics_step_detail::FpScope;
using physics_world_runtime_detail::WorldState;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edi;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::esp;

inline constexpr std::uint32_t entry = 0xe7f30u;
inline constexpr std::uint32_t object_transform_call = 0xe7f5au;
inline constexpr std::uint32_t object_transform_return = 0xe7f5fu;
inline constexpr std::uint32_t object_transform = 0xbc190u;
inline constexpr std::uint32_t attachment_call = 0xe7f61u;
inline constexpr std::uint32_t attachment_return = 0xe7f66u;
inline constexpr std::uint32_t attachment = 0x1d5f80u;

class EffectTransform {
    WorldState &state;
    decltype(WorldState::gp) &gp = state.gp;
    decltype(WorldState::xmm) &xmm = state.xmm;

    void at(std::uint32_t site) { state.instruction_literal(site); }
    std::uint32_t local(std::uint32_t offset) const { return gp[esp] + offset; }
    std::uint32_t read(std::uint32_t site, std::uint32_t address, unsigned width = 4) {
        at(site);
        return physics_step_detail::r(state.memory, address, width);
    }
    void write(std::uint32_t site, std::uint32_t address, std::uint32_t value) {
        at(site);
        physics_step_detail::w(state.memory, state.observe, site, address, 4, value);
    }
    __m128 scalar(std::uint32_t site, std::uint32_t address) {
        return _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(read(site, address))));
    }
    void store_scalar(std::uint32_t site, std::uint32_t address, __m128 value) {
        write(site, address, std::uint32_t(_mm_cvtsi128_si32(_mm_castps_si128(value))));
    }
    void push(std::uint32_t site, std::uint32_t word) {
        at(site);
        native_two_bone_solve::push_word(state, site, word);
    }
    void call(std::uint32_t site, std::uint32_t target, std::uint32_t continuation) {
        push(site, continuation);
        state.required(site, target, false);
    }
    void finish(std::uint32_t adjust_site, std::uint32_t return_site) {
        at(adjust_site);
        gp[esp] = state.flags.plus(gp[esp], 0x34u, 4);
        at(return_site);
        state.pop();
    }

    void scale_comparison(std::uint32_t site) {
        state.flags.scalar_compare(xmm[6], scalar(site, 0x46a0d0u), true);
    }
    void load_scale_flags(std::uint32_t lahf_site, std::uint32_t test_site) {
        at(lahf_site);
        state.set(eax, state.flags.bits() | 2u, 1, 8);
        at(test_site);
        state.flags.logic(state.reg(eax, 1, 8) & 0x44u, 1);
    }

    void copy_unattached() {
        gp[edx] = read(0xe80e1u, local(0x28u));
        gp[eax] = read(0xe80e5u, local(0x2cu));
        gp[ecx] = read(0xe80e9u, local(0x30u));
        write(0xe80edu, gp[esi], gp[edx]);
        gp[edx] = read(0xe80efu, 0x474d04u);
        write(0xe80f5u, gp[esi] + 4u, gp[eax]);
        write(0xe80f8u, gp[esi] + 8u, gp[ecx]);
        gp[eax] = read(0xe80fbu, gp[edx]);
        write(0xe80fdu, gp[ebx], gp[eax]);
        gp[ecx] = read(0xe80ffu, gp[edx] + 4u);
        write(0xe8102u, gp[ebx] + 4u, gp[ecx]);
        gp[edx] = read(0xe8105u, gp[edx] + 8u);
        write(0xe8108u, gp[ebx] + 8u, gp[edx]);
        finish(0xe810bu, 0xe810eu);
    }

    void transform_attachment() {
        xmm[6] = scalar(0xe7f6fu, local(0u));
        scale_comparison(0xe7f74u);
        xmm[3] = scalar(0xe7f7bu, gp[esi]);
        xmm[4] = scalar(0xe7f7fu, gp[esi] + 4u);
        xmm[5] = scalar(0xe7f84u, gp[esi] + 8u);
        load_scale_flags(0xe7f89u, 0xe7f8au);
        at(0xe7f8du);
        if (state.flags.pf) {
            at(0xe7f8fu); xmm[0] = xmm[6];
            at(0xe7f92u); xmm[0] = ordered_mul_ss(xmm[0], xmm[3]);
            at(0xe7f96u); xmm[3] = xmm[0];
            at(0xe7f99u); xmm[0] = xmm[6];
            at(0xe7f9cu); xmm[0] = ordered_mul_ss(xmm[0], xmm[4]);
            at(0xe7fa0u); xmm[4] = xmm[0];
            at(0xe7fa3u); xmm[0] = xmm[6];
            at(0xe7fa6u); xmm[0] = ordered_mul_ss(xmm[0], xmm[5]);
            at(0xe7faau); xmm[5] = xmm[0];
        }

        xmm[0] = scalar(0xe7fadu, local(0x1cu));
        xmm[2] = scalar(0xe7fb3u, local(0x10u));
        xmm[7] = scalar(0xe7fb9u, local(0x14u));
        scale_comparison(0xe7fbfu);
        at(0xe7fc6u); xmm[2] = ordered_mul_ss(xmm[2], xmm[4]);
        at(0xe7fcau); xmm[1] = xmm[0];
        at(0xe7fcdu); xmm[1] = ordered_mul_ss(xmm[1], xmm[5]);
        at(0xe7fd1u); xmm[1] = ordered_add_ss(xmm[1], xmm[2]);
        xmm[2] = scalar(0xe7fd5u, local(4u));
        at(0xe7fdbu); xmm[2] = ordered_mul_ss(xmm[2], xmm[3]);
        at(0xe7fdfu); xmm[1] = ordered_add_ss(xmm[1], xmm[2]);
        xmm[1] = ordered_add_ss(xmm[1], scalar(0xe7fe3u, local(0x28u)));
        at(0xe7fe9u); xmm[7] = ordered_mul_ss(xmm[7], xmm[4]);
        store_scalar(0xe7fedu, gp[esi], xmm[1]);
        xmm[1] = scalar(0xe7ff1u, local(0x20u));
        at(0xe7ff7u); xmm[2] = xmm[1];
        at(0xe7ffau); xmm[2] = ordered_mul_ss(xmm[2], xmm[5]);
        at(0xe7ffeu); xmm[2] = ordered_add_ss(xmm[2], xmm[7]);
        xmm[7] = scalar(0xe8002u, local(8u));
        at(0xe8008u); xmm[7] = ordered_mul_ss(xmm[7], xmm[3]);
        at(0xe800cu); xmm[2] = ordered_add_ss(xmm[2], xmm[7]);
        xmm[2] = ordered_add_ss(xmm[2], scalar(0xe8010u, local(0x2cu)));
        store_scalar(0xe8016u, gp[esi] + 4u, xmm[2]);
        xmm[2] = scalar(0xe801bu, local(0x24u));
        at(0xe8021u); xmm[7] = xmm[2];
        at(0xe8024u); xmm[7] = ordered_mul_ss(xmm[7], xmm[5]);
        xmm[5] = scalar(0xe8028u, local(0x18u));
        at(0xe802eu); xmm[5] = ordered_mul_ss(xmm[5], xmm[4]);
        xmm[4] = scalar(0xe8032u, local(0xcu));
        at(0xe8038u); xmm[7] = ordered_add_ss(xmm[7], xmm[5]);
        at(0xe803cu); xmm[4] = ordered_mul_ss(xmm[4], xmm[3]);
        at(0xe8040u); xmm[7] = ordered_add_ss(xmm[7], xmm[4]);
        xmm[7] = ordered_add_ss(xmm[7], scalar(0xe8044u, local(0x30u)));
        load_scale_flags(0xe804au, 0xe804bu);
        store_scalar(0xe804eu, gp[esi] + 8u, xmm[7]);

        // Output vectors can alias. Read this vector after publishing the
        // transformed point, in the order of the original scalar accesses.
        xmm[3] = scalar(0xe8053u, gp[ebx]);
        xmm[4] = scalar(0xe8057u, gp[ebx] + 4u);
        xmm[5] = scalar(0xe805cu, gp[ebx] + 8u);
        at(0xe8061u);
        if (state.flags.pf) {
            at(0xe8063u); xmm[3] = ordered_mul_ss(xmm[3], xmm[6]);
            at(0xe8067u); xmm[4] = ordered_mul_ss(xmm[4], xmm[6]);
            at(0xe806bu); xmm[5] = ordered_mul_ss(xmm[5], xmm[6]);
        }
        xmm[6] = scalar(0xe806fu, local(0x10u));
        at(0xe8075u); xmm[0] = ordered_mul_ss(xmm[0], xmm[5]);
        at(0xe8079u); xmm[6] = ordered_mul_ss(xmm[6], xmm[4]);
        at(0xe807du); xmm[0] = ordered_add_ss(xmm[0], xmm[6]);
        xmm[6] = scalar(0xe8081u, local(4u));
        at(0xe8087u); xmm[6] = ordered_mul_ss(xmm[6], xmm[3]);
        at(0xe808bu); xmm[0] = ordered_add_ss(xmm[0], xmm[6]);
        store_scalar(0xe808fu, gp[ebx], xmm[0]);
        xmm[0] = scalar(0xe8093u, local(0x14u));
        at(0xe8099u); xmm[0] = ordered_mul_ss(xmm[0], xmm[4]);
        at(0xe809du); xmm[1] = ordered_mul_ss(xmm[1], xmm[5]);
        at(0xe80a1u); xmm[1] = ordered_add_ss(xmm[1], xmm[0]);
        xmm[0] = scalar(0xe80a5u, local(8u));
        at(0xe80abu); xmm[0] = ordered_mul_ss(xmm[0], xmm[3]);
        at(0xe80afu); xmm[1] = ordered_add_ss(xmm[1], xmm[0]);
        xmm[0] = scalar(0xe80b3u, local(0x18u));
        at(0xe80b9u); xmm[0] = ordered_mul_ss(xmm[0], xmm[4]);
        at(0xe80bdu); xmm[2] = ordered_mul_ss(xmm[2], xmm[5]);
        at(0xe80c1u); xmm[2] = ordered_add_ss(xmm[2], xmm[0]);
        xmm[0] = scalar(0xe80c5u, local(0xcu));
        at(0xe80cbu); xmm[0] = ordered_mul_ss(xmm[0], xmm[3]);
        at(0xe80cfu); xmm[2] = ordered_add_ss(xmm[2], xmm[0]);
        store_scalar(0xe80d3u, gp[ebx] + 4u, xmm[1]);
        store_scalar(0xe80d8u, gp[ebx] + 8u, xmm[2]);
        finish(0xe80ddu, 0xe80e0u);
    }

public:
    explicit EffectTransform(WorldState &s) : state(s) {}
    void run() {
        gp[edx] = read(entry, 0x4ecbd0u);
        gp[edx] = read(0xe7f36u, gp[edx] + 0x44u);
        at(0xe7f39u); gp[ecx] = gp[eax];
        at(0xe7f3bu); gp[ecx] = state.flags.logic(gp[ecx] & 0xffffu, 4);
        at(0xe7f41u); gp[ecx] *= 3u;
        gp[ecx] = read(0xe7f44u, gp[edx] + gp[ecx] * 4u + 8u);
        at(0xe7f48u); gp[esp] = state.flags.minus(gp[esp], 0x34u, 4);
        push(0xe7f4bu, gp[edi]);
        const auto offset = std::uint16_t(read(0xe7f4cu, gp[ecx] + 0x12au, 2));
        gp[edi] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(offset)));
        at(0xe7f53u); gp[edi] = state.flags.plus(gp[edi], gp[ecx], 4);
        at(0xe7f55u); gp[ecx] = local(4u);
        push(0xe7f59u, gp[ecx]);
        call(object_transform_call, object_transform, object_transform_return);
        push(object_transform_return, gp[ebx]);
        push(0xe7f60u, gp[esi]);
        call(attachment_call, attachment, attachment_return);
        at(attachment_return); state.flags.logic(state.reg(eax, 1), 1);
        at(0xe7f68u); gp[edi] = state.pop();
        at(0xe7f69u);
        if (state.flags.zf)
            copy_unattached();
        else
            transform_attachment();
    }
};

inline void run(SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi,
    SourcePhysicsFactoryFloatingPoint fp, const SourcePhysicsWorldRuntimeServices &services,
    const SourcePhysicsContactRecordObserver &observe) {
    FpScope controls(fp);
    WorldState state{memory, observe, services, SourcePhysicsContactImage::TitleUpdate15};
    state.load(abi);
    try {
        EffectTransform(state).run();
    } catch (...) {
        abi = state.save();
        throw;
    }
    abi = state.save();
}
} // namespace halo2::native_tu15_effect_transform_e7f30
