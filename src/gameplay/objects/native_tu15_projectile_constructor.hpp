#pragma once

#include "gameplay/weapons/native_tu15_weapon_reload.hpp"

namespace halo2::native_tu15_projectile_constructor {
using native_tu15_weapon_reload::Frame;
using native_tu15_weapon_reload::object_pool;
using native_tu15_weapon_reload::object_rows;
using native_tu15_weapon_reload::object_stride;
using native_tu15_weapon_reload::row_body;
using native_tu15_weapon_reload::tag_pool;
using native_tu15_weapon_reload::tag_stride;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::edi;
using physics_step_detail::add;
using physics_step_detail::ext;
using physics_step_detail::f;
using physics_step_detail::mul;
using physics_step_detail::r;
using physics_step_detail::si;
using physics_step_detail::spill;
using physics_step_detail::sub;
using physics_step_detail::u;
using physics_step_detail::w;

inline constexpr std::uint32_t none = 0xffffffffu;
inline constexpr std::uint32_t projectile_fuse = 0x48a0b0u, default_up = 0x474d10u;
inline constexpr std::uint32_t random_seed = 0x4f3cd8u, random_unit = 0x46a160u, game_time = 0x51df54u;
inline constexpr std::uint32_t source_one = 0x46a0d0u, unsigned_long_scale = 0x46a0c8u;
inline constexpr unsigned owner_link = 0x14u, shooter_offset = 0x60u;
inline constexpr unsigned entry_datum = 0x18u, entry_request = 0x1cu, random_draw = 0x10u;

inline std::uint32_t signed_short(std::uint32_t value) {
    return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(value))));
}

// ABI boundary for the authored projectile initialization. The original
// body, definition, and placement request stay in the retained object bank.
// The damage-scale and spin calls still receive their original live frame.
template<class State>
struct Initialization : Frame<State> {
    using Base = Frame<State>;
    using Base::at;
    using Base::read;
    using Base::store;
    using Base::push;
    using Base::pop;
    using Base::finish;
    using Base::child;

    void edit_bits(std::uint32_t pc, std::uint32_t address, unsigned width,
        std::uint32_t keep, std::uint32_t add_bits) {
        at(pc);
        const auto value = (r(this->state.memory,address,width) & keep) | add_bits;
        w(this->state.memory,this->state.observe,pc,address,width,this->flags.logic(value,width));
    }

    void setup_fields() {
        auto& [value, field, rows, request, stack, row_offset, body, definition] = this->gp;
        auto& flags = this->flags;
        auto& state = this->state;
        push(0xfd200u, field);
        value = read(0xfd201u, stack + 8u);
        rows = read(0xfd205u, object_pool);
        at(0xfd20bu); value = flags.logic(value & 0xffffu,4);
        push(0xfd210u, request);
        push(0xfd211u, row_offset);
        at(0xfd212u); row_offset = value * (object_stride / 4u);
        value = read(0xfd215u, rows + object_rows);
        at(0xfd218u); row_offset = flags.shift(row_offset,2,4);
        push(0xfd21bu, body);
        body = read(0xfd21cu, value + row_offset + row_body);
        field = read(0xfd220u, body);
        value = read(0xfd222u, tag_pool);
        at(0xfd227u); field = flags.logic(field & 0xffffu,4);
        at(0xfd22du); field = flags.shift(field,4,4);
        push(0xfd230u, definition);
        definition = read(0xfd231u, field + value + row_body);
        edit_bits(0xfd235u,body + 0x12cu,4,none,2u);
        at(0xfd23cu); value = flags.logic(none,4);
        store(0xfd23fu,body + 0x144u,4,value);
        store(0xfd245u,body + 0x148u,2,value);
        store(0xfd24cu,body + 0x130u,2,0);
        state.set(ecx,read(0xfd255u,projectile_fuse,2),2);
        store(0xfd25cu,body + 0x132u,2,field);
        field = read(0xfd263u,default_up);
        request = read(0xfd269u,field);
        at(0xfd26bu); value = body + 0x134u;
        store(0xfd271u,value,4,request);
        request = read(0xfd273u,field + 4u);
        store(0xfd276u,value + 4u,4,request);
        field = read(0xfd279u,field + 8u);
        request = read(0xfd27cu,stack + entry_request);
        store(0xfd280u,value + 8u,4,field);
        value = read(0xfd283u,request + shooter_offset);
        at(0xfd286u); field = flags.logic(none,4);
        at(0xfd289u); flags.minus(value,none,4);
        at(0xfd28cu);
        if (value != none) {
            rows = read(0xfd28eu,rows + object_rows);
            do {
                at(0xfd291u); field = value;
                at(0xfd293u); value = flags.logic(value & 0xffffu,4);
                at(0xfd298u); value *= object_stride / 4u;
                value = read(0xfd29bu,rows + value * 4u + row_body);
                value = read(0xfd29fu,value + owner_link);
                at(0xfd2a2u); flags.minus(value,none,4);
                at(0xfd2a5u);
            } while (value != none);
        }
        state.xmm[1] = _mm_set_ss(f(read(0xfd2a7u,source_one)));
        value = read(0xfd2afu,body);
        store(0xfd2b1u,body + 0x140u,4,field);
        store(0xfd2b7u,body + 0x188u,4,u(_mm_cvtss_f32(state.xmm[1])));
        store(0xfd2bfu,body + 0x1a8u,2,0xffffu);
        store(0xfd2c8u,body + 0x1aau,2,0);
    }

    // Two authored ranges use the same original upper-minus-lower and
    // random draw. The fuse spills to the body. The arming timer first
    // multiplies by the retained signed tick rate in extended precision.
    template<class MultiplyInteger>
    void draw_timer(bool arming, MultiplyInteger&& multiply_integer) {
        struct Sequence {
            std::uint32_t seed, high, low, advance, increment, write_seed, shift, test, save, reload,
                sign, unsigned_scale, normalize, swap_bounds, subtract, multiply, swap_value, combine;
        };
        constexpr Sequence fuse{0xfd30bu,0xfd30du,0xfd313u,0xfd319u,0xfd31fu,0xfd324u,
            0xfd326u,0xfd329u,0xfd32bu,0xfd32fu,0xfd333u,0xfd335u,0xfd33bu,0xfd341u,
            0xfd343u,0xfd345u,0xfd347u,0xfd349u};
        constexpr Sequence arm{0xfd3aeu,0xfd3b0u,0xfd3b6u,0xfd3bcu,0xfd3c2u,0xfd3c7u,
            0xfd3cfu,0xfd3d5u,0xfd3d7u,0xfd3dbu,0xfd3dfu,0xfd3e1u,0xfd3e7u,0xfd3f0u,
            0xfd3f2u,0xfd3f8u,0xfd3fau,0xfd3fcu};
        const auto& pc = arming ? arm : fuse;
        auto& [random, seed, tick_rate, request, stack, row_offset, body, definition] = this->gp;
        auto& flags = this->flags;
        auto& fp = this->state.fp;
        const unsigned lower = arming ? 0xd4u : 0x184u;
        random = read(pc.seed,seed);
        fp.push(ext(f(read(pc.high,definition + lower + 4u))));
        fp.push(ext(f(read(pc.low,definition + lower))));
        at(pc.advance); random = flags.product(random,0x19660du);
        at(pc.increment); random = flags.plus(random,0x3c6ef35fu,4);
        store(pc.write_seed,seed,4,random);
        if (arming) seed = read(0xfd3c9u,game_time);
        at(pc.shift); random = flags.right(random,16,4,false);
        if (arming) { at(0xfd3d2u); seed = flags.plus(seed,2,4); }
        at(pc.test); flags.logic(random,4);
        store(pc.save,stack + random_draw,4,random);
        fp.push(static_cast<long double>(si(read(pc.reload,stack + random_draw))));
        at(pc.sign);
        if (flags.sf != flags.of) fp.st(0) = add(fp.st(0),ext(f(read(pc.unsigned_scale,unsigned_long_scale))));
        fp.st(0) = mul(fp.st(0),ext(f(read(pc.normalize,random_unit))));
        if (arming) tick_rate = signed_short(read(0xfd3edu,seed,2));
        at(pc.swap_bounds); std::swap(fp.st(0),fp.st(2));
        at(pc.subtract); fp.st(0) = sub(fp.st(0),fp.st(1));
        if (arming) store(0xfd3f4u,stack + random_draw,4,tick_rate);
        at(pc.multiply); fp.st(2) = mul(fp.st(2),fp.st(0)); fp.pop();
        at(pc.swap_value); std::swap(fp.st(0),fp.st(1));
        at(pc.combine); fp.st(0) = add(fp.st(0),fp.st(1));
        if (arming) {
            const auto ticks = si(read(0xfd3feu,stack + random_draw));
            std::uint16_t status{};
            fp.st(0) = multiply_integer(fp.st(0),ticks,status);
            fp.status = (fp.status & ~0x200u) | (status & 0x23fu);
            at(0xfd402u);
            w(this->state.memory,this->state.observe,0xfd402u,stack + random_draw,4,u(spill(fp.st(0))));
            fp.pop();
            this->state.xmm[0] = _mm_set_ss(f(read(0xfd406u,stack + random_draw)));
            at(0xfd40cu);
        } else {
            at(0xfd34bu);
            w(this->state.memory,this->state.observe,0xfd34bu,body + 0x18cu,4,u(spill(fp.st(0))));
            fp.pop();
            at(0xfd351u);
        }
        fp.pop();
    }

    template<class Scale, class MultiplyInteger>
    void timers(Scale&& scale, MultiplyInteger&& multiply_integer) {
        auto& [value, clock, ticks, request, stack, row_offset, body, definition] = this->gp;
        auto& state = this->state;
        auto& flags = this->flags;
        auto& xmm = state.xmm;
        const auto equal_range = [&](unsigned offset, std::uint32_t lower, std::uint32_t upper,
            std::uint32_t capture, std::uint32_t compare, std::uint32_t branch) {
            xmm[0] = _mm_set_ss(f(read(lower,definition + offset)));
            flags.scalar_compare(xmm[0],_mm_set_ss(f(read(upper,definition + offset + 4u))),true);
            at(capture); state.set(eax,flags.bits() | 2u,1,8);
            at(compare); flags.logic(state.reg(eax,1,8) & 0x44u,1);
            at(branch);
            return !flags.pf;
        };
        clock = read(0xfd2d1u,request + 0x5cu);
        push(0xfd2d4u,clock);
        child(0xfd2d5u,0xfd2dau,scale);
        clock = read(0xfd2dau,random_seed);
        store(0xfd2e0u,body + 0x16cu,4,u(_mm_cvtss_f32(xmm[0])));
        if (equal_range(0x184u,0xfd2e8u,0xfd2f0u,0xfd2f7u,0xfd2f8u,0xfd2fbu)) {
            ticks = read(0xfd2fdu,definition + 0x184u);
            store(0xfd303u,body + 0x18cu,4,ticks);
            at(0xfd309u);
        } else draw_timer(false,multiply_integer);

        value = read(0xfd353u,definition + 0xbcu);
        at(0xfd359u); value = flags.right(value,2,4,false);
        at(0xfd35cu); flags.logic(value & 1u,1);
        at(0xfd35eu);
        if (!flags.zf) {
            clock = read(0xfd360u,game_time);
            ticks = signed_short(read(0xfd366u,clock + 2u,2));
            at(0xfd36au); clock = flags.plus(clock,2,4);
            at(0xfd36du); xmm[0] = _mm_cvtsi32_ss(xmm[0],si(ticks));
            xmm[0] = _mm_mul_ss(xmm[0],_mm_set_ss(f(read(0xfd371u,definition + 0xd4u))));
            at(0xfd379u);
        } else if (equal_range(0xd4u,0xfd37eu,0xfd386u,0xfd38du,0xfd38eu,0xfd391u)) {
            clock = read(0xfd393u,game_time);
            value = signed_short(read(0xfd399u,clock + 2u,2));
            at(0xfd39du); clock = flags.plus(clock,2,4);
            at(0xfd3a0u); xmm[0] = _mm_cvtsi32_ss(xmm[0],si(value));
            xmm[0] = _mm_mul_ss(xmm[0],_mm_set_ss(f(read(0xfd3a4u,definition + 0xd4u))));
            at(0xfd3acu);
        } else draw_timer(true,multiply_integer);
        at(0xfd40eu); flags.scalar_compare(xmm[0],xmm[1],false);
        at(0xfd411u);
        if (!flags.cf) {
            at(0xfd413u); xmm[2] = xmm[1];
            at(0xfd416u); xmm[2] = _mm_div_ss(xmm[2],xmm[0]);
            store(0xfd41au,body + 0x15cu,4,u(_mm_cvtss_f32(xmm[2])));
        }
        value = signed_short(read(0xfd422u,clock,2));
        at(0xfd425u); xmm[0] = _mm_cvtsi32_ss(xmm[0],si(value));
        xmm[0] = _mm_mul_ss(xmm[0],_mm_set_ss(f(read(0xfd429u,definition + 0xccu))));
        at(0xfd431u); flags.scalar_compare(xmm[0],xmm[1],false);
        at(0xfd434u);
        if (!flags.cf) {
            at(0xfd436u); xmm[1] = _mm_div_ss(xmm[1],xmm[0]);
            store(0xfd43au,body + 0x164u,4,u(_mm_cvtss_f32(xmm[1])));
        }
    }

    void contact_material() {
        auto& [entry, index, count, material, stack, row_offset, body, definition] = this->gp;
        auto& flags = this->flags;
        constexpr std::uint32_t contact = 0x636f6e74u;
        constexpr unsigned response_row_bytes = 24u;
        store(0xfd442u,body + 0x14cu,4,none);
        count = read(0xfd44cu,definition + 0x94u);
        at(0xfd452u); index = flags.logic(0u,4);
        at(0xfd454u); flags.logic(count,4);
        at(0xfd456u);
        if (si(count) <= 0) return;
        material = read(0xfd458u,definition + 0x98u);
        at(0xfd45eu); entry = flags.logic(0u,4);
        do {
            at(0xfd460u); entry *= response_row_bytes / 8u;
            flags.minus(read(0xfd463u,material + entry * 8u),contact,4);
            at(0xfd46au);
            if (flags.zf) {
                at(0xfd476u); index = signed_short(index);
                store(0xfd479u,body + 0x14cu,4,index);
                return;
            }
            at(0xfd46cu); index = flags.increment(index,4,false);
            at(0xfd46du); entry = signed_short(index);
            at(0xfd470u); flags.minus(entry,count,4);
            at(0xfd472u);
        } while (si(entry) < si(count));
        at(0xfd474u);
    }

    void directed_velocity() {
        auto& xmm = this->state.xmm;
        const auto body = this->gp[esi], definition = this->gp[edi];
        struct Sites { std::uint32_t forward, scale, old, result; };
        constexpr Sites axis[]{
            {0xfd48fu,0xfd494u,0xfd498u,0xfd4a0u},
            {0xfd4a8u,0xfd4adu,0xfd4b1u,0xfd4b9u},
            {0xfd4c1u,0xfd4c6u,0xfd4cau,0xfd4d2u},
        };
        xmm[0] = _mm_set_ss(f(read(0xfd47fu,body + 0x16cu)));
        xmm[0] = _mm_mul_ss(xmm[0],_mm_set_ss(f(read(0xfd487u,definition + 0x17cu))));
        for (unsigned n = 0; n < 3; ++n) {
            const auto& pc = axis[n];
            const auto velocity = body + 0x88u + n * 4u;
            xmm[1] = _mm_set_ss(f(read(pc.forward,body + 0x70u + n * 4u)));
            at(pc.scale); xmm[1] = _mm_mul_ss(xmm[1],xmm[0]);
            xmm[1] = _mm_add_ss(xmm[1],_mm_set_ss(f(read(pc.old,velocity))));
            store(pc.result,velocity,4,u(_mm_cvtss_f32(xmm[1])));
        }
        xmm[0] = _mm_set_ss(f(read(0xfd4dau,body + 0x16cu)));
        xmm[0] = _mm_mul_ss(xmm[0],_mm_set_ss(f(read(0xfd4e2u,definition + 0x17cu))));
        store(0xfd4eau,body + 0x190u,4,u(_mm_cvtss_f32(xmm[0])));
        edit_bits(0xfd4f2u,body + 0x12cu,4,~0x100u,0);
    }

    bool below_water_plane() {
        auto& [plane_index, plane, bsp, submerged, stack, row_offset, body, clusters] = this->gp;
        auto& flags = this->flags;
        auto& state = this->state;
        auto& xmm = state.xmm;
        state.set(eax,read(0xfd4fcu,body + 0x2cu,2),2);
        at(0xfd500u); state.set(ebx,flags.logic(0u,1),1);
        at(0xfd502u); flags.minus(plane_index & 0xffffu,0xffffu,2);
        at(0xfd506u);
        if (flags.zf) return false;
        bsp = read(0xfd508u,0x4ecc18u);
        clusters = read(0xfd50eu,bsp + 0xa0u);
        at(0xfd514u); plane_index = signed_short(plane_index);
        at(0xfd517u); plane_index = flags.product(plane_index,0xb0u);
        at(0xfd51du); plane_index = flags.plus(plane_index,clusters,4);
        state.set(eax,read(0xfd51fu,plane_index + 0x70u,1),1);
        at(0xfd522u); flags.minus(plane_index & 0xffu,0xffu,1);
        at(0xfd524u);
        if (flags.zf) return false;
        bsp = read(0xfd526u,bsp + 0x68u);
        at(0xfd529u); plane = flags.logic(0u,4);
        at(0xfd52bu); plane = plane_index & 0xffu;
        at(0xfd52du); plane = flags.logic(plane & 0x7fu,4);
        at(0xfd530u); plane *= 3u;
        flags.minus(read(0xfd533u,bsp + plane * 8u + 2u,2),0xffffu,2);
        at(0xfd539u); plane = bsp + plane * 8u;
        at(0xfd53cu);
        if (flags.zf) return false;
        at(0xfd53eu); flags.logic(plane_index & 0xffu,1);
        at(0xfd540u);
        if (!flags.sf) return true;
        xmm[0] = _mm_set_ss(f(read(0xfd542u,plane + 0xcu)));
        xmm[0] = _mm_mul_ss(xmm[0],_mm_set_ss(f(read(0xfd547u,body + 0x38u))));
        xmm[1] = _mm_set_ss(f(read(0xfd54cu,plane + 8u)));
        xmm[1] = _mm_mul_ss(xmm[1],_mm_set_ss(f(read(0xfd551u,body + 0x34u))));
        at(0xfd556u); xmm[0] = _mm_add_ss(xmm[0],xmm[1]);
        xmm[1] = _mm_set_ss(f(read(0xfd55au,plane + 4u)));
        xmm[1] = _mm_mul_ss(xmm[1],_mm_set_ss(f(read(0xfd55fu,body + 0x30u))));
        at(0xfd564u); xmm[0] = _mm_add_ss(xmm[0],xmm[1]);
        xmm[0] = _mm_sub_ss(xmm[0],_mm_set_ss(f(read(0xfd568u,plane + 0x10u))));
        at(0xfd56du); xmm[1] = _mm_setzero_ps();
        at(0xfd570u); flags.scalar_compare(xmm[1],xmm[0],false);
        at(0xfd573u);
        return !flags.cf && !flags.zf;
    }

    template<class Spin>
    void motion(Spin&& spin) {
        auto& [value, field, mask, body_flags, stack, row_offset, body, pool] = this->gp;
        auto& flags = this->flags;
        auto& state = this->state;
        auto& xmm = state.xmm;
        if (below_water_plane()) {
            at(0xfd575u); state.set(ebx,1u,1);
        }
        at(0xfd577u); flags.logic(body_flags & 0xffu,1);
        value = read(0xfd579u,body + 4u);
        at(0xfd57cu);
        if (flags.zf) {
            at(0xfd583u); value = flags.logic(value & ~8u,4);
        } else {
            at(0xfd57eu); value = flags.logic(value | 8u,4);
            at(0xfd581u);
        }
        store(0xfd586u,body + 4u,4,value);
        value = read(0xfd589u,stack + entry_datum);
        child(0xfd58du,0xfd592u,spin);
        pool = read(0xfd592u,object_pool);
        value = read(0xfd598u,pool + object_rows);
        value = read(0xfd59bu,value + row_offset + row_body);
        field = read(0xfd59fu,value);
        mask = read(0xfd5a1u,tag_pool);
        at(0xfd5a7u); field = flags.logic(field & 0xffffu,4);
        at(0xfd5adu); field = flags.shift(field,4,4);
        field = read(0xfd5b0u,field + mask + row_body);
        mask = read(0xfd5b4u,value + 4u);
        at(0xfd5b7u); mask = flags.right(mask,3,4,false);
        at(0xfd5bau); flags.logic(mask & 1u,1);
        at(0xfd5bdu);
        if (flags.zf) {
            xmm[0] = _mm_set_ss(f(read(0xfd5c9u,field + 0x16cu)));
        } else {
            xmm[0] = _mm_set_ss(f(read(0xfd5bfu,field + 0x178u)));
            at(0xfd5c7u);
        }
        store(0xfd5d1u,value + 0x170u,4,u(_mm_cvtss_f32(xmm[0])));
        body_flags = read(0xfd5d9u,body + 4u);
        value = read(0xfd5dcu,stack + entry_request);
        at(0xfd5e0u); body_flags = flags.logic(body_flags | 0x10000u,4);
        store(0xfd5e6u,body + 4u,4,body_flags);
        at(0xfd5e9u); mask = body_flags;
        at(0xfd5ebu); mask = flags.logic(mask | 0x20000u,4);
        store(0xfd5f1u,body + 4u,4,mask);
        at(0xfd5f4u); field = value + 0x1cu;
        body_flags = read(0xfd5f7u,field);
        at(0xfd5f9u); mask = body + 0x198u;
        store(0xfd5ffu,mask,4,body_flags);
        body_flags = read(0xfd601u,field + 4u);
        store(0xfd604u,mask + 4u,4,body_flags);
        field = read(0xfd607u,field + 8u);
        store(0xfd60au,mask + 8u,4,field);
        store(0xfd60du,body + 0x1a4u,4,none);
    }

    void inherit_shooter() {
        auto& [value, flags_or_owner, rows, saved_request, stack, weapon, body, owner] = this->gp;
        auto& flags = this->flags;
        auto& state = this->state;
        value = read(0xfd617u,value + shooter_offset);
        at(0xfd61au); flags.minus(value,none,4);
        at(0xfd61du);
        if (value == none) return;
        rows = read(0xfd623u,owner + object_rows);
        do {
            at(0xfd626u); flags_or_owner = value;
            at(0xfd628u); value = flags.logic(value & 0xffffu,4);
            at(0xfd62du); value *= object_stride / 4u;
            value = read(0xfd630u,rows + value * 4u + row_body);
            value = read(0xfd634u,value + owner_link);
            at(0xfd637u); flags.minus(value,none,4);
            at(0xfd63au);
        } while (value != none);
        at(0xfd63cu); flags_or_owner = flags.logic(flags_or_owner & 0xffffu,4);
        at(0xfd642u); flags_or_owner *= object_stride / 4u;
        at(0xfd645u); value = rows + flags_or_owner * 4u;
        state.set(ecx,read(0xfd648u,value + 3u,1),1);
        at(0xfd64bu); rows = 1u;
        at(0xfd650u); rows = flags.shift(rows,flags_or_owner & 0xffu,4);
        at(0xfd652u); flags.logic(rows & 1u,1);
        at(0xfd655u);
        if (flags.zf) return;
        owner = read(0xfd65bu,value + row_body);
        weapon = read(0xfd65eu,owner + 0x3e8u);
        at(0xfd664u); flags.minus(weapon,none,4);
        at(0xfd667u);
        if (weapon == none) return;
        state.set(ecx,read(0xfd669u,owner + 0xc0u,2),2);
        at(0xfd670u); state.set(edx,flags_or_owner,1);
        at(0xfd672u); state.set(edx,flags.right(rows & 0xffu,1,1,false),1);
        at(0xfd674u); flags.logic(rows & 1u,1);
        at(0xfd677u);
        if (flags.zf) {
            at(0xfd679u); state.set(ecx,flags.right(flags_or_owner & 0xffu,2,1,false),1);
            at(0xfd67cu); flags.logic(flags_or_owner & 1u,1);
            at(0xfd67fu);
            if (flags.zf) {
                flags.minus(weapon,read(0xfd681u,owner + 0x3e4u),4);
                at(0xfd687u);
                if (!flags.zf) return;
            }
        }
        edit_bits(0xfd689u,body + 0x12cu,4,none,0x8000u);
        flags_or_owner = read(0xfd693u,value + row_body);
        state.set(edx,read(0xfd696u,flags_or_owner + 0xc0u,1),1);
        at(0xfd69cu); state.set(edx,flags.right(rows & 0xffu,2,1,false),1);
        at(0xfd69fu); flags.logic(rows & 1u,1);
        at(0xfd6a2u);
        if (flags.zf) edit_bits(0xfd6adu,body + 0xc0u,1,~4u,0);
        else {
            edit_bits(0xfd6a4u,body + 0xc0u,1,none,4u);
            at(0xfd6abu);
        }
        flags_or_owner = read(0xfd6b4u,value + row_body);
        state.set(edx,read(0xfd6b7u,flags_or_owner + 0xc0u,1),1);
        at(0xfd6bdu); state.set(edx,flags.right(rows & 0xffu,1,1,false),1);
        at(0xfd6bfu); flags.logic(rows & 1u,1);
        at(0xfd6c2u);
        if (flags.zf) edit_bits(0xfd6cdu,body + 0xc0u,1,~2u,0);
        else {
            edit_bits(0xfd6c4u,body + 0xc0u,1,none,2u);
            at(0xfd6cbu);
        }
        value = read(0xfd6d4u,value + row_body);
        flags_or_owner = read(0xfd6d7u,value + 0xb8u);
        store(0xfd6ddu,body + 0xb8u,4,flags_or_owner);
    }
};

template<class State, class Scale, class Spin, class MultiplyInteger>
void initialize(State& state, Scale&& scale, Spin&& spin, MultiplyInteger&& multiply_integer) {
    Initialization<State> frame{{state}};
    frame.setup_fields();
    frame.timers(scale,multiply_integer);
    frame.contact_material();
    frame.directed_velocity();
    frame.motion(spin);
    frame.inherit_shooter();
    frame.pop(0xfd6e3u,edi);
    frame.pop(0xfd6e4u,esi);
    frame.pop(0xfd6e5u,ebp);
    frame.at(0xfd6e6u); state.set(eax,1u,1);
    frame.pop(0xfd6e8u,ebx);
    frame.pop(0xfd6e9u,ecx);
    frame.finish(0xfd6eau,12);
}

template<class State, class Difficulty>
void damage_scale(State& state, Difficulty&& difficulty) {
    Frame frame{state};
    auto& [tag, options, definition, saved, stack, base, unused, end] = frame.gp;
    auto& flags = frame.flags;
    options = frame.read(0x1028b0u,tag_pool);
    frame.at(0x1028b6u); tag = flags.logic(tag & 0xffffu,4);
    frame.at(0x1028bbu); tag = flags.shift(tag,4,4);
    definition = frame.read(0x1028beu,tag + options + row_body);
    tag = frame.read(0x1028c2u,definition + 0xbcu);
    frame.at(0x1028c8u); tag = flags.right(tag,10,4,false);
    frame.at(0x1028cbu); options = 1;
    frame.at(0x1028d0u); flags.logic(tag & 1u,1);
    frame.at(0x1028d2u);
    if (flags.zf) {
        state.xmm[0] = _mm_set_ss(f(frame.read(0x102904u,source_one)));
        frame.finish(0x10290cu,4);
        return;
    }
    flags.minus(frame.read(0x1028d4u,stack + 4u),none,4);
    frame.at(0x1028d9u);
    if (!flags.zf) {
        state.xmm[0] = _mm_set_ss(f(frame.read(0x1028f9u,0x449fd4u)));
        frame.finish(0x102901u,4);
        return;
    }
    tag = frame.read(0x1028dbu,0x4f3218u);
    flags.minus(frame.read(0x1028e0u,tag + 8u),options,4);
    frame.at(0x1028e3u);
    if (flags.zf) options = signed_short(frame.read(0x1028e5u,tag + 0x132u,2));
    frame.store(0x1028ecu,stack + 4u,4,10u);
    frame.at(0x1028f4u);
    difficulty(state);
}

// Binds the same TU1.5 body in both callers. Each caller supplies its
// observation policy and the exact x87 status update on a single spill.
template<class State, class Access, class Sine, class Cosine, class Store>
void angular_motion_body(State& state, Access& frame, Sine&& sine, Cosine&& cosine,
                         Store store_single) {
    using native_tu15_leaves::ordered_mul_ss;
    auto& [body, axis, bits, scratch, stack, base, unused, end] = frame.gp;
    auto& flags = frame.flags;
    auto& fp = state.fp;
    auto& xmm = state.xmm;
    constexpr unsigned local_bytes = 16u, spin_flags = 0x12cu, spin_epsilon = 0x46a0ecu;
    frame.at(0x100d40u); stack = flags.minus(stack,local_bytes,4);
    axis = frame.read(0x100d43u,object_pool);
    bits = frame.read(0x100d49u,axis + object_rows);
    frame.at(0x100d4cu); body = flags.logic(body & 0xffffu,4);
    frame.at(0x100d51u); body *= object_stride / 4u;
    body = frame.read(0x100d54u,bits + body * 4u + row_body);
    frame.at(0x100d58u); axis = body + 0x94u;
    bits = frame.read(0x100d5eu,axis);
    frame.store(0x100d60u,stack + 4u,4,bits);
    bits = frame.read(0x100d64u,axis + 4u);
    axis = frame.read(0x100d67u,axis + 8u);
    frame.store(0x100d6au,stack + 12u,4,axis);
    fp.push(ext(f(frame.read(0x100d6eu,stack + 12u))));
    fp.st(0) = mul(fp.st(0),ext(f(frame.read(0x100d72u,stack + 12u))));
    frame.store(0x100d76u,stack + 8u,4,bits);
    fp.push(ext(f(frame.read(0x100d7au,stack + 8u))));
    xmm[2] = _mm_set_ss(f(frame.read(0x100d7eu,source_one)));
    fp.st(0) = mul(fp.st(0),ext(f(frame.read(0x100d86u,stack + 8u))));
    frame.at(0x100d8au); fp.st(1) = add(fp.st(1),fp.st(0)); fp.pop();
    fp.push(ext(f(frame.read(0x100d8cu,stack + 4u))));
    fp.st(0) = mul(fp.st(0),ext(f(frame.read(0x100d90u,stack + 4u))));
    frame.at(0x100d94u); fp.st(1) = add(fp.st(1),fp.st(0)); fp.pop();
    frame.at(0x100d96u); fp.st(0) = physics_solver_detail::root(fp.st(0));
    store_single(0x100d98u,stack);
    frame.at(0x100d9bu); fp.st(0) = std::fabs(fp.st(0));
    fp.push(ext(f(frame.read(0x100d9du,spin_epsilon))));
    frame.at(0x100da3u); state.compare_and_pop(fp.st(1));
    frame.at(0x100da5u); fp.pop();
    frame.at(0x100da7u);
    auto spinning = !(!flags.cf && !flags.zf);
    if (spinning) {
        xmm[1] = _mm_set_ss(f(frame.read(0x100dadu,stack)));
        flags.scalar_compare(xmm[1],_mm_set_ss(f(frame.read(0x100db2u,spin_epsilon))),false);
        frame.at(0x100db9u); xmm[0] = xmm[2];
        frame.at(0x100dbcu); xmm[0] = _mm_div_ss(xmm[0],xmm[1]);
        frame.at(0x100dc0u); xmm[3] = xmm[0];
        // When both operands are NaNs the Xbox keeps the destination payload.
        xmm[3] = ordered_mul_ss(xmm[3],_mm_set_ss(f(frame.read(0x100dc3u,stack + 4u))));
        frame.store(0x100dc9u,stack + 4u,4,u(_mm_cvtss_f32(xmm[3])));
        xmm[3] = _mm_set_ss(f(frame.read(0x100dcfu,stack + 8u)));
        frame.at(0x100dd5u); xmm[3] = ordered_mul_ss(xmm[3],xmm[0]);
        frame.store(0x100dd9u,stack + 8u,4,u(_mm_cvtss_f32(xmm[3])));
        xmm[3] = _mm_set_ss(f(frame.read(0x100ddfu,stack + 12u)));
        frame.at(0x100de5u); xmm[3] = ordered_mul_ss(xmm[3],xmm[0]);
        frame.store(0x100de9u,stack + 12u,4,u(_mm_cvtss_f32(xmm[3])));
        frame.at(0x100defu);
        spinning = !flags.cf && !flags.zf;
    }
    if (spinning) {
        bits = frame.read(0x100df1u,game_time);
        fp.push(ext(f(frame.read(0x100df7u,stack))));
        fp.st(0) = mul(fp.st(0),ext(f(frame.read(0x100dfau,bits + 4u))));
        axis = frame.read(0x100dfdu,body + spin_flags);
        frame.at(0x100e03u); axis = flags.logic(axis | 1u,4);
        frame.store(0x100e06u,body + spin_flags,4,axis);
        frame.at(0x100e0cu); fp.push(fp.st(0));
        bits = frame.read(0x100e0eu,stack + 4u);
        frame.at(0x100e12u);
        std::uint16_t status{};
        fp.st(0) = sine(fp.st(0),status);
        fp.status = (fp.status & ~0x600u) | (status & 0x600u);
        frame.at(0x100e14u); axis = body + 0x174u;
        frame.store(0x100e1au,axis,4,bits);
        bits = frame.read(0x100e1cu,stack + 8u);
        frame.store(0x100e20u,axis + 4u,4,bits);
        bits = frame.read(0x100e23u,stack + 12u);
        frame.store(0x100e27u,axis + 8u,4,bits);
        store_single(0x100e2au,body + 0x180u);
        fp.pop();
        frame.at(0x100e30u);
        fp.st(0) = cosine(fp.st(0),status);
        fp.status = (fp.status & ~0x600u) | (status & 0x600u);
        store_single(0x100e32u,body + 0x184u);
        fp.pop();
        frame.at(0x100e38u); stack = flags.plus(stack,local_bytes,4);
        frame.finish(0x100e3bu,0);
        return;
    }
    axis = frame.read(0x100e3cu,body + spin_flags);
    frame.at(0x100e42u); xmm[0] = _mm_setzero_ps();
    frame.at(0x100e45u); axis = flags.logic(axis & ~1u,4);
    frame.store(0x100e48u,body + spin_flags,4,axis);
    frame.store(0x100e4eu,body + 0x180u,4,u(_mm_cvtss_f32(xmm[0])));
    frame.store(0x100e56u,body + 0x184u,4,u(_mm_cvtss_f32(xmm[2])));
    frame.at(0x100e5eu); stack = flags.plus(stack,local_bytes,4);
    frame.finish(0x100e61u,0);
}

template<class State, class Sine, class Cosine>
void angular_motion(State& state, Sine&& sine, Cosine&& cosine) {
    Frame frame{state};
    angular_motion_body(state,frame,sine,cosine,[&](auto pc, auto address) {
        frame.at(pc);
        w(state.memory,state.observe,pc,address,4,u(spill(state.fp.st(0))));
    });
}
}
