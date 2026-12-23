#pragma once
#include "physics/runtime/native_tu15_frame_stores.hpp"
#include "physics/runtime/native_tu15_update_service.hpp"
#include "physics/runtime/native_tu15_frame_root_flag.hpp"
#include "pstencil/native_tu15_light_pool_update_systems.hpp"

namespace halo2::native_update_common::actions {
using moves::add_ss;
namespace light_pool = native_light_pool_update;

template<Word Entry, class State, class Route>
struct LightStateService : Service<Entry, State, Route> {
    static_assert(Entry == light_pool::light_update_target);
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::call;
    using Light = light_pool::LightDatumLayout;
    decltype((s.xmm)) x = s.xmm;
    static constexpr Word base_scale = 0xcc, scale = 0xd0, primary = 0xd4, secondary = 0xe0;
    static constexpr Word intensity = 0xec, radius = 0xc4, fade = 0xc8;
    static constexpr Word one = 0x46a0d0;

    void owner() {
        if (!flags.zf) {
            g[edx] = f.read(0xc2d03, light_pool::object_headers_global);
            g[edx] = f.read(0xc2d09, g[edx] + 68);
            f.store(0xc2d0c, g[esp] + 16, g[eax]);
            g[eax] = this->object_offset(g[eax]);
            g[eax] = f.body(0xc2d18, g[edx], g[eax]);
            f.store(0xc2d1c, g[esp] + 24, g[eax]);
        } else {
            g[eax] = f.read(0xc2d22, g[ebp] + offsetof(Light, secondary_object_datum));
            if (!flags.minus(g[eax], g[ecx], 4)) return;
            f.store(0xc2d29, g[esp] + 16, g[eax]);
            g[eax] = flags.logic(g[eax] & 0xffff, 4);
            g[edx] = g[eax]*3;
            g[eax] = f.read(0xc2d35, light_pool::object_headers_global);
            g[eax] = f.read(0xc2d3a, g[eax] + 68);
            g[edx] = f.body(0xc2d3d, g[eax], g[edx]);
            f.store(0xc2d41, g[esp] + 24, g[edx]);
        }
    }

    // Construct four RGBA endpoints in the guest frame. The source
    // interleaves reads and writes, including when a light aliases this frame.
    void endpoints() {
        g[eax] = f.read(0xc2d4f, 0x474c70);
        {
            const Fields color(s.memory, g[eax], 12);
            g[ecx] = f.field(0xc2d54, color, 0);
            g[edx] = f.field(0xc2d56, color, 4);
            g[eax] = f.field(0xc2d59, color, 8);
        }
        x[0] = f.scalar(0xc2d5c, one);
        f.store(0xc2d64, g[esp] + 28, g[ecx]);
        f.store(0xc2d68, g[esp] + 32, g[edx]);
        g[ecx] = g[ebx] + 88;
        g[edx] = f.read(0xc2d6f, g[ecx]);
        f.store(0xc2d71, g[esp] + 36, g[eax]);
        {
            const Fields yz(s.memory, g[ecx] + 4, 8);
            g[eax] = f.field(0xc2d75, yz, 0);
            g[ecx] = f.field(0xc2d78, yz, 4);
        }
        f.store(0xc2d7b, g[esp] + 60, g[edx]);
        f.store(0xc2d7f, g[esp] + 64, g[eax]);
        g[edx] = g[ebx] + 100;
        g[eax] = f.read(0xc2d86, g[edx]);
        f.store(0xc2d88, g[esp] + 68, g[ecx]);
        {
            const Fields yz(s.memory, g[edx] + 4, 8);
            g[ecx] = f.field(0xc2d8c, yz, 0);
            g[edx] = f.field(0xc2d8f, yz, 4);
        }
        f.store(0xc2d92, g[esp] + 44, g[eax]);
        g[eax] = g[ebx] + 64;
        f.store(0xc2d99, g[esp] + 48, g[ecx]);
        g[ecx] = f.read(0xc2d9d, g[eax]);
        f.store(0xc2d9f, g[esp] + 52, g[edx]);
        {
            const Fields yz(s.memory, g[eax] + 4, 8);
            g[edx] = f.field(0xc2da3, yz, 0);
            g[eax] = f.field(0xc2da6, yz, 4);
        }
        g[ebx] = flags.plus(g[ebx], 76, 4);
        f.store(0xc2dac, g[esp] + 92, g[ecx]);
        g[ecx] = f.read(0xc2db0, g[ebx]);
        f.store(0xc2db2, g[esp] + 96, g[edx]);
        g[edx] = f.read(0xc2db6, g[ebx] + 4);
        f.store(0xc2db9, g[esp] + 100, g[eax]);
        g[eax] = f.read(0xc2dbd, g[ebx] + 8);
        f.store(0xc2dc0, g[esp] + 76, g[ecx]);
        g[ecx] = f.read(0xc2dc4, g[ebp] + 80);
        g[ebx] = g[ebp] + scale;
        f.push(0xc2dcd, g[ebx]);
        f.store(0xc2dce, g[esp] + 84, g[edx]);
        g[edx] = f.read(0xc2dd2, g[esp] + 20);
        f.push(0xc2dd6, g[ecx]); f.push(0xc2dd7, g[edx]);
        const Word alpha = fp::u(_mm_cvtss_f32(x[0]));
        const native_frame_stores::Field colors[]{{0xc2dd8,52,4,alpha}, {0xc2dde,68,4,alpha},
            {0xc2de4,96,4,g[eax]}, {0xc2de8,84,4,alpha}, {0xc2dee,100,4,alpha}};
        native_frame_stores::publish(f, g[esp], colors);
    }
    void animated() {
        endpoints();
        call(0xc2df4, 0xbcb70);
        g[edi] = signed_word(f.read(0xc2df9, g[ebp] + 86, 2));
        g[eax] = f.read(0xc2dfd, g[esp] + 16);
        g[esi] = g[esp] + 28;
        call(0xc2e05, 0xbcd80);
        x[7] = f.scalar(0xc2e0a, g[ebx]);
        g[eax] = g[esp] + 40;
        f.push(0xc2e12, g[eax]);
        g[ebx] = g[esi];
        g[esi] = f.read(0xc2e15, g[esp] + 24);
        g[eax] = f.read(0xc2e19, g[esi] + 52);
        g[edx] = g[esp] + 60;
        g[ecx] = g[ebp] + primary;
        f.push(0xc2e26, g[edx]);
        call(0xc2e27, 0x134870);
        x[7] = f.scalar(0xc2e2c, g[ebp] + scale);
        g[eax] = g[esp] + 72;
        f.push(0xc2e38, g[eax]);
        g[eax] = f.read(0xc2e39, g[esi] + 52);
        g[edx] = g[esp] + 92;
        g[ecx] = g[ebp] + secondary;
        f.push(0xc2e46, g[edx]);
        call(0xc2e47, 0x134870);
        x[0] = f.scalar(0xc2e4c, g[ebp] + scale);
        x[1] = f.scalar(0xc2e54, one);
        x[2] = f.scalar(0xc2e5c, g[esi] + 116);
        x[1] = _mm_sub_ss(x[1], x[0]);
        x[1] = mul_ss(x[1], f.scalar(0xc2e65, g[esi] + 112));
        g[edi] = g[ebp] + intensity;
        x[2] = mul_ss(x[2], x[0]);
        x[1] = add_ss(x[1], x[2]);
        f.write_scalar(0xc2e78, g[edi], x[1]);
        g[ebx] = g[esi];
    }
    void timed() {
        g[eax] = f.read(0xc2e8d, light_pool::game_time_globals_addr);
        g[ecx] = f.read(0xc2e92, g[eax] + 8);
        g[ecx] = flags.minus(g[ecx], f.read(0xc2e95, g[ebp] + offsetof(Light, creation_tick)), 4);
        g[edx] = signed_word(f.read(0xc2e98, g[eax] + 2, 2));
        s.set(eax, f.read(0xc2e9c, g[ebx] + 182, 2), 2);
        x[1] = _mm_cvtsi32_ss(x[1], std::int32_t(g[edx]));
        x[1] = mul_ss(x[1], f.scalar(0xc2ea7, g[ebx] + 176));
        x[0] = _mm_cvtsi32_ss(x[0], std::int32_t(g[ecx]));
        x[0] = _mm_div_ss(x[0], x[1]);
        call(0xc2eb7, 0x17f8a0);
        x[7] = f.scalar(0xc2ebc, one);
        x[5] = _mm_sub_ss(x[7], x[0]);
        x[5] = mul_ss(x[5], f.scalar(0xc2ecb, g[ebp] + base_scale));
        f.write_scalar(0xc2ed3, g[ebp] + scale, x[5]);
        g[eax] = f.read(0xc2edb, g[ebx] + 52);
        g[edi] = g[ebp] + primary;
        g[esi] = g[ebx] + 100;
        g[ecx] = g[ebx] + 88;
        call(0xc2eea, 0x134730);
        g[eax] = f.read(0xc2eef, g[ebx] + 52);
        x[5] = f.scalar(0xc2ef2, g[ebp] + scale);
        g[edi] = g[ebp] + secondary;
        g[esi] = g[ebx] + 76;
        g[ecx] = g[ebx] + 64;
        call(0xc2f06, 0x134730);
        x[0] = f.scalar(0xc2f0b, g[ebp] + scale);
        x[1] = f.scalar(0xc2f13, g[ebx] + 116);
        x[7] = _mm_sub_ss(x[7], x[0]);
        x[7] = mul_ss(x[7], f.scalar(0xc2f1c, g[ebx] + 112));
        g[edi] = g[ebp] + intensity;
        x[1] = mul_ss(x[1], x[0]);
        x[7] = add_ss(x[7], x[1]);
        f.write_scalar(0xc2f2f, g[edi], x[7]);
    }
    void constant() {
        g[eax] = f.read(0xc2f35, g[ebp] + base_scale);
        f.store(0xc2f3b, g[ebp] + scale, g[eax]);
        g[ecx] = g[ebx] + 100;
        g[edx] = f.read(0xc2f44, g[ecx]);
        g[eax] = g[ebp] + primary;
        f.store(0xc2f4c, g[eax], g[edx]);
        g[edx] = f.read(0xc2f4e, g[ecx] + 4);
        f.store(0xc2f51, g[eax] + 4, g[edx]);
        g[ecx] = f.read(0xc2f54, g[ecx] + 8);
        f.store(0xc2f57, g[eax] + 8, g[ecx]);
        g[edx] = g[ebx] + 76;
        g[ecx] = f.read(0xc2f5d, g[edx]);
        g[eax] = g[ebp] + secondary;
        f.store(0xc2f65, g[eax], g[ecx]);
        g[ecx] = f.read(0xc2f67, g[edx] + 4);
        f.store(0xc2f6a, g[eax] + 4, g[ecx]);
        g[edx] = f.read(0xc2f6d, g[edx] + 8);
        f.store(0xc2f70, g[eax] + 8, g[edx]);
        g[eax] = f.read(0xc2f73, g[ebx] + 116);
        g[edi] = g[ebp] + intensity;
        f.store(0xc2f7c, g[edi], g[eax]);
    }

    void curves() {
        g[edx] = f.read(0xc2f7e, g[ebp] + scale);
        g[eax] = f.read(0xc2f84, g[esp] + 108);
        g[ecx] = g[ebp] + 240;
        f.push(0xc2f8e, g[ecx]); f.push(0xc2f8f, g[edi]);
        f.push(0xc2f90, g[edx]); f.push(0xc2f91, g[eax]);
        g[esi] = g[ebp] + primary;
        g[ecx] = g[ebx] + 192;
        g[eax] = g[esi];
        call(0xc2fa0, 0xc2b30);
    }
    bool has_fade() {
        g[eax] = f.read(0xc2fa5, g[esp] + 24);
        flags.logic(g[eax], 4);
        x[1] = _mm_setzero_ps();
        f.write_scalar(0xc2fae, g[ebp] + fade, x[1]);
        if (flags.zf) return false;
        g[ecx] = f.read(0xc2fbc, g[esp] + 16);
        call(0xc2fc0, 0xbcfb0);
        g[edx] = f.read(0xc2fc5, light_pool::object_headers_global);
        g[eax] = flags.logic(g[eax] & 0xffff, 4);
        g[ecx] = g[eax]*3;
        g[eax] = f.read(0xc2fd3, g[edx] + 68);
        g[eax] = f.body(0xc2fd6, g[eax], g[ecx]);
        s.set(ecx, f.read(0xc2fda, g[eax] + 170, 1), 1);
        g[edx] = flags.shift(1, g[ecx] & 255, 4);
        if (!flags.logic(g[edx] & 3, 1)) return false;
        x[0] = f.scalar(0xc2ff0, g[eax] + 0x2b0);
        flags.scalar_compare(x[0], x[1], false);
        if (flags.cf || flags.zf) return false;
        g[ecx] = f.read(0xc3001, g[ebp] + offsetof(Light, tag_datum));
        g[edx] = f.read(0xc3004, light_pool::tag_instances_global);
        g[ecx] = this->tag_offset(g[ecx]);
        g[ecx] = this->tag(0xc3013, g[edx], g[ecx]);
        flags.minus(f.read(0xc3017, g[ecx], 1), 0, 1);
        return !flags.sf;
    }
    void dim() {
        flags.scalar_compare(x[1], x[0], false);
        x[2] = f.scalar(0xc3023, one);
        if (!flags.cf && !flags.zf) x[3] = x[1];
        else {
            x[0] = f.scalar(0xc3032, g[eax] + 0x2b0);
            flags.scalar_compare(x[0], x[2], false);
            x[3] = (!flags.cf && !flags.zf) ? x[2] : x[0];
        }
        f.write_scalar(0xc3045, g[ebp] + fade, x[3]);
        x[0] = _mm_sub_ss(x[2], x[3]);
        x[3] = f.scalar(0xc3054, g[esi]);
        x[3] = mul_ss(x[3], x[0]);
        f.write_scalar(0xc305c, g[esi], x[3]);
        for (Word i = 0; i < 3; ++i) {
            const Word address = g[ebp] + primary + 4 + i*4;
            x[3] = f.scalar(0xc3060 + 20*i, address);
            x[3] = mul_ss(x[3], x[0]);
            f.write_scalar(0xc306c + 20*i, address, x[3]);
        }
        x[3] = x[0];
        {
            const Fields yz(s.memory, g[ebp] + secondary + 4, 8);
            x[3] = mul_ss(x[3], _mm_set_ss(fp::f(f.field(0xc309f, yz, 0))));
            x[0] = mul_ss(x[0], _mm_set_ss(fp::f(f.field(0xc30a7, yz, 4))));
        }
        f.write_scalar(0xc30af, g[ebp] + secondary + 4, x[3]);
        f.write_scalar(0xc30b7, g[ebp] + secondary + 8, x[0]);
    }
    // TU1.5 checks the next channel before publishing the previous one.
    // Two results spill to scratch, the remaining four stay in registers.
    void clamp_spill(Word address, Word offset, Word zero_pc, Word load_pc,
                     Word one_pc, Word reload_pc, Word value_pc) {
        if (!flags.cf && !flags.zf) f.write_scalar(zero_pc, g[esp] + offset, x[1]);
        else {
            x[0] = f.scalar(load_pc, address);
            flags.scalar_compare(x[0], x[2], false);
            if (!flags.cf && !flags.zf) f.write_scalar(one_pc, g[esp] + offset, x[2]);
            else {
                x[0] = f.scalar(reload_pc, address);
                f.write_scalar(value_pc, g[esp] + offset, x[0]);
            }
        }
    }
    void clamp_colors() {
        if (has_fade()) dim();
        else x[2] = f.scalar(0xc30c1, one);
        flags.scalar_compare(x[1], f.scalar(0xc30c9, g[esi]), false);
        clamp_spill(g[esi], 20, 0xc30ce, 0xc30d6, 0xc30df, 0xc30e7, 0xc30eb);
        flags.scalar_compare(x[1], f.scalar(0xc30f1, g[ebp] + primary + 4), false);
        x[0] = f.scalar(0xc30f8, g[esp] + 20);
        f.write_scalar(0xc30fe, g[esi], x[0]);
        clamp_spill(g[ebp] + primary + 4, 24, 0xc3104, 0xc310c, 0xc3119, 0xc3121, 0xc3129);
        flags.scalar_compare(x[1], f.scalar(0xc312f, g[ebp] + primary + 8), false);
        x[0] = f.scalar(0xc3136, g[esp] + 24);
        f.write_scalar(0xc313c, g[ebp] + primary + 4, x[0]);
        for (Word i = 0; i < 4; ++i) {
            const Word address = g[ebp] + primary + 8 + 4*i;
            const Word pc = 0xc314b + 41*i;
            auto &channel = x[7-i];
            if (!flags.cf && !flags.zf) channel = x[1];
            else {
                x[0] = f.scalar(pc, address);
                flags.scalar_compare(x[0], x[2], false);
                channel = !flags.cf && !flags.zf ? x[2] : x[0];
            }
            if (i != 3) {
                flags.scalar_compare(x[1], f.scalar(pc + 19, address + 4), false);
                f.write_scalar(pc + 26, address, channel);
            }
        }
    }
    bool different(__m128 value) {
        flags.scalar_compare(value, x[1], true);
        s.set(eax, flags.bits() | 2, 1, 8);
        flags.logic((g[eax] >> 8) & 0x44, 1);
        return flags.pf;
    }
    bool active() {
        x[0] = f.scalar(0xc31d9, g[edi]);
        x[0] = mul_ss(x[0], f.scalar(0xc31dd, 0x46a11c));
        flags.scalar_compare(x[1], x[0], false);
        f.write_scalar(0xc31e8, g[ebp] + secondary + 8, x[4]);
        if (!flags.cf && !flags.zf) x[0] = x[1];
        else {
            x[3] = f.scalar(0xc31f7, 0x46a120);
            flags.scalar_compare(x[0], x[3], false);
            if (!flags.cf && !flags.zf) x[0] = x[3];
        }
        x[2] = _mm_sub_ss(x[2], f.scalar(0xc3207, g[ebp] + scale));
        s.set(ecx, f.read(0xc320f, g[ebp] + offsetof(Light, flags), 2), 2);
        flags.logic(g[ecx] & 1, 1);
        f.write_scalar(0xc3216, g[edi], x[0]);
        {
            const Fields radii(s.memory, g[ebx] + 8, 8);
            x[0] = _mm_set_ss(fp::f(f.field(0xc321a, radii, 4)));
            x[2] = mul_ss(x[2], _mm_set_ss(fp::f(f.field(0xc321f, radii, 0))));
        }
        x[0] = mul_ss(x[0], f.scalar(0xc3224, g[ebp] + scale));
        x[2] = add_ss(x[2], x[0]);
        f.write_scalar(0xc3230, g[ebp] + radius, x[2]);
        if (flags.zf) return false;
        flags.scalar_compare(x[2], x[1], false);
        if (flags.cf || flags.zf) return false;
        x[0] = f.scalar(0xc3247, g[esp] + 20);
        if (different(x[0])) return true;
        x[0] = f.scalar(0xc3256, g[esp] + 24);
        return different(x[0]) || different(x[7]) || different(x[6]) || different(x[5]) || different(x[4]);
    }
    bool register_light() {
        if (flags.logic(g[ecx] & 2, 1)) return false;
        g[esi] = f.read(0xc328e, g[esp] + 16);
        g[ecx] = flags.logic(g[ecx] | 2, 4);
        flags.minus(g[esi], none, 4);
        f.store(0xc3298, g[ebp] + offsetof(Light, flags), g[ecx], 2);
        if (!flags.zf) {
            g[ecx] = g[esi]; call(0xc32a0, 0xbbd10);
            if (flags.logic(g[eax], 1)) return false;
            g[eax] = g[esi];
            if (!native_frame_root_flag::transfer_port(f, 0xc32abu, 0xc32b0u, g[eax]))
                call(0xc32ab, 0xbbd50);
            if (!flags.logic(g[eax], 1)) return false;
        }
        g[eax] = f.read(0xc32b4, 0x4eabc4);
        if (!flags.logic(g[eax], 4) || !flags.minus(f.read(0xc32bd, g[eax], 1), 0, 1)) return false;
        g[edx] = f.read(0xc32c2, g[esp] + 108);
        f.push(0xc32c6, g[edx]);
        call(0xc32c7, 0xc4d30);
        return true;
    }
    void unregister_light() {
        if (!flags.logic(g[ecx] & 2, 1)) return;
        if (flags.logic(g[ecx] & 8, 1)) {
            g[eax] = f.read(0xc32e0, g[esp] + 108);
            call(0xc32e4, 0xc5250);
        }
        const Word address = g[ebp] + offsetof(Light, flags);
        f.store(0xc32e9, address, flags.logic(f.read(0xc32e9, address, 1) & ~2u, 1), 1);
    }
    Word run() {
        g[esp] = flags.minus(g[esp], 88, 4);
        g[eax] = f.read(0xc2cb3, light_pool::light_data_array_global);
        g[edx] = f.read(0xc2cb8, light_pool::tag_instances_global);
        f.push(0xc2cbe, g[ebx]);
        g[ebx] = f.read(0xc2cbf, g[eax] + 68);
        f.push(0xc2cc2, g[ebp]);
        g[ebp] = flags.logic(f.read(0xc2cc3, g[esp] + 100) & 0xffff, 4);
        g[ebp] = flags.product(g[ebp], light_pool::light_entry_stride);
        {
            const Fields light(s.memory, g[ebp] + g[ebx], sizeof(Light));
            g[ecx] = f.field(0xc2cd3, light, offsetof(Light, tag_datum));
            g[eax] = f.field(0xc2cd7, light, offsetof(Light, primary_object_datum));
        }
        g[ebp] = flags.plus(g[ebp], g[ebx], 4);
        g[ecx] = this->tag_offset(g[ecx]);
        g[ebx] = this->tag(0xc2ce6, g[edx], g[ecx]);
        g[ecx] = flags.logic(none, 4);
        flags.minus(g[eax], g[ecx], 4);
        f.push(0xc2cef, g[esi]); f.push(0xc2cf0, g[edi]);
        const native_frame_stores::Field initial[]{{0xc2cf1,20,4,g[ebx]}, {0xc2cf5,16,4,g[ecx]}, {0xc2cf9,24,4,0}};
        native_frame_stores::publish(f, g[esp], initial);
        owner();
        if (flags.minus(f.read(0xc2d45, g[ebp] + 84, 2), g[ecx], 2)) animated();
        else if (flags.logic(f.read(0xc2e83, g[ebp] + 2, 1) & 16, 1)) timed();
        else constant();
        curves();
        clamp_colors();
        bool added = false;
        if (active()) added = register_light();
        else unregister_light();
        const Word pc = added ? 0xc32cc : 0xc32ed;
        const Fields saved(s.memory, g[esp], 108);
        g[edi] = f.pop(pc, saved); g[esi] = f.pop(pc + 1, saved);
        g[ebp] = f.pop(pc + 2, saved); g[ebx] = f.pop(pc + 3, saved);
        return f.finish(pc + 7, 88, 4, saved);
    }
};
} // namespace halo2::native_update_common::actions
