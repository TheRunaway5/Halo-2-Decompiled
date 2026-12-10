#pragma once

#include "gameplay/weapons/native_tu15_weapon_reload.hpp"

namespace halo2::native_tu15_shot_owner_view_feedback {
using native_tu15_weapon_reload::Frame;
using native_tu15_leaves::ordered_difference_ss;
using native_world_leaves_detail::ordered_add_ss;
using physics_step_detail::f;
using physics_step_detail::u;

template<class State, class Dispatch>
struct Feedback : Frame<State> {
    Dispatch dispatch;
    decltype(State::xmm) &x = this->state.xmm;
    decltype(State::gp) &g = this->gp;

    bool apply_horizontal_delta() {
        auto &flags = this->flags;
        this->at(0x18a300u); g[4] = flags.minus(g[4], 0xa8u, 4);
        g[2] = this->read(0x18a306u, 0x4f9b54u);
        x[0] = scalar(0x18a30cu, 0x46a588u);
        this->at(0x18a314u); g[1] = g[0];
        this->at(0x18a316u); g[1] = flags.product(g[1], 0x94u);
        this->push(0x18a31cu, g[5]);
        this->push(0x18a31du, g[6]);
        this->push(0x18a31eu, g[7]);
        this->at(0x18a31fu); g[7] = g[1] + g[2] + 0x14u;
        g[1] = this->read(0x18a323u, 0x4ecc1cu);
        g[2] = this->read(0x18a329u, g[1] + 0xf4u);
        line(0x18a32fu, local(0x14u), x[0]);
        x[0] = scalar(0x18a335u, 0x46a58cu);
        this->at(0x18a33du); g[6] = local(0x2cu);
        this->store(0x18a341u, local(0x28u), 4, g[2]);
        line(0x18a345u, local(0x10u), x[0]);
        this->child(0x18a34bu, 0x18a350u, [&](State &live) {
            dispatch(live, 0x189fd0u, 0x18a34bu);
        });
        x[0] = scalar(0x18a350u, g[7] + 0x10u);
        this->state.set(1, this->read(0x18a355u, local(0x30u), 2), 2);
        this->at(0x18a35au); flags.minus(g[1], 0xffffu, 2);
        x[0] = ordered_add_ss(x[0], scalar(0x18a35eu, local(0xb8u)));
        g[5] = this->read(0x18a367u, 0x4ecbd0u);
        this->at(0x18a36du); x[1] = _mm_setzero_ps();
        line(0x18a370u, g[7] + 0x10u, x[0]);
        this->at(0x18a375u);
        return flags.zf;
    }

    bool has_authored_yaw_limits() {
        auto &flags = this->flags;
        g[2] = this->read(0x18a37bu, local(0x2cu));
        g[6] = this->read(0x18a37fu, g[5] + 0x44u);
        this->at(0x18a382u); g[0] = g[2];
        this->at(0x18a384u); g[0] = flags.logic(g[0] & 0xffffu, 4);
        this->at(0x18a389u); g[0] *= 3u;
        g[0] = this->read(0x18a38cu, g[6] + g[0] * 4u + 8u);
        g[0] = this->read(0x18a390u, g[0]);
        g[6] = this->read(0x18a392u, 0x4f0414u);
        this->at(0x18a398u); g[0] = flags.logic(g[0] & 0xffffu, 4);
        this->at(0x18a39du); g[0] = flags.shift(g[0], 4u, 4);
        g[0] = this->read(0x18a3a0u, g[0] + g[6] + 8u);
        this->at(0x18a3a4u); g[6] = std::int16_t(g[1]);
        this->at(0x18a3a7u); g[6] = flags.product(g[6], 0xb0u);
        this->push(0x18a3adu, g[3]);
        g[3] = this->read(0x18a3aeu, g[0] + 0x1ccu);
        x[0] = scalar(0x18a3b4u, g[6] + g[3] + 0x88u);
        this->at(0x18a3bdu); g[6] = flags.plus(g[6], g[3], 4);
        compare_angle(0x18a3bfu, 0x18a3c2u, 0x18a3c3u, x[0]);
        this->at(0x18a3c6u);
        if (flags.pf) return true;
        x[0] = scalar(0x18a3c8u, g[6] + 0x8cu);
        compare_angle(0x18a3d0u, 0x18a3d3u, 0x18a3d4u, x[0]);
        this->at(0x18a3d7u);
        return flags.pf;
    }

    template<class Spill, class Atan>
    bool constrain_authored_yaw(Spill spill, Atan atan) {
        auto &flags = this->flags;
        auto &state = this->state;
        auto &fp = state.fp;
        g[1] = this->read(0x18a3ddu, g[6] + 8u);
        this->push(0x18a3e0u, 1u);
        this->push(0x18a3e2u, g[1]);
        this->push(0x18a3e3u, g[2]);
        this->at(0x18a3e4u); state.set(1, flags.logic(0u, 1), 1);
        this->at(0x18a3e6u); g[3] = local(0x54u);
        this->child(0x18a3eau, 0x18a3efu, [&](State &live) {
            dispatch(live, 0xbad60u, 0x18a3eau);
        });
        push_float(0x18a3efu, local(0x88u));
        push_float(0x18a3f6u, local(0x84u));
        x[6] = scalar(0x18a3fdu, g[6] + 0x88u);
        this->at(0x18a405u); fp.st(1) = atan(fp.st(1), fp.st(0)); fp.pop();
        x[5] = scalar(0x18a407u, g[6] + 0x8cu);
        x[3] = scalar(0x18a40fu, 0x5564c8u);
        x[7] = scalar(0x18a417u, 0x5564c4u);
        spill_angle(0x18a41fu, local(0x20u), spill);
        x[0] = scalar(0x18a423u, local(0x20u));
        this->at(0x18a429u); x[6] = ordered_add_ss(x[6], x[0]);
        this->at(0x18a42du); x[5] = ordered_add_ss(x[5], x[0]);
        this->at(0x18a431u); x[0] = x[5];
        this->at(0x18a434u); x[0] = ordered_difference_ss(x[0], x[6]);
        this->at(0x18a438u); flags.scalar_compare(x[0], x[3], false);
        this->at(0x18a43bu);
        if (!flags.cf) {
            this->at(0x18a43du); x[0] = ordered_difference_ss(x[0], x[7]);
        }
        this->at(0x18a441u); x[4] = _mm_setzero_ps();
        this->at(0x18a444u); x[4] = ordered_difference_ss(x[4], x[3]);
        this->at(0x18a448u); flags.scalar_compare(x[4], x[0], false);
        this->at(0x18a44bu);
        if (!flags.cf) {
            this->at(0x18a44du); x[0] = ordered_add_ss(x[0], x[7]);
        }
        this->at(0x18a451u); x[1] = x[5];
        x[1] = ordered_difference_ss(x[1], scalar(0x18a454u, g[7] + 0x10u));
        this->at(0x18a459u); flags.scalar_compare(x[1], x[3], false);
        line(0x18a45cu, local(0x20u), x[0]);
        line(0x18a462u, local(0x1cu), x[1]);
        wrap_yaw_offset(x[1], 0x1cu, 0x18a468u, 0x18a46au, 0x18a46eu,
                        0x18a474u, 0x18a477u, 0x18a479u, 0x18a47du);
        x[2] = scalar(0x18a483u, g[7] + 0x10u);
        this->at(0x18a488u); x[2] = ordered_difference_ss(x[2], x[6]);
        this->at(0x18a48cu); flags.scalar_compare(x[2], x[3], false);
        line(0x18a48fu, local(0x10u), x[2]);
        wrap_yaw_offset(x[2], 0x10u, 0x18a495u, 0x18a497u, 0x18a49bu,
                        0x18a4a1u, 0x18a4a4u, 0x18a4a6u, 0x18a4aau);
        return settle_authored_yaw();
    }

    void yaw_period_without_marker() {
        x[3] = scalar(0x18a505u, 0x44923cu);
        this->at(0x18a50du);
    }

    void default_yaw_period() { x[3] = scalar(0x18a514u, 0x44923cu); }

    void reset_vertical_reference() {
        this->at(0x18a50fu); x[1] = _mm_setzero_ps();
        this->at(0x18a512u);
    }

    void restore_yaw_marker() { this->pop(0x18a51cu, 3); }

    bool wrap_yaw_and_admit_vertical() {
        auto &flags = this->flags;
        flags.scalar_compare(x[1], scalar(0x18a51du, g[7] + 0x10u), false);
        this->at(0x18a521u);
        if (!(flags.cf || flags.zf)) {
            x[2] = scalar(0x18a523u, g[7] + 0x10u);
            this->at(0x18a528u);
            do {
                this->at(0x18a530u); x[0] = x[2];
                this->at(0x18a533u); x[0] = ordered_add_ss(x[0], x[3]);
                this->at(0x18a537u); x[2] = x[0];
                this->at(0x18a53au); flags.scalar_compare(x[1], x[2], false);
                this->at(0x18a53du);
            } while (!(flags.cf || flags.zf));
            line(0x18a53fu, g[7] + 0x10u, x[2]);
        }
        x[0] = scalar(0x18a544u, g[7] + 0x10u);
        this->at(0x18a549u); flags.scalar_compare(x[0], x[3], false);
        this->at(0x18a54cu);
        if (!(flags.cf || flags.zf)) {
            this->at(0x18a54eu); x[2] = x[0];
            do {
                this->at(0x18a551u); x[0] = x[2];
                this->at(0x18a554u); x[0] = ordered_difference_ss(x[0], x[3]);
                this->at(0x18a558u); flags.scalar_compare(x[0], x[3], false);
                this->at(0x18a55bu); x[2] = x[0];
                this->at(0x18a55eu);
            } while (!(flags.cf || flags.zf));
            line(0x18a560u, g[7] + 0x10u, x[2]);
        }
        g[1] = this->read(0x18a565u, local(0x34u));
        this->at(0x18a569u); flags.logic(g[1], 4);
        this->at(0x18a56bu);
        return !flags.zf;
    }

    bool has_authored_vertical_limits() {
        g[0] = this->read(0x18a571u, local(0x2cu));
        x[0] = scalar(0x18a575u, g[1] + 0x10u);
        x[2] = scalar(0x18a57au, g[1] + 8u);
        this->at(0x18a57fu); g[0] = this->flags.logic(g[0] & 0xffffu, 4);
        this->at(0x18a584u); g[2] = g[0] * 3u;
        g[0] = this->read(0x18a587u, g[5] + 0x44u);
        g[6] = this->read(0x18a58au, g[0] + 4u * g[2] + 8u);
        compare_angle(0x18a58eu, 0x18a591u, 0x18a592u, x[0]);
        line(0x18a595u, local(0xcu), x[2]);
        this->at(0x18a59bu);
        if (this->flags.pf) return true;
        x[0] = scalar(0x18a59du, g[1] + 0xcu);
        compare_angle(0x18a5a2u, 0x18a5a5u, 0x18a5a6u, x[0]);
        this->at(0x18a5a9u);
        return this->flags.pf;
    }

    template<class Spill, class Sin, class Cos>
    void constrain_authored_vertical(Spill spill, Sin sine, Cos cosine) {
        auto &flags = this->flags;
        flags.minus(this->read(0x18a5afu, local(0x30u), 2), 0xffffu, 2);
        x[0] = scalar(0x18a5b5u, g[1] + 0xcu);
        line(0x18a5bau, local(0x14u), x[0]);
        x[0] = scalar(0x18a5c0u, g[1] + 0x10u);
        line(0x18a5c5u, local(0x10u), x[0]);
        this->at(0x18a5cbu);
        if (!flags.zf) {
            x[0] = scalar(0x18a5d1u, g[6] + 0x84u);
            flags.scalar_compare(x[0], scalar(0x18a5d9u, 0x46a16cu), false);
            this->at(0x18a5e0u);
            if (!(flags.cf || flags.zf)) adjust_vertical_orientation(spill, sine, cosine);
        }

        x[0] = scalar(0x18a660u, 0x46a588u);
        x[4] = scalar(0x18a668u, local(0x14u));
        this->at(0x18a66eu); flags.scalar_compare(x[0], x[4], false);
        x[3] = scalar(0x18a671u, 0x46a58cu);
        this->at(0x18a679u);
        if (!(flags.cf || flags.zf)) {
            line(0x18a67bu, local(0x14u), x[0]);
            this->at(0x18a681u);
        } else {
            this->at(0x18a683u); flags.scalar_compare(x[4], x[3], false);
            this->at(0x18a686u);
            if (!(flags.cf || flags.zf)) line(0x18a688u, local(0x14u), x[3]);
        }
        x[4] = scalar(0x18a68eu, local(0x10u));
        this->at(0x18a694u); flags.scalar_compare(x[0], x[4], false);
        this->at(0x18a697u);
        if (!(flags.cf || flags.zf)) {
            line(0x18a699u, local(0x10u), x[0]);
            this->at(0x18a69fu);
        } else {
            this->at(0x18a6a1u); flags.scalar_compare(x[4], x[3], false);
            this->at(0x18a6a4u);
            if (!(flags.cf || flags.zf)) line(0x18a6a6u, local(0x10u), x[3]);
        }
    }

    bool needs_vertical_accumulation() {
        compare_angle(0x18a6acu, 0x18a6afu, 0x18a6b0u, x[2]);
        this->at(0x18a6b3u);
        if (this->flags.pf) return true;
        this->state.set(0, this->read(0x18a6b5u, g[7] + 0x30u, 1), 1);
        this->at(0x18a6b8u); this->flags.logic(g[0], 1);
        this->at(0x18a6bau);
        return !this->flags.zf;
    }

    template<class Spill>
    void accumulate_vertical_delta(Spill spill) {
        using native_tu15_leaves::ordered_mul_ss;
        using physics_step_detail::ext;
        using physics_step_detail::mul;
        using physics_step_detail::sub;
        auto &flags = this->flags;
        auto &fp = this->state.fp;
        push_float(0x18a6c0u, g[7] + 0x14u);
        g[1] = this->read(0x18a6c3u, 0x51df54u);
        fp.st(0) = sub(fp.st(0), ext(f(this->read(0x18a6c9u, local(0xcu)))));
        this->at(0x18a6cdu); flags.scalar_compare(x[2], x[1], true);
        x[2] = ordered_difference_ss(x[2], scalar(0x18a6d0u, g[7] + 0x14u));
        this->at(0x18a6d5u); this->state.set(0, flags.bits() | 2u, 1, 8);
        this->at(0x18a6d6u); flags.logic(this->state.reg(0, 1, 8) & 0x44u, 1);
        this->at(0x18a6d9u); fp.st(0) = std::fabs(fp.st(0)); fp.status &= ~0x200u;
        fp.st(0) = mul(fp.st(0), ext(f(this->read(0x18a6dbu, 0x46a7d4u))));
        spill_angle(0x18a6e1u, local(0xcu), spill);

        measure_vertical_reference();
        fp.st(0) = mul(fp.st(0), ext(f(this->read(0x18a70fu, g[1] + 4u))));
        spill_angle(0x18a712u, local(0x18u), spill);
        this->at(0x18a716u);
        if (flags.pf) {
            x[0] = scalar(0x18a718u, local(0x18u));
            x[0] = ordered_mul_ss(x[0], scalar(0x18a71eu, local(0xcu)));
            x[0] = ordered_mul_ss(x[0], scalar(0x18a724u, 0x46a7f0u));
            this->at(0x18a72cu);
        } else {
            g[2] = this->read(0x18a72eu, local(0x28u));
            x[0] = scalar(0x18a732u, g[2] + 0x5cu);
            x[0] = ordered_mul_ss(x[0], scalar(0x18a737u, local(0x18u)));
            x[0] = ordered_mul_ss(x[0], scalar(0x18a73du, local(0xcu)));
        }

        this->at(0x18a743u); x[1] = ordered_difference_ss(x[1], x[0]);
        this->at(0x18a747u); flags.scalar_compare(x[1], x[2], false);
        this->at(0x18a74au);
        if (!(flags.cf || flags.zf)) {
            this->at(0x18a74cu); x[0] = x[1];
            this->at(0x18a74fu);
        } else {
            this->at(0x18a751u); flags.scalar_compare(x[2], x[0], false);
            this->at(0x18a754u);
            if (flags.cf || flags.zf) {
                this->at(0x18a756u); x[0] = x[2];
            }
        }
        x[0] = ordered_add_ss(x[0], scalar(0x18a759u, g[7] + 0x14u));
        line(0x18a75eu, g[7] + 0x14u, x[0]);
    }

    void smooth_view_limits_and_finish() {
        auto &flags = this->flags;
        x[1] = scalar(0x18a763u, local(0x14u));
        x[1] = ordered_difference_ss(x[1], scalar(0x18a769u, g[7] + 0x80u));
        x[0] = scalar(0x18a771u, 0x46a98cu);
        this->at(0x18a779u); flags.scalar_compare(x[0], x[1], false);
        x[2] = scalar(0x18a77cu, 0x46a988u);
        this->at(0x18a784u);
        if (!(flags.cf || flags.zf)) {
            this->at(0x18a786u); x[1] = x[0];
            this->at(0x18a789u);
        } else {
            this->at(0x18a78bu); flags.scalar_compare(x[1], x[2], false);
            this->at(0x18a78eu);
            if (!(flags.cf || flags.zf)) {
                this->at(0x18a790u); x[1] = x[2];
            }
        }
        x[3] = scalar(0x18a793u, g[7] + 0x80u);
        this->at(0x18a79bu); x[3] = ordered_add_ss(x[3], x[1]);
        x[1] = scalar(0x18a79fu, local(0x10u));
        line(0x18a7a5u, g[7] + 0x80u, x[3]);
        x[1] = ordered_difference_ss(x[1], scalar(0x18a7adu, g[7] + 0x84u));
        this->at(0x18a7b5u); flags.scalar_compare(x[0], x[1], false);
        this->at(0x18a7b8u);
        if (flags.cf || flags.zf) {
            this->at(0x18a7bau); flags.scalar_compare(x[1], x[2], false);
            this->at(0x18a7bdu); x[0] = x[2];
            this->at(0x18a7c0u);
            if (flags.cf || flags.zf) {
                this->at(0x18a7c2u); x[0] = x[1];
            }
        }
        x[0] = ordered_add_ss(x[0], scalar(0x18a7c5u, g[7] + 0x84u));
        line(0x18a7cdu, g[7] + 0x84u, x[0]);
        x[0] = scalar(0x18a7d5u, g[7] + 0x14u);
        x[0] = ordered_add_ss(x[0], scalar(0x18a7dau, local(0xbcu)));
        x[1] = scalar(0x18a7e3u, g[7] + 0x80u);
        this->at(0x18a7ebu); flags.scalar_compare(x[1], x[0], false);
        line(0x18a7eeu, g[7] + 0x14u, x[0]);
        this->at(0x18a7f3u);
        if (!(flags.cf || flags.zf)) {
            this->at(0x18a7f5u); x[0] = x[1];
            line(0x18a7f8u, g[7] + 0x14u, x[0]);
            finish(0x18a7fdu, 0x18a806u);
            return;
        }
        flags.scalar_compare(x[0], scalar(0x18a809u, g[7] + 0x84u), false);
        this->at(0x18a810u);
        if (!(flags.cf || flags.zf)) x[0] = scalar(0x18a812u, g[7] + 0x84u);
        line(0x18a81au, g[7] + 0x14u, x[0]);
        finish(0x18a81fu, 0x18a828u);
    }

private:
    std::uint32_t local(unsigned offset) const { return g[4] + offset; }

    __m128 scalar(std::uint32_t pc, std::uint32_t address) {
        return _mm_set_ss(f(this->read(pc, address)));
    }

    void push_float(std::uint32_t pc, std::uint32_t address) {
        auto &fp = this->state.fp;
        fp.push(physics_step_detail::ext(f(this->read(pc, address))));
        fp.status &= ~0x200u;
    }

    template<class Spill>
    void spill_angle(std::uint32_t pc, std::uint32_t address, Spill spill) {
        auto &state = this->state;
        this->at(pc);
        physics_step_detail::w(state.memory, state.observe, pc, address, 4,
                               spill(state.fp.st(0), state.fp.status));
        state.fp.pop();
    }

    template<class Spill, class Sin, class Cos>
    void adjust_vertical_orientation(Spill spill, Sin sine, Cos cosine) {
        using physics_step_detail::mul;
        auto &state = this->state;
        auto &fp = state.fp;
        auto push_reference_angle = [&](std::uint32_t pc) {
            this->at(pc);
            std::array<std::byte, 8> bytes;
            state.memory.read(0x46a0f0u, bytes);
            fp.push(static_cast<long double>(std::bit_cast<double>(bytes)));
            fp.status &= ~0x200u;
        };
        auto trig = [&](std::uint32_t pc, auto operation) {
            this->at(pc);
            std::uint16_t status;
            fp.st(0) = operation(fp.st(0), status);
            fp.status = (fp.status & ~0x600u) | (status & 0x600u);
        };

        push_float(0x18a5e2u, g[7] + 0x10u);
        this->at(0x18a5e5u); g[1] = g[6] + 0x7cu;
        push_reference_angle(0x18a5e8u);
        this->at(0x18a5eeu); g[2] = local(0x1cu);
        trig(0x18a5f2u, cosine);
        this->at(0x18a5f4u); fp.push(fp.st(1)); fp.status &= ~0x200u;
        trig(0x18a5f6u, cosine);
        this->at(0x18a5f8u); fp.st(0) = mul(fp.st(0), fp.st(1));
        spill_angle(0x18a5fau, local(0x1cu), spill);
        this->at(0x18a5feu); std::swap(fp.st(0), fp.st(1)); fp.status &= ~0x200u;
        trig(0x18a600u, sine);
        this->at(0x18a602u); fp.st(0) = mul(fp.st(0), fp.st(1));
        spill_angle(0x18a604u, local(0x20u), spill);
        this->at(0x18a608u); fp.status &= ~0x200u; fp.pop();
        push_reference_angle(0x18a60au);
        trig(0x18a610u, sine);
        spill_angle(0x18a612u, local(0x24u), spill);
        this->child(0x18a616u, 0x18a61bu, [&](State &live) {
            dispatch(live, 0x11f7e0u, 0x18a616u);
        });
        this->at(0x18a61bu); x[1] = x[0];
        x[0] = scalar(0x18a61eu, 0x41c4ccu);
        this->at(0x18a626u); x[0] = ordered_difference_ss(x[0], x[1]);
        x[1] = scalar(0x18a62au, local(0x14u));
        this->at(0x18a630u); x[1] = ordered_difference_ss(x[1], x[0]);
        line(0x18a634u, local(0x14u), x[1]);
        x[1] = scalar(0x18a63au, local(0x10u));
        this->at(0x18a640u); x[1] = ordered_difference_ss(x[1], x[0]);
        line(0x18a644u, local(0x10u), x[1]);
        x[1] = scalar(0x18a64au, local(0xcu));
        this->at(0x18a650u); x[1] = ordered_difference_ss(x[1], x[0]);
        line(0x18a654u, local(0xcu), x[1]);
        this->at(0x18a65au); x[2] = x[1];
        this->at(0x18a65du); x[1] = _mm_setzero_ps();
    }

    void measure_vertical_reference() {
        using physics_step_detail::add;
        using physics_step_detail::mul;
        auto &fp = this->state.fp;
        push_float(0x18a6e5u, g[6] + 0x90u);
        push_float(0x18a6ebu, g[6] + 0x8cu);
        push_float(0x18a6f1u, g[6] + 0x88u);
        this->at(0x18a6f7u); fp.push(fp.st(0)); fp.status &= ~0x200u;
        this->at(0x18a6f9u); fp.st(0) = mul(fp.st(0), fp.st(1));
        this->at(0x18a6fbu); fp.push(fp.st(2)); fp.status &= ~0x200u;
        this->at(0x18a6fdu); fp.st(0) = mul(fp.st(0), fp.st(3));
        this->at(0x18a6ffu); fp.st(1) = add(fp.st(1), fp.st(0)); fp.pop();
        this->at(0x18a701u); fp.push(fp.st(3)); fp.status &= ~0x200u;
        this->at(0x18a703u); fp.st(0) = mul(fp.st(0), fp.st(4));
        this->at(0x18a705u); fp.st(1) = add(fp.st(1), fp.st(0)); fp.pop();
        this->at(0x18a707u); fp.st(0) = physics_world_runtime_detail::root(fp.st(0));
        this->at(0x18a709u); fp.st(3) = fp.st(0); fp.status &= ~0x200u; fp.pop();
        this->at(0x18a70bu); fp.status &= ~0x200u; fp.pop();
        this->at(0x18a70du); fp.status &= ~0x200u; fp.pop();
    }

    void line(std::uint32_t pc, std::uint32_t address, __m128 value) {
        this->store(pc, address, 4, u(_mm_cvtss_f32(value)));
    }

    void compare_angle(std::uint32_t compare, std::uint32_t extract, std::uint32_t test, __m128 value) {
        this->at(compare); this->flags.scalar_compare(value, x[1], true);
        this->at(extract); this->state.set(0, this->flags.bits() | 2u, 1, 8);
        this->at(test); this->flags.logic(this->state.reg(0, 1, 8) & 0x44u, 1);
    }

    void wrap_yaw_offset(__m128 &value, unsigned local_offset, std::uint32_t upper_branch,
                         std::uint32_t subtract, std::uint32_t store_upper, std::uint32_t lower_compare,
                         std::uint32_t lower_branch, std::uint32_t add, std::uint32_t store_lower) {
        this->at(upper_branch);
        if (!this->flags.cf) {
            this->at(subtract); value = ordered_difference_ss(value, x[7]);
            line(store_upper, local(local_offset), value);
        }
        this->at(lower_compare); this->flags.scalar_compare(x[4], value, false);
        this->at(lower_branch);
        if (!this->flags.cf) {
            this->at(add); value = ordered_add_ss(value, x[7]);
            line(store_lower, local(local_offset), value);
        }
    }

    bool settle_authored_yaw() {
        auto &flags = this->flags;
        auto &state = this->state;
        auto &fp = state.fp;
        this->at(0x18a4b0u); x[4] = _mm_setzero_ps();
        x[3] = scalar(0x18a4b3u, 0x44923cu);
        this->at(0x18a4bbu); flags.scalar_compare(x[4], x[0], false);
        this->at(0x18a4beu); x[0] = ordered_add_ss(x[0], x[3]);
        this->at(0x18a4c2u);
        if (flags.cf || flags.zf) x[0] = scalar(0x18a4c4u, local(0x20u));
        this->at(0x18a4cau); flags.scalar_compare(x[1], x[4], false);
        this->at(0x18a4cdu);
        if (!flags.cf) {
            this->at(0x18a4cfu); flags.scalar_compare(x[0], x[1], false);
            this->at(0x18a4d2u);
            if (!(flags.cf || flags.zf)) return true;
        }
        this->at(0x18a4d4u); flags.scalar_compare(x[2], x[4], false);
        this->at(0x18a4d7u);
        if (!flags.cf) {
            this->at(0x18a4d9u); flags.scalar_compare(x[0], x[2], false);
            this->at(0x18a4dcu);
            if (!(flags.cf || flags.zf)) return true;
        }

        push_float(0x18a4deu, local(0x10u));
        this->at(0x18a4e2u); x[1] = _mm_setzero_ps();
        this->at(0x18a4e5u); fp.st(0) = std::fabs(fp.st(0)); fp.status &= ~0x200u;
        push_float(0x18a4e7u, local(0x1cu));
        this->at(0x18a4ebu); fp.st(0) = std::fabs(fp.st(0)); fp.status &= ~0x200u;
        this->at(0x18a4edu); std::swap(fp.st(0), fp.st(1)); fp.status &= ~0x200u;
        this->at(0x18a4efu); std::swap(fp.st(0), fp.st(1)); fp.status &= ~0x200u;
        this->at(0x18a4f1u); state.compare_and_pop(fp.st(1));
        this->at(0x18a4f3u); fp.status &= ~0x200u; fp.pop();
        this->at(0x18a4f5u);
        if (!(flags.cf || flags.zf)) {
            line(0x18a4f7u, g[7] + 0x10u, x[6]);
            this->at(0x18a4fcu);
        } else {
            line(0x18a4feu, g[7] + 0x10u, x[5]);
            this->at(0x18a503u);
        }
        return false;
    }

    void finish(std::uint32_t first, std::uint32_t ret) {
        this->pop(first, 7);
        this->pop(first + 1u, 6);
        this->pop(first + 2u, 5);
        this->at(first + 3u); g[4] = this->flags.plus(g[4], 0xa8u, 4);
        Frame<State>::finish(ret, 8);
    }
};

template<class State, class Dispatch>
Feedback(Frame<State>, Dispatch) -> Feedback<State, Dispatch>;

template<class State, class Eye, class SeatView>
struct LookContext : Frame<State> {
    Eye eye;
    SeatView seat_view;

    void resolve() {
        auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = this->gp;
        auto &flags = this->flags;
        ecx = this->read(0x189fd0u, 0x4f9b54u);
        this->at(0x189fd6u); eax = flags.product(eax, 0x94u);
        this->store(0x189fdcu, esi + 8u, 4, 0u);
        edx = this->read(0x189fe3u, eax + ecx + 0x14u);
        this->at(0x189fe7u); ecx = edx;
        this->at(0x189fe9u); flags.minus(ecx, 0xffffffffu, 4);
        this->store(0x189fecu, esi, 4, edx);
        this->store(0x189feeu, esi + 4u, 2, 0xffffu);
        this->at(0x189ff4u);
        if (!flags.zf) {
            edx = this->read(0x189ffau, 0x4ecbd0u);
            edx = this->read(0x18a000u, edx + 0x44u);
            this->at(0x18a003u); eax = ecx;
            this->at(0x18a005u); eax = flags.logic(eax & 0xffffu, 4);
            this->push(0x18a00au, ebx);
            this->at(0x18a00bu); eax *= 3u;
            this->push(0x18a00eu, edi);
            edi = this->read(0x18a00fu, edx + eax * 4u + 8u);
            this->at(0x18a013u); ebx = esi + 0xcu;
            this->at(0x18a016u); eax = ebx;
            this->child(0x18a018u, 0x18a01du, eye);
            flags.minus(this->read(0x18a01du, edi + 0x1fcu, 2), 0xffffu, 2);
            this->at(0x18a025u);
            if (flags.zf) {
                resolve_unit_constraints();
            } else if (resolve_seat_constraints()) {
                return;
            }
            this->pop(0x18a0b6u, 7);
            this->pop(0x18a0b7u, 3);
        }
        this->finish(0x18a0b8u, 0);
    }

private:
    void resolve_unit_constraints() {
        auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = this->gp;
        auto &flags = this->flags;
        edx = this->read(0x18a099u, edi);
        eax = this->read(0x18a09bu, 0x4f0414u);
        this->at(0x18a0a0u); edx = flags.logic(edx & 0xffffu, 4);
        this->at(0x18a0a6u); edx = flags.shift(edx, 4u, 4);
        ecx = this->read(0x18a0a9u, eax + edx + 8u);
        this->at(0x18a0adu); ecx = flags.plus(ecx, 0xd4u, 4);
        this->store(0x18a0b3u, esi + 8u, 4, ecx);
    }

    bool resolve_seat_constraints() {
        auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = this->gp;
        auto &flags = this->flags;
        ecx = this->read(0x18a027u, edi + 0x14u);
        edx = this->read(0x18a02au, 0x4ecbd0u);
        edx = this->read(0x18a030u, edx + 0x44u);
        this->at(0x18a033u); eax = ecx;
        this->at(0x18a035u); eax = flags.logic(eax & 0xffffu, 4);
        this->at(0x18a03au); eax *= 3u;
        eax = this->read(0x18a03du, edx + eax * 4u + 8u);
        edx = this->read(0x18a041u, eax);
        eax = this->read(0x18a043u, 0x4f0414u);
        this->at(0x18a048u); edx = flags.logic(edx & 0xffffu, 4);
        this->at(0x18a04eu); edx = flags.shift(edx, 4u, 4);
        edx = this->read(0x18a051u, eax + edx + 8u);
        eax = std::int16_t(this->read(0x18a055u, edi + 0x1fcu, 2));
        this->at(0x18a05cu); eax = flags.product(eax, 0xb0u);
        eax = flags.plus(eax, this->read(0x18a062u, edx + 0x1ccu), 4);
        this->store(0x18a068u, esi, 4, ecx);
        this->at(0x18a06au); ecx = eax + 0x60u;
        this->store(0x18a06du, esi + 8u, 4, ecx);
        this->state.set(2, this->read(0x18a070u, edi + 0x1fcu, 2), 2);
        this->store(0x18a077u, esi + 4u, 2, edx);
        eax = this->read(0x18a07bu, eax);
        this->at(0x18a07du); ecx = eax;
        this->at(0x18a07fu); ecx = flags.right(ecx, 4u, 4, false);
        this->at(0x18a082u); flags.logic(ecx & 1u, 1);
        this->at(0x18a085u);
        if (flags.zf) return false;
        this->at(0x18a087u); eax = flags.right(eax, 2u, 4, false);
        this->at(0x18a08au); flags.logic(eax & 1u, 1);
        this->at(0x18a08cu);
        if (flags.zf) return false;
        eax = this->read(0x18a08eu, esi);
        this->pop(0x18a090u, 7);
        this->at(0x18a091u); ecx = ebx;
        this->pop(0x18a093u, 3);
        this->at(0x18a094u); seat_view(this->state);
        return true;
    }
};

template<class State, class Eye, class SeatView>
void resolve_context(State &state, Eye eye, SeatView seat_view) {
    LookContext<State, Eye, SeatView>{{state}, eye, seat_view}.resolve();
}

} // namespace halo2::native_tu15_shot_owner_view_feedback
