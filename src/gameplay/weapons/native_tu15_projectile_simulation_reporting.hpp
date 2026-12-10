#pragma once

#include "gameplay/weapons/native_tu15_weapon_reload.hpp"

namespace halo2::native_tu15_projectile_simulation_reporting {
using native_tu15_weapon_reload::Frame;

template<class State, class Dispatch>
struct ProjectileActivation : Frame<State> {
    Dispatch dispatch;

    void run() {
        auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = this->gp;
        auto &flags = this->flags;
        eax = this->read(0xb1a70u, 0x4f3218u);
        eax = std::int8_t(this->read(0xb1a75u, eax + 0xcu, 1));
        this->at(0xb1a79u); esp = flags.minus(esp, 0x34u, 4);
        this->at(0xb1a7cu); flags.minus(eax, 4u, 4);
        this->at(0xb1a7fu);
        if (flags.sf == flags.of && admits_mode()) {
            this->push(0xb1aa0u, esi);
            this->push(0xb1aa1u, edi);
            this->at(0xb1aa2u); ecx = esp + 0xcu;
            this->push(0xb1aa6u, ecx);
            ecx = this->read(0xb1aa7u, esp + 0x44u);
            this->at(0xb1aabu); edx = esp + 0x20u;
            this->push(0xb1aafu, edx);
            this->at(0xb1ab0u); eax = esp + 0x10u;
            this->push(0xb1ab4u, eax);
            this->push(0xb1ab5u, 4u);
            this->push(0xb1ab7u, 1u);
            this->at(0xb1ab9u); esi = flags.logic(0u, 4);
            this->push(0xb1abbu, ecx);
            this->store(0xb1abcu, esp + 0x20u, 4, esi);
            call(0xb1ac0u, 0xb1ac5u, 0xb1b70u);
            eax = this->read(0xb1ac5u, esp + 8u);
            this->at(0xb1ac9u); flags.minus(eax, 1u, 4);
            this->at(0xb1accu);
            if (flags.zf) {
                if (publish_single()) return;
            } else {
                this->at(0xb1b0eu);
                if (!flags.zf && flags.sf == flags.of) publish_list();
            }
            this->pop(0xb1b61u, 7);
            this->pop(0xb1b62u, 6);
        }
        this->at(0xb1b63u); esp = flags.plus(esp, 0x34u, 4);
        this->finish(0xb1b66u, 4);
    }

private:
    void call(std::uint32_t pc, std::uint32_t next, std::uint32_t target) {
        this->child(pc, next, [&](State &live) { dispatch(live, target, pc); });
    }

    bool admits_mode() {
        auto &eax = this->gp[0];
        auto &flags = this->flags;
        this->at(0xb1a85u); flags.minus(eax, 5u, 4);
        this->at(0xb1a88u);
        if (!flags.zf && flags.sf == flags.of) return false;
        this->at(0xb1a8eu); eax = flags.minus(eax, 2u, 4);
        this->at(0xb1a91u);
        if (flags.zf) return false;
        this->at(0xb1a97u); eax = flags.minus(eax, 2u, 4);
        this->at(0xb1a9au);
        return !flags.zf;
    }

    bool publish_single() {
        auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = this->gp;
        auto &flags = this->flags;
        edx = this->read(0xb1aceu, esp + 0xcu);
        eax = this->read(0xb1ad2u, esp + 0x1cu);
        this->push(0xb1ad6u, edx);
        this->push(0xb1ad7u, eax);
        call(0xb1ad8u, 0xb1addu, 0xb7d60u);
        this->at(0xb1addu); edi = eax;
        this->at(0xb1adfu); flags.minus(edi, 0xffffffffu, 4);
        this->at(0xb1ae2u);
        if (flags.zf) return false;
        ecx = this->read(0xb1ae4u, 0x4dc04cu);
        esi = this->read(0xb1aeau, ecx + 4u);
        eax = this->read(0xb1aedu, esp + 0xcu);
        this->push(0xb1af1u, edi);
        this->at(0xb1af2u); esi = flags.plus(esi, 0x2098u, 4);
        call(0xb1af8u, 0xb1afdu, 0xbd7b0u);
        this->at(0xb1afdu); eax = edi;
        this->at(0xb1affu); ecx = esi;
        call(0xb1b01u, 0xb1b06u, 0x8e220u);
        this->pop(0xb1b06u, 7);
        this->pop(0xb1b07u, 6);
        this->at(0xb1b08u); esp = flags.plus(esp, 0x34u, 4);
        this->finish(0xb1b0bu, 4);
        return true;
    }

    void publish_list() {
        auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = this->gp;
        auto &flags = this->flags;
        this->at(0xb1b10u); edx = esp + 0x2cu;
        this->push(0xb1b14u, edx);
        this->at(0xb1b15u); ecx = esp + 0x10u;
        this->push(0xb1b19u, ecx);
        this->at(0xb1b1au); edx = esp + 0x24u;
        this->push(0xb1b1eu, edx);
        call(0xb1b1fu, 0xb1b24u, 0xb7dc0u);
        this->at(0xb1b24u); flags.logic(eax, 1);
        this->at(0xb1b26u);
        if (flags.zf) return;
        eax = this->read(0xb1b28u, 0x4dc04cu);
        this->push(0xb1b2du, ebx);
        ebx = this->read(0xb1b2eu, eax + 4u);
        eax = this->read(0xb1b31u, esp + 0xcu);
        this->at(0xb1b35u); ebx = flags.plus(ebx, 0x2098u, 4);
        this->at(0xb1b3bu); flags.minus(eax, esi, 4);
        this->at(0xb1b3du);
        if (!flags.zf && flags.sf == flags.of) {
            this->at(0xb1b3fu);
            do {
                edi = this->read(0xb1b40u, esp + 0x30u + esi * 4u);
                eax = this->read(0xb1b44u, esp + 0x10u + esi * 4u);
                this->push(0xb1b48u, edi);
                call(0xb1b49u, 0xb1b4eu, 0xbd7b0u);
                this->at(0xb1b4eu); eax = edi;
                this->at(0xb1b50u); ecx = ebx;
                call(0xb1b52u, 0xb1b57u, 0x8e220u);
                eax = this->read(0xb1b57u, esp + 0xcu);
                this->at(0xb1b5bu); esi = flags.increment(esi, 4, false);
                this->at(0xb1b5cu); flags.minus(esi, eax, 4);
                this->at(0xb1b5eu);
            } while (flags.sf != flags.of);
        }
        this->pop(0xb1b60u, 3);
    }
};

template<class State, class Dispatch>
void activate(State &state, Dispatch dispatch) {
    ProjectileActivation<State, Dispatch>{{state}, dispatch}.run();
}

template<class State, class Dispatch>
struct ShotReport : Frame<State> {
    Dispatch dispatch;
    decltype(State::xmm) &x = this->state.xmm;
    decltype(State::gp) &g = this->gp;

    static constexpr std::uint32_t no_datum = 0xffffffffu;

    void run() {
        auto &flags = this->flags;
        this->at(0xb1f80u); g[4] = flags.minus(g[4], 0x5cu, 4);
        this->push(0xb1f83u, g[6]);
        this->at(0xb1f84u); g[6] = g[0];
        g[0] = this->read(0xb1f86u, 0x4f3218u);
        g[0] = std::int8_t(this->read(0xb1f8bu, g[0] + 0xcu, 1));
        this->at(0xb1f8fu); flags.minus(g[0], 4u, 4);
        save(0xb1f92u, 0x10u, g[0]);
        this->at(0xb1f96u);
        if (flags.sf == flags.of) {
            this->at(0xb1f9cu); flags.minus(g[0], 5u, 4);
            this->at(0xb1f9fu);
            if (flags.zf || flags.sf != flags.of) {
                if (load_reporting_barrel()) {
                    resolve_owner();
                    if (admit_report()) publish();
                    this->pop(0xb2261u, 7);
                }
                this->pop(0xb2262u, 5);
                this->pop(0xb2263u, 3);
            }
        }
        this->pop(0xb2264u, 6);
        this->at(0xb2265u); g[4] = flags.plus(g[4], 0x5cu, 4);
        this->finish(0xb2268u, 16);
    }

private:
    std::uint32_t local(unsigned offset) const { return g[4] + offset; }

    void save(std::uint32_t pc, unsigned offset, std::uint32_t value, unsigned bytes = 4) {
        this->store(pc, local(offset), bytes, value);
    }

    void call(std::uint32_t pc, std::uint32_t next, std::uint32_t target) {
        this->child(pc, next, [&](State &live) { dispatch(live, target, pc); });
    }

    bool load_reporting_barrel() {
        auto &flags = this->flags;
        g[1] = this->read(0xb1fa5u, 0x4ecbd0u);
        this->at(0xb1fabu); g[0] = g[6];
        this->at(0xb1fadu); g[0] = flags.logic(g[0] & 0xffffu, 4);
        this->push(0xb1fb2u, g[3]);
        g[3] = this->read(0xb1fb3u, g[1] + 0x44u);
        this->push(0xb1fb6u, g[5]);
        g[5] = this->read(0xb1fb7u, local(0x6cu));
        this->at(0xb1fbbu); g[2] = g[0] * 3u;
        this->at(0xb1fbeu); g[5] = flags.product(g[5], 0xecu);
        g[0] = this->read(0xb1fc4u, g[3] + g[2] * 4u + 8u);
        g[1] = this->read(0xb1fc8u, g[0]);
        g[2] = this->read(0xb1fcau, 0x4f0414u);
        this->at(0xb1fd0u); g[1] = flags.logic(g[1] & 0xffffu, 4);
        this->at(0xb1fd6u); g[1] = flags.shift(g[1], 4u, 4);
        g[1] = this->read(0xb1fd9u, g[1] + g[2] + 8u);
        g[5] = flags.plus(g[5], this->read(0xb1fddu, g[1] + 0x2d4u), 4);
        flags.minus(this->read(0xb1fe3u, g[5] + 0x34u, 2), 1u, 2);
        save(0xb1fe8u, 0x14u, g[0]);
        this->at(0xb1fecu);
        return !flags.zf;
    }

    void resolve_owner() {
        auto &flags = this->flags;
        this->state.set(1, this->read(0xb1ff2u, g[0] + 0x12cu, 1), 1);
        this->push(0xb1ff8u, g[7]);
        this->at(0xb1ff9u); g[7] = flags.logic(no_datum, 4);
        this->at(0xb1ffcu); flags.logic(g[1] & 1u, 1);
        this->at(0xb1fffu);
        if (!flags.zf) g[7] = this->read(0xb2001u, g[0] + 0x154u);
        call(0xb2007u, 0xb200cu, 0x107020u);
        this->at(0xb200cu); g[2] = g[0];
        this->at(0xb200eu); g[0] = flags.logic(no_datum, 4);
        this->at(0xb2011u); flags.minus(g[7], no_datum, 4);
        save(0xb2014u, 0x14u, g[2]);
        save(0xb2018u, 0x20u, no_datum);
        save(0xb201cu, 0x24u, no_datum);
        save(0xb2020u, 0x10u, no_datum);
        this->at(0xb2028u);
        if (flags.zf) {
            this->at(0xb205eu); flags.minus(g[2], no_datum, 4);
            this->at(0xb2061u);
            if (flags.zf) {
                this->at(0xb2063u); g[0] = g[6];
                save(0xb2065u, 0x20u, g[0]);
            }
        } else {
            resolve_inventory_owner();
        }
        wake_report_object();
    }

    void resolve_inventory_owner() {
        auto &flags = this->flags;
        this->at(0xb202au); flags.logic(g[2], 4);
        this->at(0xb202cu);
        if (flags.sf != flags.of) return;
        this->at(0xb202eu); flags.minus(g[2], 4u, 4);
        this->at(0xb2031u);
        if (flags.sf == flags.of) return;
        this->at(0xb2033u); g[0] = g[7];
        this->at(0xb2035u); g[0] = flags.logic(g[0] & 0xffffu, 4);
        this->at(0xb203au); g[0] *= 3u;
        g[1] = this->read(0xb203du, g[3] + g[0] * 4u + 8u);
        g[1] = this->read(0xb2041u, g[1] + 0x24cu);
        this->at(0xb2047u); flags.minus(g[1], no_datum, 4);
        this->at(0xb204au); g[0] = g[7];
        save(0xb204cu, 0x20u, g[0]);
        this->at(0xb2050u);
        if (flags.zf) {
            save(0xb2058u, 0x10u, g[7]);
            this->at(0xb205cu);
        } else {
            save(0xb2052u, 0x10u, g[1]);
            this->at(0xb2056u);
        }
    }

    void wake_report_object() {
        auto &flags = this->flags;
        this->at(0xb2069u); g[1] = g[0];
        this->at(0xb206bu); g[1] = flags.logic(g[1] & 0xffffu, 4);
        this->at(0xb2071u); g[1] *= 3u;
        flags.minus(this->read(0xb2074u, g[3] + g[1] * 4u + 3u, 1), 1u, 1);
        this->at(0xb2079u); g[1] = g[3] + g[1] * 4u;
        this->at(0xb207cu);
        if (!flags.zf) return;
        g[1] = this->read(0xb207eu, g[1] + 8u);
        g[1] = this->read(0xb2081u, g[1] + 0x24cu);
        this->at(0xb2087u); flags.minus(g[1], no_datum, 4);
        this->at(0xb208au);
        if (!flags.zf) {
            this->at(0xb208cu); g[1] = flags.logic(g[1] & 0xffffu, 4);
            this->at(0xb2092u); g[1] *= 3u;
            g[1] = this->read(0xb2095u, g[3] + 4u * g[1] + 8u);
            flags.minus(this->read(0xb2099u, g[1] + 0x13cu), no_datum, 4);
            this->at(0xb20a0u);
            if (!flags.zf) return;
        }
        this->at(0xb20a2u); g[2] = g[0];
        call(0xb20a4u, 0xb20a9u, 0x1c1860u);
        g[2] = this->read(0xb20a9u, local(0x14u));
    }

    bool admit_report() {
        auto &flags = this->flags;
        this->at(0xb20adu); flags.minus(g[0], no_datum, 4);
        this->at(0xb20b0u);
        if (flags.zf) return false;
        g[1] = this->read(0xb20b6u, local(0x1cu));
        this->at(0xb20bau); flags.minus(g[1], 4u, 4);
        this->at(0xb20bdu);
        if (flags.zf) {
            this->push(0xb2116u, g[0]);
            this->at(0xb2117u); g[2] = 1u;
            call(0xb211cu, 0xb2121u, 0xb18b0u);
            this->at(0xb2121u); flags.logic(g[0], 1);
            save(0xb2123u, 0x1cu, no_datum);
            this->at(0xb212bu);
            if (flags.zf) return false;
            g[2] = this->read(0xb2131u, local(0x14u));
        } else {
            find_reporting_controller();
            save(0xb2110u, 0x1cu, g[7]);
            this->at(0xb2114u);
        }
        return true;
    }

    void find_reporting_controller() {
        auto &flags = this->flags;
        this->at(0xb20bfu); g[7] = flags.logic(no_datum, 4);
        this->at(0xb20c2u); flags.minus(g[1], 4u, 4);
        this->at(0xb20c5u);
        if (flags.sf != flags.of) return;
        this->at(0xb20c7u); flags.minus(g[1], 5u, 4);
        this->at(0xb20cau);
        if (!flags.zf && flags.sf == flags.of) return;
        this->at(0xb20ccu); g[0] = flags.logic(g[0] & 0xffffu, 4);
        this->at(0xb20d1u); g[0] *= 3u;
        g[6] = this->read(0xb20d4u, g[3] + g[0] * 4u + 8u);
        this->state.set(1, this->read(0xb20d8u, g[6] + 0xaau, 1), 1);
        this->at(0xb20deu); g[0] = 1u;
        this->at(0xb20e3u); g[0] = flags.shift(g[0], g[1] & 0xffu, 4);
        this->at(0xb20e5u); flags.logic(g[0] & 3u, 1);
        this->at(0xb20e7u);
        if (flags.zf) return;
        g[7] = this->read(0xb20e9u, g[6] + 0x13cu);
        this->at(0xb20efu); flags.minus(g[7], no_datum, 4);
        this->at(0xb20f2u);
        if (!flags.zf) return;
        g[0] = this->read(0xb20f4u, g[6] + 0x24cu);
        this->at(0xb20fau); flags.minus(g[0], g[7], 4);
        this->at(0xb20fcu);
        if (flags.zf) return;
        this->at(0xb20feu); g[0] = flags.logic(g[0] & 0xffffu, 4);
        this->at(0xb2103u); g[1] = g[0] * 3u;
        g[0] = this->read(0xb2106u, g[3] + g[1] * 4u + 8u);
        g[7] = this->read(0xb210au, g[0] + 0x13cu);
    }

    void publish() {
        using physics_step_detail::u;
        using physics_step_detail::w;
        auto &flags = this->flags;
        g[6] = this->read(0xb2135u, local(0x18u));
        this->at(0xb2139u); x[0] = _mm_setzero_ps();
        this->at(0xb213cu); g[0] = flags.logic(0u, 4);
        this->at(0xb213eu); g[1] = 17u;
        this->at(0xb2143u); g[7] = local(0x28u);
        do {
            this->at(0xb2147u);
            w(this->state.memory, this->state.observe, 0xb2147u, g[7], 4, g[0]);
            g[7] += (this->state.other_flags & 0x400u) ? 0xfffffffcu : 4u;
        } while (--g[1]);
        this->at(0xb2147u);

        g[0] = this->read(0xb2149u, 0x474d08u);
        g[1] = this->read(0xb214eu, g[6]);
        save(0xb2150u, 0x28u, g[2]);
        g[2] = this->read(0xb2154u, local(0x70u));
        save(0xb2158u, 0x30u, g[2]);
        g[2] = this->read(0xb215cu, g[0]);
        save(0xb215eu, 0x44u, g[2]);
        g[2] = this->read(0xb2162u, g[0] + 4u);
        g[0] = this->read(0xb2165u, g[0] + 8u);
        save(0xb2168u, 0x2cu, g[1]);
        this->at(0xb216cu); g[1] = flags.logic(no_datum, 4);
        save(0xb216fu, 0x4cu, g[0]);
        g[0] = this->read(0xb2173u, local(0x74u));
        this->at(0xb2177u); flags.minus(g[0], g[1], 4);
        save(0xb2179u, 0x50u, u(_mm_cvtss_f32(x[0])));
        save(0xb217fu, 0x54u, u(_mm_cvtss_f32(x[0])));
        save(0xb2185u, 0x58u, no_datum);
        save(0xb2189u, 0x5cu, no_datum);
        save(0xb218du, 0x48u, g[2]);
        this->at(0xb2191u);
        if (!flags.zf) fill_attachment_coordinates();
        fill_owner_coordinates();
        fill_source_player();
        send_packet();
    }

    void fill_attachment_coordinates() {
        this->state.set(2, this->read(0xb2193u, local(0x78u), 2), 2);
        save(0xb2198u, 0x24u, g[0]);
        g[0] = this->read(0xb219cu, local(0x7cu));
        save(0xb21a0u, 0x36u, g[2], 2);
        g[2] = this->read(0xb21a5u, g[0]);
        save(0xb21a7u, 0x38u, g[2]);
        g[2] = this->read(0xb21abu, g[0] + 4u);
        g[0] = this->read(0xb21aeu, g[0] + 8u);
        save(0xb21b1u, 0x3cu, g[2]);
        save(0xb21b5u, 0x40u, g[0]);
        save(0xb21b9u, 0x34u, 1u, 1);
    }

    void fill_owner_coordinates() {
        auto &flags = this->flags;
        g[0] = this->read(0xb21beu, local(0x10u));
        this->at(0xb21c2u); flags.minus(g[0], g[1], 4);
        this->at(0xb21c4u);
        if (flags.zf) return;
        g[2] = this->read(0xb21c6u, 0x4ecbd0u);
        this->at(0xb21ccu); g[0] = flags.logic(g[0] & 0xffffu, 4);
        this->at(0xb21d1u); g[1] = g[0] * 3u;
        g[0] = this->read(0xb21d4u, g[2] + 0x44u);
        g[7] = this->read(0xb21d7u, g[0] + 4u * g[1] + 8u);
        this->at(0xb21dbu); g[7] = flags.plus(g[7], 0x1c8u, 4);
        this->at(0xb21e1u); g[3] = local(0x50u);
        call(0xb21e5u, 0xb21eau, 0x866f0u);
        g[1] = this->read(0xb21eau, local(0x10u));
        this->at(0xb21eeu); g[0] = local(0x44u);
        call(0xb21f2u, 0xb21f7u, 0xcdcc0u);
    }

    void fill_source_player() {
        auto &flags = this->flags;
        g[1] = this->read(0xb21f7u, g[5]);
        this->at(0xb21fau); g[1] = flags.right(g[1], 13u, 4, false);
        this->at(0xb21fdu); flags.logic(g[1] & 1u, 1);
        this->at(0xb2200u);
        if (flags.zf) return;
        g[6] = this->read(0xb2202u, g[6] + 0x194u);
        this->at(0xb2208u); flags.minus(g[6], no_datum, 4);
        this->at(0xb220bu);
        if (flags.zf) return;
        call(0xb220du, 0xb2212u, 0x13b360u);
        this->at(0xb2212u); flags.logic(g[0], 1);
        this->at(0xb2214u); g[1] = g[6];
        this->at(0xb2216u);
        if (flags.zf) {
            call(0xb221fu, 0xb2224u, 0xafb30u);
        } else {
            call(0xb2218u, 0xb221du, 0xafb80u);
            this->at(0xb221du);
        }
        this->at(0xb2224u); flags.minus(g[0], no_datum, 4);
        this->at(0xb2227u);
        if (flags.zf) return;
        g[2] = this->read(0xb2229u, local(0x18u));
        save(0xb222du, 0x64u, g[0]);
        g[0] = std::int8_t(this->read(0xb2231u, g[2] + 0x177u, 1));
        save(0xb2238u, 0x68u, g[0]);
        save(0xb223cu, 0x60u, 1u, 1);
    }

    void send_packet() {
        g[1] = this->read(0xb2241u, 0x4db6ecu);
        this->push(0xb2247u, g[1]);
        this->at(0xb2248u); g[2] = local(0x2cu);
        this->push(0xb224cu, g[2]);
        this->push(0xb224du, 0x44u);
        this->at(0xb224fu); g[0] = local(0x2cu);
        this->push(0xb2253u, g[0]);
        g[0] = this->read(0xb2254u, local(0x2cu));
        this->push(0xb2258u, 2u);
        this->push(0xb225au, 0xcu);
        call(0xb225cu, 0xb2261u, 0xb8050u);
    }
};

template<class State, class Dispatch>
void publish_shot(State &state, Dispatch dispatch) {
    ShotReport<State, Dispatch>{{state}, dispatch}.run();
}

} // namespace halo2::native_tu15_projectile_simulation_reporting
