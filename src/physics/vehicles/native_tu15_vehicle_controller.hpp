#pragma once

#include "physics/vehicles/native_tu15_vehicle_registers.hpp"
#include "physics/vehicles/native_tu15_frame_steering_power.hpp"
#include "physics/vehicles/native_tu15_frame_vehicle_contact.hpp"
#include "physics/runtime/native_tu15_frame_root_point.hpp"
#include <cstdlib>

// TU1.5 vehicle controller. The service interface uses the original canonical
// PCs. Address constants, child targets and saved returns use the selected
// executable's addresses. The binder checks both maps before enabling this.
namespace halo2::native_vehicle_controller {
using namespace physics_vehicle_runtime_detail;
using native_scalar_sse::add_scalar;
using native_scalar_sse::mul_scalar;
using Word = std::uint32_t;

inline bool admitted(SourcePhysicsContactImage image) {
    static const bool reference = std::getenv("HALO2_REFERENCE_VEHICLE_CONTROLLER") != nullptr;
    return image == SourcePhysicsContactImage::TitleUpdate15 && !reference;
}

template<auto Select, auto Branch, auto Dispatch, auto Flip>
struct Frame : native_vehicle::Registers<VehicleState, Select> {
    using IO = native_vehicle::Registers<VehicleState, Select>;
    using IO::s; using IO::at; using IO::flags; using IO::v; using IO::fp;
    using IO::ax; using IO::cx; using IO::dx; using IO::bx;
    using IO::sp; using IO::bp; using IO::src; using IO::dst;
    using IO::address; using IO::global; using IO::slot; using IO::store;
    using IO::read; using IO::signed_byte; using IO::signed_short;
    using IO::push; using IO::pop; using IO::finish;
    using IO::scalar; using IO::constant; using IO::write_float;
    using IO::compare; using IO::above; using IO::different;
    using IO::extend; using IO::scale; using IO::real64; using IO::combine;
    using IO::exchange; using IO::round;

    explicit Frame(VehicleState &state) : IO{state} {}

    // All direct calls in these owners are five bytes. Keep the flip
    // handoff after committing the original return-slot write.
    void call(Word site, Word child) {
        at(site);
        const auto target = address(child);
        s.push(site, address(site + 5));
        if (site == 0xf15b8 && Flip(s)) return;
        if ((site == 0xf16d9 && child == 0xf35c0) || (site == 0xf16fe && child == 0xf4650)) {
            native_frame_vehicle_contact::Wheel wheel(s, child);
            Dispatch(s, target, site, false);
            return;
        }
        Dispatch(s, target, site, false);
    }

    template<native_frame_steering_power::Operation operation>
    void update_child() {
        using enum native_frame_steering_power::Operation;
        constexpr Word site = Word(operation);
        constexpr Word target = operation == animation ? 0x112e10u : 0xf7cb0u;
        const Word argument = operation == animation ? cx : Word(operation == suspension);
        if (native_frame_steering_power::Controller::invoke(
                s, {operation, address(target), address(site + 5), bp, argument})) return;
        push(site - (operation == animation ? 4 : 3), argument);
        push(site - (operation == animation ? 3 : 1), bp);
        if constexpr (operation == animation) { at(0xf1c99); s.set(3, ax, 1); }
        call(site, target);
    }

    // F6850. Select the control timeout from the state byte and compare it
    // to the elapsed ticks scaled by the active game's time step.
    void control_timeout() {
        cx = global(0xf5930, 0x4e78d0);
        dx = read(0xf5936, cx + 0x44);
        at(0xf5939); ax = flags.logic(ax & 0xffffu, 4);
        at(0xf593e); ax *= 3;
        cx = read(0xf5941, dx + ax * 4 + 8);
        s.set(2, read(0xf5945, cx + 0x350, 1), 1);
        at(0xf594b); s.set(0, flags.logic(0, 1), 1);
        at(0xf594d); flags.logic(dx & 255u, 1);
        at(0xf594f);
        if (flags.zf) return finish(0xf599c);

        ax = read(0xf5951, cx + 0x351, 1);
        s.set(1, read(0xf5958, cx + 0x350, 1), 1);
        at(0xf595e); flags.logic(cx & 255u, 1);
        dx = global(0xf5960, 0x518444);
        at(0xf5966); v[1] = _mm_cvtsi32_ss(v[1], si(ax));
        v[1] = mul_scalar(v[1], scalar(0xf596a, dx + 4));
        at(0xf596f);
        if (above()) {
            at(0xf5971); flags.minus(cx & 255u, 2, 1);
            at(0xf5974);
            if (!above()) {
                v[0] = constant(0xf5985, 0x46ed60);
                at(0xf598d);
            } else {
                at(0xf5976); flags.minus(cx & 255u, 3, 1);
                at(0xf5979);
                if (flags.zf) {
                    v[0] = constant(0xf597b, 0x46ed5c);
                    at(0xf5983);
                } else {
                    at(0xf598f); v[0] = _mm_setzero_ps();
                }
            }
        } else {
            at(0xf598f); v[0] = _mm_setzero_ps();
        }
        compare(0xf5992, v[0], v[1]);
        at(0xf5995);
        if (above()) {
            at(0xf5997); s.set(0, 1, 1);
            return finish(0xf5999);
        }
        at(0xf599a); s.set(0, flags.logic(0, 1), 1);
        finish(0xf599c);
    }

    // 37CDE8 / 37CDEA. The CRT power helper takes two doubles on the
    // stack, with the exponent retained in ST(0) at the child boundary.
    void power(bool thunk) {
        if (thunk) at(0x379338);
        at(0x37933a); sp = flags.minus(sp, 0x14, 4);
        exchange(0x37933d);
        at(0x37933f); w(s.memory, s.observe, 0x37933f, sp, 8, double_word(fp.st(0)));
        fp.pop();
        at(0x379342); w(s.memory, s.observe, 0x379342, sp + 8, 8, double_word(fp.st(0)));
        ax = slot(0x379346, 0xc);
        call(0x37934a, 0x37935c);
        at(0x37934f); sp = flags.plus(sp, 0x14, 4);
        finish(0x379352);
    }

    void steering_power() {
        if (native_frame_steering_power::Controller::invoke(s)) {
            // The power child returned at 37CDFF. Keep the two caller
            // sites in the controller's original observation namespace.
            at(0x37934f); sp = flags.plus(sp, 0x14, 4);
            finish(0x379352);
        } else call(0xf0562, 0x379338);
    }

    void apply_steering_power() {
        extend(0xf0554, sp + 0x18);
        write_float(0xf0558, sp + 0x28, v[0]);
        extend(0xf055e, sp + 0x1c);
        steering_power();
    }

    // F11F0. Keep the cross/dot products in extended precision through
    // FPATAN. The original rounds once before applying the steering curve.
    void steering_angle() {
        extend(0xf02f9, src + 0x78);
        cx = read(0xf02fc, src);
        scale(0xf02fe, src + 0x80);
        s.set(0, read(0xf0304, src + 0x348, 1), 1);
        extend(0xf030a, src + 0x74);
        dx = global(0xf030d, 0x4eb114);
        scale(0xf0313, src + 0x84);
        bp = slot(0xf0319, 0x24);
        at(0xf031d); cx = flags.logic(cx & 0xffffu, 4);
        at(0xf0323); cx = flags.shift(cx, 4, 4);
        combine(0xf0326, true);
        at(0xf0328); s.set(0, flags.right(ax & 255u, 3, 1, false), 1);
        at(0xf032b); flags.logic(ax & 1u, 1);

        extend(0xf032d, src + 0x70);
        scale(0xf0330, src + 0x84);
        push(0xf0336, dst);
        extend(0xf0337, src + 0x78);
        dst = read(0xf033a, cx + dx + 8);
        scale(0xf033e, src + 0x7c);
        write_float(0xf0341, sp + 0x10, v[0]);
        combine(0xf0347, true);
        extend(0xf0349, src + 0x74);
        scale(0xf034c, src + 0x7c);
        extend(0xf034f, src + 0x70);
        scale(0xf0352, src + 0x80);
        combine(0xf0358, true);
        exchange(0xf035a);
        scale(0xf035c, src + 0x154);
        exchange(0xf0362);
        scale(0xf0364, src + 0x158);
        combine(0xf036a);
        exchange(0xf036c);
        scale(0xf036e, src + 0x150);
        combine(0xf0374);

        extend(0xf0376, src + 0x158);
        scale(0xf037c, src + 0x78);
        extend(0xf037f, src + 0x154);
        scale(0xf0385, src + 0x74);
        combine(0xf0388);
        extend(0xf038a, src + 0x70);
        scale(0xf038d, src + 0x150);
        combine(0xf0393);
        at(0xf0395); s.arctangent();
        round(0xf0397, sp + 0x28);
    }

    // Two independent rate-limited axes. Axis 0 loads the time step,
    // axis 1 reuses it. The two control tables are 0x38 bytes apart.
    template<bool Second> void steering_axis() {
        constexpr Word input = Second ? 0x66 : 0;
        constexpr Word rate = Second ? 0x62 : 0;
        constexpr Word value = Second ? 0x358 : 0x354;
        v[0] = scalar(0xf03f4 + input, src + (Second ? 0x1b4 : 0x1b0));
        compare(0xf03fc + input, v[4], v[0]);
        at(0xf03ff + input); dx = dst + (Second ? 0x22c : 0x1f4);
        at(0xf0405 + input);
        if (above()) {
            v[3] = scalar(0xf0407 + input, dx + 4);
            at(0xf040c + input);
        } else {
            v[3] = scalar(0xf040e + input, dx);
        }
        if constexpr (!Second) bx = slot(0xf0412, 0x10);
        at(0xf0416 + rate); v[3] = mul_scalar(v[3], v[0]);
        v[0] = scalar(0xf041a + rate, src + value);
        compare(0xf0422 + rate, v[0], v[3]);
        at(0xf0425 + rate); cx = src + value;
        at(0xf042b + rate);
        if (above()) {
            push(0xf042d + rate, bx);
            push(0xf042e + rate, 0xbf800000u);
            call(0xf0433 + rate, 0x208d80);
            flags.scalar_compare(v[3], scalar(0xf0438 + rate, cx), false);
            at(0xf043b + rate);
        } else {
            flags.scalar_compare(v[3], scalar(0xf043d + rate, cx), false);
            at(0xf0440 + rate);
            if (!above()) return;
            push(0xf0442 + rate, bx);
            push(0xf0443 + rate, 0x3f800000u);
            call(0xf0448 + rate, 0x208d80);
            v[0] = scalar(0xf044d + rate, cx);
            compare(0xf0451 + rate, v[0], v[3]);
        }
        at(0xf0454 + rate);
        if (!flags.cf) write_float(0xf0456 + rate, cx, v[3]);
    }

    void steering_rates() {
        at(0xf039b);
        if (!flags.zf) {
            at(0xf039d); ax = bx;
            call(0xf039f, 0xf5930);
            at(0xf03a4); flags.logic(ax & 255u, 1);
            at(0xf03a6);
            if (flags.zf) {
                at(0xf03a8); ax = bx;
                call(0xf03aa, 0xd26c0);
                at(0xf03af); v[4] = _mm_setzero_ps();
                compare(0xf03b2, v[0], v[4]);
                at(0xf03b5);
                if (!above()) {
                    bx = slot(0xf03b7, 0x10);
                    push(0xf03bb, bx);
                    push(0xf03bc, 0x3f800000u);
                    at(0xf03c1); dx = dst + 0x1f4;
                    at(0xf03c7); cx = src + 0x354;
                    at(0xf03cd); v[3] = v[4];
                    call(0xf03d0, 0x208e70);
                    push(0xf03d5, bx);
                    push(0xf03d6, 0x3f800000u);
                    at(0xf03db); dx = dst + 0x22c;
                    at(0xf03e1); cx = src + 0x358;
                    call(0xf03e7, 0x208e70);
                    at(0xf03ec);
                    return;
                }
                steering_axis<false>();
                steering_axis<true>();
                return;
            }
        }
        at(0xf03f1); v[4] = _mm_setzero_ps();
        steering_axis<false>();
        steering_axis<true>();
    }

    void steering_curve() {
        v[0] = scalar(0xf04bc, dst + 0x250);
        if (different(0xf04c4, 0xf04c7, 0xf04c8, 0xf04cb, v[0], v[4])) {
            extend(0xf04d5, dst + 0x250);
        } else {
            fp.push(real64(0xf04cd, 0x465130));
            at(0xf04d3);
        }
        v[0] = scalar(0xf04db, dst + 0x254);
        fp.st(0) = mul(fp.st(0), real64(0xf04e3, 0x465548));
        at(0xf04e9); flags.scalar_compare(v[0], v[4], true);
        at(0xf04ec); s.set(0, flags.bits() | 2u, 1, 8);
        at(0xf04ed); flags.logic(s.reg(0, 1, 8) & 0x44u, 1);
        round(0xf04f0, sp + 0x14);
        at(0xf04f4);
        if (flags.pf) {
            extend(0xf04fe, dst + 0x254);
        } else {
            fp.push(real64(0xf04f6, 0x465130));
            at(0xf04fc);
        }
        v[0] = scalar(0xf0504, sp + 0x28);
        round(0xf050a, sp + 0x1c);
        v[1] = constant(0xf050e, 0x4653e8);
        compare(0xf0516, v[1], v[0]);
        at(0xf0519);
        if (!above()) {
            v[1] = constant(0xf051b, 0x46524c);
            compare(0xf0523, v[0], v[1]);
            at(0xf0526);
        }
        if (above()) {
            at(0xf0528); v[0] = v[1];
            write_float(0xf052b, sp + 0x28, v[0]);
        }

        extend(0xf0531, sp + 0x28);
        compare(0xf0535, v[0], v[4]);
        fp.st(0) = divide(fp.st(0), ext(f(slot(0xf0538, 0x14))));
        v[0] = constant(0xf053c, 0x465030);
        at(0xf0544); fp.st(0) = std::fabs(fp.st(0));
        round(0xf0546, sp + 0x18);
        at(0xf054a);
        if (flags.cf) v[0] = constant(0xf054c, 0x46503c);
        apply_steering_power();
        scale(0xf0567, sp + 0x28);
        scale(0xf056b, sp + 0x14);
        round(0xf056f, sp + 0x28, false);
        extend(0xf0573, address(0x4653e8));
        at(0xf0579); s.compare_and_pop(fp.st(1));
        at(0xf057b); fp.pop();
        at(0xf057d);
        if (above()) {
            v[7] = constant(0xf057f, 0x4653e8);
            at(0xf0587);
        } else {
            v[7] = scalar(0xf0589, sp + 0x28);
            v[0] = constant(0xf058f, 0x46524c);
            compare(0xf0597, v[7], v[0]);
            at(0xf059a);
            if (above()) { at(0xf059c); v[7] = v[0]; }
        }
    }

    // Apply the signed rate, clamp to the authored limits and snap to the
    // desired angle only on reaching or crossing it. The intermediate writes
    // are visible to the physics observer, including rejected stores.
    void steering_limit() {
        s.set(0, read(0xf059f, src + 0x38b, 1), 1);
        at(0xf05a5); flags.logic(ax & 255u, 1);
        at(0xf05a7); v[5] = _mm_setzero_ps();
        at(0xf05aa);
        if (flags.zf) {
            at(0xf05ac); v[4] = v[5];
            at(0xf05af); v[4] = _mm_sub_ss(v[4], v[7]);
            at(0xf05b3);
        } else {
            at(0xf05b5); v[4] = v[7];
        }
        v[0] = constant(0xf05b8, 0x4650c4);
        cx = read(0xf05c0, dst + 0x204);
        dx = read(0xf05c6, dst + 0x208);
        v[2] = scalar(0xf05cc, dst + 0x210);
        store(0xf05d4, sp + 0x1c, cx);
        v[3] = scalar(0xf05d8, sp + 0x1c);
        store(0xf05de, sp + 0x20, dx);
        v[1] = scalar(0xf05e2, sp + 0x20);
        at(0xf05e8); v[2] = mul_scalar(v[2], v[0]);
        at(0xf05ec); v[1] = mul_scalar(v[1], v[0]);
        at(0xf05f0); v[3] = mul_scalar(v[3], v[0]);
        at(0xf05f4); v[0] = v[4];
        v[0] = _mm_sub_ss(v[0], scalar(0xf05f7, src + 0x35c));
        if (!different(0xf05ff, 0xf0602, 0xf0603, 0xf0606, v[0], v[5])) return;
        compare(0xf060c, v[0], v[5]);
        v[6] = constant(0xf060f, 0x465030);
        at(0xf0617);
        if (!above()) v[6] = constant(0xf0619, 0x46503c);
        at(0xf0621); v[0] = v[6];
        at(0xf0624); v[0] = mul_scalar(v[0], v[2]);
        v[0] = mul_scalar(v[0], scalar(0xf0628, sp + 0x10));
        v[0] = add_scalar(v[0], scalar(0xf062e, src + 0x35c));
        compare(0xf0636, v[1], v[0]);
        write_float(0xf0639, src + 0x35c, v[0]);
        at(0xf0641);
        if (above()) {
            write_float(0xf0643, src + 0x35c, v[1]);
            at(0xf064b);
        } else {
            compare(0xf064d, v[0], v[3]);
            at(0xf0650);
            if (above()) write_float(0xf0652, src + 0x35c, v[3]);
        }
        at(0xf065a); v[0] = v[4];
        v[0] = _mm_sub_ss(v[0], scalar(0xf065d, src + 0x35c));
        if (different(0xf0665, 0xf0668, 0xf0669, 0xf066c, v[0], v[5])) {
            compare(0xf066e, v[0], v[5]);
            v[0] = constant(0xf0671, 0x465030);
            at(0xf0679);
            if (!above()) v[0] = constant(0xf067b, 0x46503c);
        }
        if (different(0xf0683, 0xf0686, 0xf0687, 0xf068a, v[6], v[0]))
            write_float(0xf068c, src + 0x35c, v[4]);
    }

    void steer() {
        at(0xf02d0); sp = flags.minus(sp, 0x14, 4);
        dx = global(0xf02d3, 0x4e78d0);
        push(0xf02d9, bx);
        at(0xf02da); bx = ax;
        ax = global(0xf02dc, 0x518444);
        v[0] = scalar(0xf02e1, ax + 4);
        at(0xf02e6); ax = bx;
        at(0xf02e8); ax = flags.logic(ax & 0xffffu, 4);
        at(0xf02ed); cx = ax * 3;
        ax = read(0xf02f0, dx + 0x44);
        push(0xf02f3, bp);
        push(0xf02f4, src);
        src = read(0xf02f5, ax + cx * 4 + 8);
        steering_angle();
        steering_rates();
        steering_curve();
        steering_limit();
        dst = pop(0xf0694);
        src = pop(0xf0695);
        write_float(0xf0696, bp, v[7]);
        bp = pop(0xf069b);
        bx = pop(0xf069c);
        at(0xf069d); sp = flags.plus(sp, 0x14, 4);
        finish(0xf06a0, 4);
    }

    // F1A50. The direction test can set the same control bit as explicit
    // braking. Keep the second direction read when zero is crossed.
    void modify_control(Word field, Word site, Word mask, bool enable, unsigned width = 1) {
        const auto value = read(site, field, width);
        const auto updated = flags.logic(enable ? value | mask : value & mask, width);
        w(s.memory, s.observe, site, field, width, updated);
    }
    void set_control(Word site, Word mask, bool enable, unsigned width = 1) {
        modify_control(src + 0x348, site, mask, enable, width);
    }
    bool braking() {
        flags.logic(read(0xf0bdd, src + 0x148, 1) & 2u, 1);
        at(0xf0be4);
        if (!flags.zf) return true;
        cx = read(0xf0be6, bx + 0x1ec);
        at(0xf0bec); cx = flags.right(cx, 4, 4, false);
        at(0xf0bef); flags.logic(cx & 1u, 1);
        at(0xf0bf2);
        if (flags.zf) return false;
        v[1] = scalar(0xf0bf4, src + 0x1b0);
        compare(0xf0bfc, v[1], v[0]);
        at(0xf0bff);
        if (above()) {
            flags.scalar_compare(v[0], scalar(0xf0c01, src + 0x354), false);
            at(0xf0c08);
            if (above()) return true;
        }
        flags.scalar_compare(v[0], scalar(0xf0c0a, src + 0x1b0), false);
        at(0xf0c11);
        if (!above()) return false;
        v[1] = scalar(0xf0c13, src + 0x354);
        compare(0xf0c1b, v[1], v[0]);
        at(0xf0c1e);
        return above();
    }
    void control_flags() {
        if (braking()) {
            at(0xf0c24); s.set(0, 1, 1);
        } else {
            at(0xf0c20); s.set(0, flags.logic(0, 1), 1);
            at(0xf0c22);
        }
        at(0xf0c26); flags.logic(ax & 255u, 1);
        at(0xf0c28);
        if (flags.zf) {
            set_control(0xf0c33, 0xf7, false);
        } else {
            set_control(0xf0c2a, 8, true);
            at(0xf0c31);
        }
        ax = read(0xf0c3a, bx + 0x1ec);
        at(0xf0c40); ax = flags.right(ax, 17, 4, false);
        at(0xf0c43); flags.logic(ax & 1u, 1);
        at(0xf0c45);
        if (!flags.zf) {
            cx = read(0xf0c47, src + 0x148);
            at(0xf0c4d); cx = flags.right(cx, 11, 4, false);
            at(0xf0c50); flags.logic(cx & 1u, 1);
            at(0xf0c53);
            if (flags.zf) {
                set_control(0xf0c5e, 0xdf, false);
            } else {
                set_control(0xf0c55, 0x20, true);
                at(0xf0c5c);
            }
        }
        at(0xf0c65); cx = 0xffef;
        set_control(0xf0c6a, cx, false, 2);
    }
    void timed_control() {
        ax = read(0xf0c71, bx + 0xbc);
        at(0xf0c77); ax = flags.right(ax, 28, 4, false);
        at(0xf0c7a); flags.logic(ax & 1u, 1);
        at(0xf0c7c);
        if (flags.zf) return;
        at(0xf0c82); flags.logic(dx & 255u, 1);
        at(0xf0c84);
        if (flags.zf) {
            v[1] = scalar(0xf0c86, src + 0x334);
            compare(0xf0c8e, v[1], v[0]);
            at(0xf0c91);
            if (!above()) return;
        }
        v[1] = scalar(0xf0c97, src + 0x334);
        flags.scalar_compare(v[1], scalar(0xf0c9f, src + 0x338), false);
        at(0xf0ca6);
        if (above()) {
            at(0xf0ca8); s.set(0, 1, 1);
            at(0xf0caa);
        } else {
            at(0xf0cac); s.set(0, flags.logic(0, 1), 1);
        }
        at(0xf0cae); flags.logic(ax & 255u, 1);
        at(0xf0cb0);
        if (flags.zf) {
            set_control(0xf0cbb, cx, false, 2);
        } else {
            set_control(0xf0cb2, 0x10, true);
            at(0xf0cb9);
        }
        at(0xf0cc2); flags.logic(dx & 255u, 1);
        at(0xf0cc4);
        if (flags.zf) return;

        cx = global(0xf0cca, 0x46fc48);
        push(0xf0cd0, bp);
        bp = read(0xf0cd1, cx);
        at(0xf0cd3); ax = src + 0x1b0;
        at(0xf0cd9); dx = ax;
        store(0xf0cdb, dx, bp);
        bp = read(0xf0cdd, cx + 4);
        store(0xf0ce0, dx + 4, bp);
        cx = read(0xf0ce3, cx + 8);
        store(0xf0ce6, dx + 8, cx);
        s.set(1, read(0xf0ce9, sp + 0x13, 1), 1);
        at(0xf0ced); flags.logic(cx & 255u, 1);
        bp = pop(0xf0cef);
        at(0xf0cf0);
        if (flags.zf) return;

        s.set(1, read(0xf0cf6, src + 0x350, 1), 1);
        at(0xf0cfc); flags.minus(cx & 255u, 1, 1);
        at(0xf0cff);
        if (flags.zf) {
            dx = global(0xf0d01, 0x46fc4c);
            cx = read(0xf0d07, dx);
            store(0xf0d09, ax, cx);
            cx = read(0xf0d0b, dx + 4);
            store(0xf0d0e, ax + 4, cx);
            dx = read(0xf0d11, dx + 8);
            store(0xf0d14, ax + 8, dx);
            v[1] = scalar(0xf0d17, bx + 0x22c);
            compare(0xf0d1f, v[1], v[0]);
            at(0xf0d22);
            if (flags.cf) {
                at(0xf0d2e); v[1] = v[0];
                v[1] = _mm_sub_ss(v[1], scalar(0xf0d31, bx + 0x22c));
                write_float(0xf0d39, src + 0x358, v[1]);
                at(0xf0d41);
            } else {
                write_float(0xf0d24, src + 0x358, v[1]);
                at(0xf0d2c);
            }
            return;
        }
        at(0xf0d43); flags.minus(cx & 255u, 2, 1);
        at(0xf0d46);
        if (!flags.zf) return;
        cx = global(0xf0d48, 0x46fc58);
        dx = read(0xf0d4e, cx);
        store(0xf0d50, ax, dx);
        dx = read(0xf0d52, cx + 4);
        store(0xf0d55, ax + 4, dx);
        cx = read(0xf0d58, cx + 8);
        store(0xf0d5b, ax + 8, cx);
        v[1] = scalar(0xf0d5e, bx + 0x230);
        compare(0xf0d66, v[1], v[0]);
        at(0xf0d69);
        if (flags.cf) {
            at(0xf0d6d); v[1] = v[0];
            v[1] = _mm_sub_ss(v[1], scalar(0xf0d70, bx + 0x230));
        } else at(0xf0d6b);
        at(0xf0d78); v[2] = v[0];
        at(0xf0d7b); v[2] = _mm_sub_ss(v[2], v[1]);
        write_float(0xf0d7f, src + 0x358, v[2]);
    }

    // The two callers use the same acceleration and overshoot checks,
    // with different time slots and distinct observer addresses.
    template<Word Base, Word TimeSlot> void adjust_rate() {
        compare(Base, v[0], v[3]);
        at(Base + 0x3);
        bool adjusted = true;
        if (above()) {
            ax = slot(Base + 0x5, TimeSlot);
            push(Base + 0x9, ax);
            push(Base + 0xa, 0xbf800000u);
            call(Base + 0xf, 0x208d80);
            flags.scalar_compare(v[3], scalar(Base + 0x14, cx), false);
            at(Base + 0x17);
        } else {
            flags.scalar_compare(v[3], scalar(Base + 0x19, cx), false);
            at(Base + 0x1c);
            if (above()) {
                ax = slot(Base + 0x1e, TimeSlot);
                push(Base + 0x22, ax);
                push(Base + 0x23, 0x3f800000u);
                call(Base + 0x28, 0x208d80);
                v[0] = scalar(Base + 0x2d, cx);
                compare(Base + 0x31, v[0], v[3]);
            } else adjusted = false;
        }
        if (adjusted) {
            at(Base + 0x34);
            if (!flags.cf) write_float(Base + 0x36, cx, v[3]);
        }
    }

    // Rate limit the secondary control and retain the exact previous
    // position for the three deltas consumed on the next update.
    void secondary_control() {
        s.set(0, read(0xf0db4, src + 0x348, 1), 1);
        at(0xf0dba); s.set(0, flags.right(ax & 255u, 7, 1, false), 1);
        at(0xf0dbd); flags.logic(ax & 1u, 1);
        at(0xf0dbf);
        if (flags.zf) return;
        cx = global(0xf0dc5, 0x4e78d0);
        dx = read(0xf0dcb, cx + 0x44);
        ax = read(0xf0dce, dst + dx + 8);
        dx = global(0xf0dd2, 0x518444);
        v[1] = scalar(0xf0dd8, dx + 4);
        cx = signed_short(0xf0ddd, ax + 0x116);
        write_float(0xf0de4, sp + 0x14, v[1]);
        v[1] = scalar(0xf0dea, src + 0x3e0);
        compare(0xf0df2, v[0], v[1]);
        at(0xf0df5); dst = cx + ax + 0x28;
        at(0xf0df9); dx = bx + 0x1f4;
        at(0xf0dff);
        if (above()) {
            v[3] = scalar(0xf0e01, dx + 4);
            at(0xf0e06);
        } else v[3] = scalar(0xf0e08, dx);
        v[0] = scalar(0xf0e0c, src + 0x3dc);
        at(0xf0e14); cx = src + 0x3dc;
        at(0xf0e1a); v[3] = mul_scalar(v[3], v[1]);
        adjust_rate<0xf0e1e, 0x14>();

        v[0] = scalar(0xf0e58, dst);
        v[0] = _mm_sub_ss(v[0], scalar(0xf0e5c, src + 0x3e4));
        write_float(0xf0e64, src + 0x3f0, v[0]);
        v[0] = scalar(0xf0e6c, dst + 4);
        v[0] = _mm_sub_ss(v[0], scalar(0xf0e71, src + 0x3e8));
        at(0xf0e79); ax = src + 0x3e4;
        write_float(0xf0e7f, src + 0x3f4, v[0]);
        v[0] = scalar(0xf0e87, dst + 8);
        v[0] = _mm_sub_ss(v[0], scalar(0xf0e8c, ax + 8));
        write_float(0xf0e91, src + 0x3f8, v[0]);
        cx = read(0xf0e99, dst);
        store(0xf0e9b, ax, cx);
        dx = read(0xf0e9d, dst + 4);
        store(0xf0ea0, ax + 4, dx);
        cx = read(0xf0ea3, dst + 8);
        store(0xf0ea6, ax + 8, cx);
    }

    void controls() {
        push(0xf0b30, cx);
        cx = slot(0xf0b31, 8);
        push(0xf0b35, bx);
        push(0xf0b36, src);
        at(0xf0b37); ax = cx;
        at(0xf0b39); ax = flags.logic(ax & 0xffffu, 4);
        push(0xf0b3e, dst);
        at(0xf0b3f); dst = ax * 3;
        ax = global(0xf0b42, 0x4e78d0);
        dx = read(0xf0b47, ax + 0x44);
        at(0xf0b4a); dst = flags.shift(dst, 2, 4);
        src = read(0xf0b4d, dst + dx + 8);
        ax = read(0xf0b51, src);
        dx = global(0xf0b53, 0x4eb114);
        at(0xf0b59); ax = flags.logic(ax & 0xffffu, 4);
        at(0xf0b5e); ax = flags.shift(ax, 4, 4);
        bx = read(0xf0b61, ax + dx + 8);

        at(0xf0b65); ax = cx;
        call(0xf0b67, 0xf5930);
        at(0xf0b6c); flags.logic(ax & 255u, 1);
        store(0xf0b6e, sp + 0xf, ax & 255u, 1);
        at(0xf0b72);
        if (flags.zf) {
            ax = read(0xf0b74, src + 0x148);
            at(0xf0b7a); flags.logic((ax >> 8) & 8u, 1);
            at(0xf0b7d);
        }
        if (flags.zf) {
            at(0xf0b7f); s.set(2, flags.logic(0, 1), 1);
            at(0xf0b81);
        } else {
            at(0xf0b83); s.set(2, 1, 1);
        }

        flags.minus(read(0xf0b85, bx + 0x1f0, 2), 5, 2);
        at(0xf0b8d); v[0] = _mm_setzero_ps();
        at(0xf0b90);
        if (flags.zf) {
            flags.scalar_compare(v[0], scalar(0xf0b92, src + 0x1b0), false);
            v[2] = constant(0xf0b99, 0x46ed74);
            at(0xf0ba1);
            if (above()) {
                at(0xf0ba3); v[1] = v[0];
                at(0xf0ba6);
            } else {
                v[1] = scalar(0xf0ba8, src + 0x1b0);
                compare(0xf0bb0, v[1], v[2]);
                at(0xf0bb3); v[1] = v[2];
                at(0xf0bb6);
                if (!above()) v[1] = scalar(0xf0bb8, src + 0x1b0);
            }
            flags.scalar_compare(v[1], scalar(0xf0bc0, src + 0x1b0), true);
            at(0xf0bc7); s.set(0, flags.bits() | 2u, 1, 8);
            at(0xf0bc8); flags.logic(s.reg(0, 1, 8) & 0x44u, 1);
            at(0xf0bcb);
            if (!flags.pf) write_float(0xf0bcd, src + 0x1b0, v[2]);
        }
        ax = slot(0xf0bd5, 0x18);
        write_float(0xf0bd9, ax, v[0]);
        control_flags();
        timed_control();

        ax = signed_short(0xf0d87, bx + 0x1f2);
        at(0xf0d8e); ax = flags.minus(ax, 0, 4);
        at(0xf0d91);
        if (flags.zf) {
            dx = slot(0xf0da3, 0x18);
            ax = slot(0xf0da7, 0x14);
            push(0xf0dab, dx);
            call(0xf0dac, 0xf02d0);
            at(0xf0db1); v[0] = _mm_setzero_ps();
        } else {
            at(0xf0d93); ax = flags.minus(ax, 2, 4);
            at(0xf0d96);
            if (flags.zf) {
                ax = slot(0xf0d98, 0x14);
                call(0xf0d9c, 0xf06b0);
                at(0xf0da1);
                at(0xf0db1); v[0] = _mm_setzero_ps();
            }
        }
        secondary_control();
        dst = pop(0xf0ea9);
        src = pop(0xf0eaa);
        bx = pop(0xf0eab);
        cx = pop(0xf0eac);
        finish(0xf0ead, 8);
    }

    // F2340. The object has a Havok component handle at +B4. Keep the
    // original flag samples before and after the two component calls.
    void component_activity() {
        at(0xf1474); ax = flags.logic(0, 4);
        s.set(0, read(0xf1476, dst + 0xc0, 2), 2);
        store(0xf147d, sp + 0x12, 0, 1);
        at(0xf1482); cx = ax;
        at(0xf1484); cx = flags.right(cx, 12, 4, false);
        at(0xf1487); s.set(1, flags.logic(cx & 1u, 1), 1);
        store(0xf148a, sp + 0x13, cx & 255u, 1);
        at(0xf148e);
        if (flags.zf) return;
        cx = read(0xf1494, dst + 0xb4);
        at(0xf149a); flags.minus(cx, ~0u, 4);
        at(0xf149d);
        if (flags.zf) return;
        dx = global(0xf149f, 0x526248);
        v[1] = constant(0xf14a5, 0x465030);
        at(0xf14ad); cx = flags.logic(cx & 0xffffu, 4);
        at(0xf14b3); src = 5 * cx;
        cx = read(0xf14b6, dx + 0x44);
        at(0xf14b9); src = flags.shift(src, 5, 4);
        at(0xf14bc); src = flags.plus(src, cx, 4);
        cx = read(0xf14be, dst + 0x148);
        at(0xf14c4); flags.logic((cx >> 8) & 0x20u, 1);
        at(0xf14c7);
        if (flags.zf) { at(0xf14c9); v[1] = _mm_setzero_ps(); }
        v[0] = constant(0xf14cc, 0x465030);
        at(0xf14d4); ax = flags.right(ax, 10, 4, false);
        at(0xf14d7); s.set(0, flags.logic(ax & 1u, 1), 1);
        store(0xf14d9, sp + 0x13, ax & 255u, 1);
        at(0xf14dd);
        if (flags.zf) { at(0xf14df); v[0] = _mm_setzero_ps(); }
        compare(0xf14e2, v[1], v[0]);
        write_float(0xf14e5, sp + 0x14, v[1]);
        at(0xf14eb);
        if (!above()) write_float(0xf14ed, sp + 0x14, v[0]);
        ax = slot(0xf14f3, 0x14);
        push(0xf14f7, ax);
        push(0xf14f8, src);
        call(0xf14f9, 0x1d5e90);
        at(0xf14fe); cx = src;
        call(0xf1500, 0x1d5e50);
        v[0] = scalar(0xf1505, sp + 0x14);
        flags.scalar_compare(v[0], constant(0xf150b, 0x465048), false);
        at(0xf1512);
        if (above()) store(0xf1514, sp + 0x12, 1, 1);
    }

    bool independent_motion() {
        s.set(1, read(0xf1519, dst + 0xc1, 1), 1);
        at(0xf151f); s.set(1, flags.logic(cx & 1u, 1), 1);
        store(0xf1522, sp + 0x13, cx & 255u, 1);
        at(0xf1526);
        if (flags.zf) {
            dx = global(0xf1528, 0x518444);
            ax = read(0xf152e, dx + 8);
            store(0xf1531, dst + 0xbc, ax);
            store(0xf1537, sp + 0x12, 1, 1);
        }
        at(0xf153c); flags.logic(bx & 255u, 1);
        at(0xf153e);
        if (!flags.zf) {
            at(0xf1540); ax = bp;
            call(0xf1542, 0xf1270);
        }
        ax = slot(0xf1547, 0x18);
        flags.minus(read(0xf154b, ax + 0x1f0, 2), 6, 2);
        at(0xf1553);
        if (flags.zf) return false;
        at(0xf1559); flags.logic(bx & 255u, 1);
        at(0xf155b);
        if (!flags.zf) return false;
        s.set(1, read(0xf1561, dst + 0xc0, 1), 1);
        at(0xf1567); s.set(1, flags.right(cx & 255u, 6, 1, false), 1);
        at(0xf156a); s.set(1, flags.logic(cx & 1u, 1), 1);
        store(0xf156d, sp + 0x13, cx & 255u, 1);
        at(0xf1571);
        if (flags.zf) return false;
        flags.minus(read(0xf1577, dst + 0x14), ~0u, 4);
        at(0xf157b);
        if (!flags.zf) {
            push(0xf157d, bp);
            at(0xf157e); s.set(2, 1, 1);
            call(0xf1580, 0xbaa80);
            at(0xf1585);
            return false;
        }
        ax = slot(0xf158a, 0x18);
        s.set(1, read(0xf158e, ax + 0x2ac, 1), 1);
        at(0xf1594); ax = flags.plus(ax, 0x2ac, 4);
        at(0xf1599); flags.logic(cx & 1u, 1);
        at(0xf159c);
        return flags.zf;
    }

    bool initialize_motion() {
        at(0xf15a2); v[0] = _mm_setzero_ps();
        at(0xf15a5); dx = sp + 0x14;
        push(0xf15a9, dx);
        push(0xf15aa, bp);
        write_float(0xf15ab, sp + 0x1c, v[0]);
        call(0xf15b1, 0xf0b30);
        at(0xf15b6); ax = bp;
        call(0xf15b8, 0xf0eb0);
        s.set(2, read(0xf15bd, sp + 0x12, 1), 1);
        at(0xf15c1); s.set(2, flags.logic((dx | ax) & 255u, 1), 1);
        s.set(0, read(0xf15c3, dst + 0xc1, 1), 1);
        at(0xf15c9); s.set(0, flags.logic(ax & 1u, 1), 1);
        store(0xf15cb, sp + 0x12, dx & 255u, 1);
        store(0xf15cf, sp + 0x13, ax & 255u, 1);
        at(0xf15d3);
        if (flags.zf) return true;
        at(0xf15d9); ax = bp;
        call(0xf15db, 0xf11a0);
        at(0xf15e0); flags.logic(ax & 255u, 1);
        at(0xf15e2);
        return !flags.zf;
    }
    void update_component() {
        flags.logic(read(0xf15e4, dst + 0x349, 1) & 1u, 1);
        at(0xf15eb);
        if (flags.zf) return;
        ax = read(0xf15f1, dst + 0xb4);
        at(0xf15f7); flags.minus(ax, ~0u, 4);
        at(0xf15fa);
        if (flags.zf) return;
        cx = global(0xf1600, 0x526248);
        dx = read(0xf1606, cx + 0x44);
        at(0xf1609); ax = flags.logic(ax & 0xffffu, 4);
        at(0xf160e); src = ax * 5;
        at(0xf1611); src = flags.shift(src, 5, 4);
        at(0xf1614); src = flags.plus(src, dx, 4);
        dx = slot(0xf1616, 0x18);
        at(0xf161a); cx = sp + 0x20;
        at(0xf161e); dx = flags.plus(dx, 0x2ac, 4);
        call(0xf1624, 0x208ed0);
        at(0xf1629); flags.logic(ax & 255u, 1);
        at(0xf162b);
        if (flags.zf) return;
        at(0xf1631); dx = sp + 0x48;
        push(0xf1635, dx);
        at(0xf1636); ax = bp;
        call(0xf1638, 0xbb050);
        at(0xf163d); ax = sp + 0x20;
        at(0xf1641); cx = sp + 0x48;
        call(0xf1645, 0x1d3580);
        update_child<native_frame_steering_power::Operation::idle>();
        at(0xf1652); ax = bp;
        call(0xf1654, 0xbb2c0);
        at(0xf1659);
    }

    // The original jump table is writable. Resolve its selected address
    // on each call and reject an unrecognized entry before invoking a child.
    void dispatch_motion() {
        s.set(1, read(0xf1692, dst + 0x348, 1), 1);
        at(0xf1698); s.set(1, flags.right(cx & 255u, 2, 1, false), 1);
        at(0xf169b); s.set(1, flags.logic(cx & 1u, 1), 1);
        store(0xf169e, sp + 0x13, cx & 255u, 1);
        at(0xf16a2);
        if (!flags.zf) return;
        dx = slot(0xf16a8, 0x18);
        ax = signed_short(0xf16ac, dx + 0x1f0);
        at(0xf16b3); flags.minus(ax, 6, 4);
        at(0xf16b6);
        if (above()) return;
        switch (Branch(read(0xf16b8, address(0xf1cdc) + ax * 4), s.image)) {
        case 0xf16bf:
            at(0xf16bf); ax = sp + 0x104;
            push(0xf16c6, ax);
            at(0xf16c7); bx = bp;
            call(0xf16c9, 0xf3310);
            at(0xf16ce);
            break;
        case 0xf16d0:
            at(0xf16d0); cx = sp + 0x104;
            push(0xf16d7, cx);
            push(0xf16d8, bp);
            call(0xf16d9, 0xf35c0);
            at(0xf16de);
            break;
        case 0xf16e0:
            at(0xf16e0); dx = sp + 0x104;
            push(0xf16e7, dx);
            push(0xf16e8, bp);
            call(0xf16e9, 0xf39a0);
            at(0xf16ee);
            break;
        case 0xf16f0:
            ax = slot(0xf16f0, 0x14);
            push(0xf16f4, ax);
            at(0xf16f5); cx = sp + 0x108;
            push(0xf16fc, cx);
            push(0xf16fd, bp);
            call(0xf16fe, 0xf4650);
            at(0xf1703);
            break;
        case 0xf1705:
            at(0xf1705); dx = sp + 0x104;
            push(0xf170c, dx);
            push(0xf170d, bp);
            call(0xf170e, 0xf5e40);
            at(0xf1713);
            break;
        case 0xf1715:
            push(0xf1715, 0);
            push(0xf1717, 0);
            push(0xf1719, 0);
            at(0xf171b); ax = sp + 0x110;
            push(0xf1722, ax);
            push(0xf1723, bp);
            call(0xf1724, 0x2090a0);
            break;
        case 0xf1729: break;
        default: throw std::runtime_error("Required original solver dispatch target unavailable");
        }
    }

    void mean_contact() {
        src = slot(0xf1747, 0x18);
        cx = read(0xf174b, src + 0x2e8);
        at(0xf1751); flags.logic(cx, 4);
        at(0xf1753); v[2] = _mm_setzero_ps();
        at(0xf1756); v[0] = v[2];
        at(0xf1759);
        if (!flags.zf && flags.sf == flags.of) {
            at(0xf175b); ax = sp + 0x238;
            at(0xf1762); dx = cx;
            do {
                v[0] = add_scalar(v[0], scalar(0xf1764, ax));
                at(0xf1768); ax = flags.plus(ax, 0xa8, 4);
                at(0xf176d); dx = flags.increment(dx, 4, true);
                at(0xf176e);
            } while (!flags.zf);
            at(0xf1770); flags.logic(cx, 4);
        }
        at(0xf1772);
        if (!flags.zf) {
            at(0xf1774); v[1] = _mm_cvtsi32_ss(v[1], si(cx));
            at(0xf1778); v[0] = _mm_div_ss(v[0], v[1]);
            at(0xf177c);
        } else {
            at(0xf177e); v[0] = v[2];
        }
        s.set(2, read(0xf1781, dst + 0xc0, 1), 1);
        at(0xf1787); s.set(2, flags.right(dx & 255u, 6, 1, false), 1);
        at(0xf178a); flags.logic(dx & 1u, 1);
        write_float(0xf178d, dst + 0x3fc, v[0]);
    }

    bool apply_constraints() {
        at(0xf165e); ax = sp + 0x104;
        call(0xf1665, 0xf1d00);
        push(0xf166a, 0);
        at(0xf166c); cx = sp + 0x24;
        at(0xf1670); ax = bp;
        store(0xf1672, sp + 0x16, 1, 1);
        call(0xf1677, 0xbb0c0);
        push(0xf167c, bp);
        at(0xf167d); ax = sp + 0x108;
        push(0xf1684, ax);
        call(0xf1685, 0x2095a0);
        at(0xf168a); flags.logic(ax & 255u, 1);
        at(0xf168c);
        if (flags.zf) return true;

        dispatch_motion();
        at(0xf1729); cx = bp;
        call(0xf172b, 0xf7650);
        update_child<native_frame_steering_power::Operation::suspension>();
        at(0xf1738); cx = sp + 0x104;
        push(0xf173f, cx);
        at(0xf1740); ax = bp;
        call(0xf1742, 0xf8210);
        mean_contact();
        at(0xf1795);
        if (flags.zf) return false;
        s.set(1, read(0xf179b, src + 0x1f0, 1), 1);
        at(0xf17a1); ax = 1;
        at(0xf17a6); ax = flags.shift(ax, cx & 255u, 4);
        at(0xf17a8); flags.logic(ax & 0x28u, 1);
        at(0xf17aa);
        if (flags.zf) return false;
        v[0] = scalar(0xf17b0, dst + 0x25c);
        compare(0xf17b8, v[0], v[2]);
        at(0xf17bb);
        if (!above()) return false;
        at(0xf17c1); ax = bp;
        call(0xf17c3, 0xcd7d0);
        at(0xf17c8); flags.logic(ax & 255u, 1);
        at(0xf17ca);
        if (!flags.zf) return false;
        s.set(1, read(0xf17d0, dst + 0x10a, 1), 1);
        at(0xf17d6); s.set(1, flags.right(cx & 255u, 2, 1, false), 1);
        at(0xf17d9); flags.logic(cx & 1u, 1);
        at(0xf17dc);
        if (!flags.zf) return false;
        limit_velocity();
        return true;
    }

    void radial_limit() {
        v[6] = scalar(0xf18c2, sp + 0x1c);
        if (!different(0xf18c8, 0xf18cb, 0xf18cc, 0xf18cf, v[6], v[1])) return;
        v[2] = scalar(0xf18d5, src + 0x1c8);
        v[2] = _mm_sub_ss(v[2], scalar(0xf18dd, dst + 0x68));
        v[3] = scalar(0xf18e2, src + 0x1cc);
        v[3] = _mm_sub_ss(v[3], scalar(0xf18ea, dst + 0x6c));
        v[1] = scalar(0xf18ef, src + 0x1c4);
        v[1] = _mm_sub_ss(v[1], scalar(0xf18f7, dst + 0x64));
        at(0xf18fc); v[0] = v[3];
        at(0xf18ff); v[0] = mul_scalar(v[0], v[3]);
        at(0xf1903); v[5] = v[2];
        at(0xf1906); v[5] = mul_scalar(v[5], v[2]);
        at(0xf190a); v[0] = add_scalar(v[0], v[5]);
        at(0xf190e); v[5] = v[1];
        at(0xf1911); v[5] = mul_scalar(v[5], v[1]);
        at(0xf1915); v[0] = add_scalar(v[0], v[5]);
        at(0xf1919); v[5] = v[6];
        at(0xf191c); v[5] = mul_scalar(v[5], v[6]);
        compare(0xf1920, v[0], v[5]);
        write_float(0xf1923, sp + 0x1c, v[0]);
        at(0xf1929);
        if (!above()) return;

        extend(0xf192b, sp + 0x1c);
        v[4] = mul_scalar(v[4], scalar(0xf192f, sp + 0x14));
        at(0xf1935); fp.st(0) = root(fp.st(0));
        round(0xf1937, sp + 0x1c);
        v[5] = scalar(0xf193b, sp + 0x1c);
        at(0xf1941); v[0] = v[5];
        at(0xf1944); v[0] = _mm_sub_ss(v[0], v[6]);
        at(0xf1948); v[0] = _mm_div_ss(v[0], v[5]);
        at(0xf194c); v[0] = mul_scalar(v[0], v[7]);
        at(0xf1950); v[3] = mul_scalar(v[3], v[0]);
        at(0xf1954); v[1] = mul_scalar(v[1], v[0]);
        at(0xf1958); v[2] = mul_scalar(v[2], v[0]);
        v[0] = scalar(0xf195c, sp + 0x20);
        at(0xf1962); v[0] = add_scalar(v[0], v[1]);
        write_float(0xf1966, sp + 0x20, v[0]);
        v[0] = scalar(0xf196c, sp + 0x24);
        at(0xf1972); v[0] = add_scalar(v[0], v[2]);
        at(0xf1976); v[3] = add_scalar(v[3], v[4]);
        write_float(0xf197a, sp + 0x24, v[0]);
        write_float(0xf1980, sp + 0x28, v[3]);
    }

    void limit_velocity() {
        src = global(0xf17e2, 0x4e7918);
        fp.push(real64(0xf17e8, 0x465ab8));
        v[0] = scalar(0xf17ee, src + 0x1c);
        ax = global(0xf17f3, 0x518444);
        extend(0xf17f8, ax + 4);
        write_float(0xf17fb, sp + 0x44, v[0]);
        v[0] = scalar(0xf1801, src + 0x20);
        write_float(0xf1806, sp + 0x3c, v[0]);
        v[0] = scalar(0xf180c, src + 0x1c0);
        write_float(0xf1814, sp + 0x1c, v[0]);
        v[0] = scalar(0xf181a, ax + 4);
        v[0] = mul_scalar(v[0], constant(0xf181f, 0x46506c));
        write_float(0xf1827, sp + 0x38, v[0]);
        call(0xf182d, 0x379338);
        round(0xf1832, sp + 0x14);
        push(0xf1836, 0);
        at(0xf1838); cx = sp + 0x24;
        at(0xf183c); ax = bp;
        call(0xf183e, 0xbb0c0);

        v[4] = scalar(0xf1843, sp + 0x44);
        at(0xf1849); v[1] = _mm_setzero_ps();
        bool below = different(0xf184c, 0xf184f, 0xf1850, 0xf1853, v[4], v[1]);
        if (below) {
            flags.scalar_compare(v[4], scalar(0xf1855, dst + 0x6c), false);
            at(0xf1859); below = above();
        }
        if (below) {
            v[4] = _mm_sub_ss(v[4], scalar(0xf185b, dst + 0x6c));
            v[0] = scalar(0xf1860, sp + 0x28);
            v[7] = scalar(0xf1866, sp + 0x38);
            v[0] = mul_scalar(v[0], scalar(0xf186c, sp + 0x14));
            at(0xf1872); v[4] = mul_scalar(v[4], v[7]);
            at(0xf1876); v[4] = add_scalar(v[4], v[0]);
            write_float(0xf187a, sp + 0x28, v[4]);
            at(0xf1880);
        } else {
            v[4] = scalar(0xf1882, sp + 0x28);
            v[7] = scalar(0xf1888, sp + 0x38);
        }
        v[0] = scalar(0xf188e, sp + 0x3c);
        if (different(0xf1894, 0xf1897, 0xf1898, 0xf189b, v[0], v[1])) {
            v[2] = scalar(0xf189d, dst + 0x6c);
            compare(0xf18a2, v[2], v[0]);
            at(0xf18a5);
            if (above()) {
                v[4] = mul_scalar(v[4], scalar(0xf18a7, sp + 0x14));
                at(0xf18ad); v[0] = _mm_sub_ss(v[0], v[2]);
                at(0xf18b1); v[0] = mul_scalar(v[0], v[7]);
                at(0xf18b5); v[0] = add_scalar(v[0], v[4]);
                at(0xf18b9); v[4] = v[0];
                write_float(0xf18bc, sp + 0x28, v[4]);
            }
        }
        radial_limit();
        at(0xf1986); dx = sp + 0x20;
        push(0xf198a, dx);
        at(0xf198b); ax = flags.logic(0, 4);
        at(0xf198d); src = bp;
        call(0xf198f, 0xb86c0);
    }

    void update_occupants() {
        ax = global(0xf1997, 0x4edf18);
        flags.minus(read(0xf199c, ax + 0xc, 1), 4, 1);
        at(0xf19a0);
        if (flags.zf) return;
        cx = slot(0xf19a6, 0x18);
        dx = read(0xf19aa, cx + 0x1ec);
        at(0xf19b0); dx = flags.right(dx, 6, 4, false);
        at(0xf19b3); flags.logic(dx & 1u, 1);
        at(0xf19b6);
        if (flags.zf) return;
        ax = global(0xf19bc, 0x4e791c);
        bp = read(0xf19c1, ax + 0x144);
        ax = slot(0xf19c7, 0x1998);
        push(0xf19ce, 0);
        at(0xf19d0); cx = sp + 0x24;
        call(0xf19d4, 0xbb0c0);
        at(0xf19d9); v[0] = v[2];
        v[0] = _mm_sub_ss(v[0], scalar(0xf19dc, bp + 0x5c));
        flags.scalar_compare(v[0], scalar(0xf19e1, sp + 0x28), false);
        at(0xf19e6);
        if (!above()) return;
        src = read(0xf19e8, dst + 0x10);
        at(0xf19eb); flags.minus(src, ~0u, 4);
        at(0xf19ee);
        if (flags.zf) return;
        do {
            dx = global(0xf19f0, 0x4e78d0);
            at(0xf19f6); ax = src;
            at(0xf19f8); ax = flags.logic(ax & 0xffffu, 4);
            at(0xf19fd); cx = 3 * ax;
            ax = read(0xf1a00, dx + 0x44);
            bx = read(0xf1a03, ax + 4 * cx + 8);
            s.set(1, read(0xf1a07, bx + 0xaa, 1), 1);
            at(0xf1a0d); dx = 1;
            at(0xf1a12); dx = flags.shift(dx, cx & 255u, 4);
            at(0xf1a14); flags.logic(dx & 1u, 1);
            at(0xf1a17);
            if (!flags.zf) {
                s.set(0, read(0xf1a19, bx + 0x10a, 1), 1);
                at(0xf1a1f); s.set(0, flags.right(ax & 255u, 7, 1, false), 1);
                at(0xf1a22); flags.logic(ax & 1u, 1);
                at(0xf1a24);
                if (flags.zf) {
                    cx = read(0xf1a26, bp + 0x28);
                    push(0xf1a29, cx);
                    at(0xf1a2a); dx = sp + 0x80;
                    store(0xf1a31, sp + 0xfc, 0xffffu, 2);
                    call(0xf1a3b, 0xd7c60);
                    push(0xf1a40, 0);
                    push(0xf1a42, ~0u);
                    push(0xf1a44, ~0u);
                    push(0xf1a46, ~0u);
                    push(0xf1a48, src);
                    push(0xf1a49, dx);
                    call(0xf1a4a, 0xd9180);
                    at(0xf1a4f); v[2] = _mm_setzero_ps();
                }
            }
            src = read(0xf1a52, bx + 0xc);
            at(0xf1a55); flags.minus(src, ~0u, 4);
            at(0xf1a58);
        } while (!flags.zf);
    }

    void blend_input() {
        flags.logic(read(0xf1a5a, dst + 0x148, 1) & 1u, 1);
        ax = read(0xf1a61, dst + 0x134);
        at(0xf1a67);
        if (!flags.zf) {
            at(0xf1a69); ax = flags.logic(ax | 0x800000u, 4);
            at(0xf1a6e);
        } else {
            at(0xf1a70); ax = flags.logic(ax & 0xff7fffffu, 4);
        }
        store(0xf1a75, dst + 0x134, ax);
        at(0xf1a7b); ax = flags.right(ax, 23, 4, false);
        at(0xf1a7e); flags.logic(ax & 1u, 1);
        at(0xf1a80);
        if (!flags.zf) {
            v[1] = constant(0xf1a82, 0x465030);
            flags.scalar_compare(v[1], scalar(0xf1a8a, dst + 0x2c4), false);
            at(0xf1a91);
            if (above()) {
                src = slot(0xf1a97, 0x18);
                v[0] = scalar(0xf1a9b, src + 0x25c);
                cx = global(0xf1aa3, 0x518444);
                v[0] = mul_scalar(v[0], scalar(0xf1aa9, cx + 4));
                v[0] = add_scalar(v[0], scalar(0xf1aae, dst + 0x2c4));
                compare(0xf1ab6, v[0], v[1]);
                write_float(0xf1ab9, dst + 0x2c4, v[0]);
                at(0xf1ac1);
                if (above()) { at(0xf1ac3); v[0] = v[1]; }
                write_float(0xf1ac6, dst + 0x2c4, v[0]);
                store(0xf1ace, sp + 0x12, 1, 1);
                at(0xf1ad3);
                return;
            }
        } else {
            v[0] = scalar(0xf1ad5, dst + 0x2c4);
            compare(0xf1add, v[0], v[2]);
            at(0xf1ae0);
            if (above()) {
                src = slot(0xf1ae2, 0x18);
                v[1] = scalar(0xf1ae6, src + 0x25c);
                dx = global(0xf1aee, 0x518444);
                v[1] = mul_scalar(v[1], scalar(0xf1af4, dx + 4));
                at(0xf1af9); v[0] = _mm_sub_ss(v[0], v[1]);
                compare(0xf1afd, v[0], v[2]);
                write_float(0xf1b00, dst + 0x2c4, v[0]);
                at(0xf1b08);
                if (!above()) { at(0xf1b0a); v[0] = v[2]; }
                write_float(0xf1b0d, dst + 0x2c4, v[0]);
                store(0xf1b15, sp + 0x12, 1, 1);
                at(0xf1b1a);
                return;
            }
        }
        src = slot(0xf1b1c, 0x18);
    }

    void exclude_contacts() {
        cx = read(0xf1b70, src + 0x2f0);
        at(0xf1b76); flags.logic(cx, 4);
        at(0xf1b78);
        if (flags.zf || flags.sf != flags.of) return;
        ax = read(0xf1b7a, src + 0x2f4);
        at(0xf1b80); ax = flags.plus(ax, 0x48, 4);
        at(0xf1b83); src = cx;
        do {
            cx = read(0xf1b85, ax - 0x44);
            at(0xf1b88); cx = flags.right(cx, 4, 4, false);
            at(0xf1b8b); flags.logic(cx & 1u, 1);
            at(0xf1b8e);
            if (!flags.zf) {
                cx = read(0xf1b90, ax);
                at(0xf1b92); flags.minus(cx, ~0u, 4);
                at(0xf1b95);
                if (!flags.zf) {
                    at(0xf1b97); bp = 1;
                    at(0xf1b9c); bp = flags.shift(bp, cx & 255u, 4);
                    at(0xf1b9e); bp = ~bp;
                    at(0xf1ba0); dx = flags.logic(dx & bp, 4);
                }
            }
            at(0xf1ba2); ax = flags.plus(ax, 0x4c, 4);
            at(0xf1ba5); src = flags.increment(src, 4, true);
            at(0xf1ba6);
        } while (!flags.zf);
    }
    void update_contact_mask() {
        extend(0xf1b20, dst + 0x354);
        at(0xf1b26); fp.st(0) = std::fabs(fp.st(0));
        extend(0xf1b28, src + 0x214);
        exchange(0xf1b2e);
        at(0xf1b30); s.compare_and_pop(fp.st(1));
        at(0xf1b32); fp.pop();
        at(0xf1b34);
        if (flags.cf) {
            at(0xf1b3a); s.set(3, flags.logic(0, 1), 1);
        } else {
            at(0xf1b36); s.set(3, 1, 1);
            at(0xf1b38);
        }
        s.set(0, read(0xf1b3c, dst + 0x348, 2), 2);
        at(0xf1b43); s.set(1, ax, 1);
        at(0xf1b45); s.set(1, flags.right(cx & 255u, 5, 1, false), 1);
        at(0xf1b48); s.set(1, flags.logic(cx & 1u, 1), 1);
        at(0xf1b4b);
        if (flags.zf) {
            s.set(0, read(0xf1b51, dst + 0x348, 1), 1);
        } else {
            at(0xf1b4d); s.set(0, flags.right(ax & 255u, 1, 1, false), 1);
            at(0xf1b4f);
        }
        at(0xf1b57); s.set(0, flags.logic(ax & 1u, 1), 1);
        at(0xf1b59); flags.minus(bx & 255u, ax & 255u, 1);
        at(0xf1b5b); s.set(0, !flags.zf, 1);
        at(0xf1b5e); flags.logic(ax & 255u, 1);
        at(0xf1b60);
        if (flags.zf) {
            bp = slot(0xf1c00, 0x1998);
            return;
        }

        at(0xf1b66); s.set(2, bx, 1);
        at(0xf1b68); s.set(2, flags.minus(0, dx & 255u, 1), 1);
        at(0xf1b6a); dx = flags.borrow(dx, dx, 4);
        at(0xf1b6c); flags.logic(cx & 255u, 1);
        at(0xf1b6e);
        if (!flags.zf) exclude_contacts();
        bp = slot(0xf1ba8, 0x1998);
        push(0xf1baf, dx);
        push(0xf1bb0, 0);
        push(0xf1bb2, ~0u);
        push(0xf1bb4, bp);
        call(0xf1bb5, 0xbb6e0);

        s.set(2, read(0xf1bba, dst + 0x348, 1), 1);
        at(0xf1bc0); s.set(2, flags.right(dx & 255u, 5, 1, false), 1);
        at(0xf1bc3); flags.logic(dx & 1u, 1);
        at(0xf1bc6);
        if (!flags.zf) {
            at(0xf1bc8); flags.logic(bx & 255u, 1);
            at(0xf1bca);
            if (!flags.zf) {
                modify_control(dst + 0x348, 0xf1bcc, 2, true);
                modify_control(dst + 0x348, 0xf1bd3, 0xfe, false);
                at(0xf1bda);
                return;
            }
            modify_control(dst + 0x348, 0xf1bdc, 0xfd, false);
        } else {
            modify_control(dst + 0x348, 0xf1bec, 0xfd, false);
            at(0xf1bf3); flags.logic(bx & 255u, 1);
            at(0xf1bf5);
            if (!flags.zf) {
                modify_control(dst + 0x348, 0xf1bf7, 1, true);
                at(0xf1bfe);
                return;
            }
        }
        modify_control(dst + 0x348, 0xf1be3, 0xfe, false);
        at(0xf1bea);
    }

    bool needs_refresh() {
        ax = read(0xf1c07, dst + 0x14);
        at(0xf1c0a); src = flags.logic(~0u, 4);
        at(0xf1c0d); s.set(3, flags.logic(0, 1), 1);
        at(0xf1c0f); flags.minus(ax, src, 4);
        at(0xf1c11);
        if (flags.zf) {
            flags.minus(read(0xf1c13, dst + 0xb4), src, 4);
            at(0xf1c19);
            if (!flags.zf) {
                flags.logic(read(0xf1c1b, dst + 0xc1, 1) & 1u, 1);
                at(0xf1c22);
            }
            if (flags.zf) { at(0xf1c24); s.set(3, 1, 1); }
        }
        at(0xf1c26); ax = bp;
        call(0xf1c28, 0x115600);
        at(0xf1c2d); flags.logic(ax & 255u, 1);
        at(0xf1c2f);
        if (!flags.zf) {
            ax = global(0xf1c31, 0x4e78d0);
            cx = read(0xf1c36, ax + 0x44);
            dx = slot(0xf1c39, 0x40);
            cx = read(0xf1c3d, cx + dx + 8);
            ax = signed_short(0xf1c41, cx + 0x12a);
            at(0xf1c48); ax = flags.plus(ax, cx, 4);
            flags.minus(read(0xf1c4a, ax + 0x68), src, 4);
            at(0xf1c4d);
            if (flags.zf) return true;
            flags.minus(read(0xf1c4f, ax), src, 4);
            at(0xf1c51);
            if (flags.zf) return true;
            flags.minus(read(0xf1c53, ax + 6, 2), src & 0xffffu, 2);
            at(0xf1c57);
            if (flags.zf) return true;
            flags.minus(read(0xf1c59, ax + 0x7c), 0x400000c, 4);
            at(0xf1c60);
            if (!flags.zf) return true;
        }
        at(0xf1c62); flags.logic(bx & 255u, 1);
        at(0xf1c64);
        return !flags.zf;
    }

    void publish_update() {
        if (needs_refresh()) {
            at(0xf1c66); ax = bp;
            store(0xf1c68, sp + 0x12, 1, 1);
            call(0xf1c6d, 0xbc910);
        }
        at(0xf1c72); ax = flags.logic(0, 4);
        store(0xf1c74, sp + 0x20, ax);
        store(0xf1c78, sp + 0x24, ax);
        store(0xf1c7c, sp + 0x28, ax);
        at(0xf1c80); ax = 0x7000101;
        push(0xf1c85, bp);
        store(0xf1c86, sp + 0x24, ax);
        store(0xf1c8a, sp + 0x28, ax);
        call(0xf1c8e, 0xe7e60);
        at(0xf1c93); cx = sp + 0x20;
        update_child<native_frame_steering_power::Operation::animation>();
        at(0xf1ca0); s.set(3, flags.logic((bx | ax) & 255u, 1), 1);
        at(0xf1ca2); cx = dst + 0x3d0;
        at(0xf1ca8); ax = bp;
        store(0xf1caa, dst + 0x3bc, src);
        store(0xf1cb0, dst + 0x3c4, src);
        store(0xf1cb6, dst + 0x3c8, src);
        store(0xf1cbc, dst + 0x3cc, src);
        if (!native_frame_root_point::transfer_live(s, 0xf2be2u, 0xf1cc2u, address(0xf1cc7u), ax, cx))
            call(0xf1cc2, 0xbade0);
        s.set(1, read(0xf1cc7, sp + 0x12, 1), 1);
        dst = pop(0xf1ccb);
        src = pop(0xf1ccc);
        at(0xf1ccd); s.set(0, bx, 1);
        bp = pop(0xf1ccf);
        at(0xf1cd0); s.set(0, flags.logic((ax | cx) & 255u, 1), 1);
        bx = pop(0xf1cd2);
        at(0xf1cd3); sp = flags.plus(sp, 0x1984, 4);
        finish(0xf1cd9, 4);
    }

    void update() {
        native_frame_steering_power::Controller controller{s};
        at(0xf1420); ax = 0x1984;
        call(0xf1425, 0x326af0);
        cx = global(0xf142a, 0x4e78d0);
        dx = read(0xf1430, cx + 0x44);
        cx = global(0xf1433, 0x4eb114);
        push(0xf1439, bx);
        push(0xf143a, bp);
        bp = slot(0xf143b, 0x1990);
        at(0xf1442); ax = bp;
        at(0xf1444); ax = flags.logic(ax & 0xffffu, 4);
        at(0xf1449); ax *= 3;
        at(0xf144c); ax = flags.shift(ax, 2, 4);
        push(0xf144f, src);
        store(0xf1450, sp + 0x3c, ax);
        push(0xf1454, dst);
        dst = read(0xf1455, dx + ax + 8);
        ax = read(0xf1459, dst);
        at(0xf145b); ax = flags.logic(ax & 0xffffu, 4);
        at(0xf1460); ax = flags.shift(ax, 4, 4);
        dx = read(0xf1463, ax + cx + 8);
        at(0xf1467); ax = bp;
        store(0xf1469, sp + 0x18, dx);
        call(0xf146d, 0xf2960);
        at(0xf1472); s.set(3, ax, 1);
        component_activity();
        if (independent_motion()) {
            bool reset = true;
            if (initialize_motion()) reset = apply_constraints();
            else update_component();
            if (reset) { at(0xf1994); v[2] = _mm_setzero_ps(); }
            update_occupants();
            blend_input();
            update_contact_mask();
        }
        publish_update();
    }

    // F15D0. Alternate controller selected by steering type 2. The four
    // length checks compare the extended value to epsilon, then normalize
    // using the rounded copy. The two values differ near the threshold.
    template<Word Spill> bool usable_length() {
        round(Spill, sp + 4, false);
        at(Spill + 4); fp.st(0) = std::fabs(fp.st(0));
        extend(Spill + 6, address(0x46504c));
        at(Spill + 12); s.compare_and_pop(fp.st(1));
        at(Spill + 14); fp.pop();
        at(Spill + 16);
        return !above();
    }

    void primary_heading() {
        ax = read(0xf06dd, src + 0x150);
        cx = read(0xf06e3, src + 0x154);
        store(0xf06e9, sp + 0x14, ax);
        extend(0xf06ed, sp + 0x14);
        scale(0xf06f1, sp + 0x14);
        store(0xf06f5, sp + 0x18, cx);
        extend(0xf06f9, sp + 0x18);
        v[2] = scalar(0xf06fd, src + 0x1b4);
        scale(0xf0705, sp + 0x18);
        v[1] = scalar(0xf0709, src + 0x1b8);
        v[0] = scalar(0xf0711, src + 0x1b0);
        at(0xf0719); v[3] = v[2];
        combine(0xf071c);
        at(0xf071e); v[3] = mul_scalar(v[3], v[2]);
        at(0xf0722); v[0] = mul_scalar(v[0], v[0]);
        at(0xf0726); v[0] = add_scalar(v[0], v[3]);
        at(0xf072a); fp.st(0) = root(fp.st(0));
        v[3] = constant(0xf072c, 0x465030);
        at(0xf0734); v[2] = v[1];
        at(0xf0737); v[2] = mul_scalar(v[2], v[1]);
        at(0xf073b); v[0] = add_scalar(v[0], v[2]);
        write_float(0xf073f, sp + 8, v[0]);
        if (usable_length<0xf0745>()) {
            at(0xf0757); v[0] = v[3];
            v[0] = _mm_div_ss(v[0], scalar(0xf075a, sp + 4));
            at(0xf0760); v[1] = v[0];
            v[1] = mul_scalar(v[1], scalar(0xf0763, sp + 0x14));
            v[0] = mul_scalar(v[0], scalar(0xf0769, sp + 0x18));
            at(0xf076f);
        } else {
            v[0] = scalar(0xf0771, sp + 0x18);
            v[1] = scalar(0xf0777, sp + 0x14);
        }
    }

    void projected_heading() {
        cx = read(0xf077d, src + 0x74);
        ax = read(0xf0780, src + 0x70);
        store(0xf0783, sp + 0x10, cx);
        extend(0xf0787, sp + 0x10);
        scale(0xf078b, sp + 0x10);
        store(0xf078f, sp + 0xc, ax);
        extend(0xf0793, sp + 0xc);
        v[2] = scalar(0xf0797, src + 0x1b0);
        scale(0xf079f, sp + 0xc);
        v[4] = scalar(0xf07a3, src + 0x1b4);
        cx = global(0xf07ab, 0x46fc18);
        at(0xf07b1); v[6] = _mm_setzero_ps();
        combine(0xf07b4);
        at(0xf07b6); v[2] = mul_scalar(v[2], v[1]);
        at(0xf07ba); v[4] = mul_scalar(v[4], v[0]);
        at(0xf07be); v[2] = _mm_sub_ss(v[2], v[4]);
        at(0xf07c2); fp.st(0) = root(fp.st(0));
        write_float(0xf07c4, sp + 0x1c, v[2]);
        v[2] = scalar(0xf07ca, src + 0x1b4);
        at(0xf07d2); v[2] = mul_scalar(v[2], v[1]);
        v[1] = scalar(0xf07d6, src + 0x1b0);
        at(0xf07de); v[1] = mul_scalar(v[1], v[0]);
        at(0xf07e2); v[2] = add_scalar(v[2], v[1]);
        write_float(0xf07e6, sp + 0x20, v[2]);
        if (usable_length<0xf07ec>()) {
            v[4] = scalar(0xf07fe, sp + 4);
            v[0] = scalar(0xf0804, sp + 0x10);
            at(0xf080a); flags.scalar_compare(v[4], v[6], true);
            at(0xf080d); v[2] = v[3];
            at(0xf0810); v[2] = _mm_div_ss(v[2], v[4]);
            at(0xf0814); s.set(0, flags.bits() | 2u, 1, 8);
            at(0xf0815); flags.logic(s.reg(0, 1, 8) & 0x44u, 1);
            at(0xf0818); v[1] = v[2];
            v[1] = mul_scalar(v[1], scalar(0xf081b, sp + 0xc));
            at(0xf0821); v[0] = mul_scalar(v[0], v[2]);
            write_float(0xf0825, sp + 0xc, v[1]);
            write_float(0xf082b, sp + 0x10, v[0]);
            at(0xf0831);
            if (flags.pf) return;
        }
        ax = read(0xf0833, cx);
        store(0xf0835, sp + 0xc, ax);
        ax = read(0xf0839, cx + 4);
        v[1] = scalar(0xf083c, sp + 0xc);
        store(0xf0842, sp + 0x10, ax);
        v[0] = scalar(0xf0846, sp + 0x10);
    }

    void normalize_heading() {
        ax = read(0xf084c, src + 0x150);
        store(0xf0852, sp + 0x14, ax);
        ax = read(0xf0856, src + 0x154);
        store(0xf085c, sp + 0x18, ax);
        extend(0xf0860, sp + 0x18);
        scale(0xf0864, sp + 0x18);
        at(0xf0868); v[2] = v[6];
        extend(0xf086b, sp + 0x14);
        at(0xf086f); v[2] = _mm_sub_ss(v[2], v[0]);
        scale(0xf0873, sp + 0x14);
        write_float(0xf0877, sp + 0x24, v[2]);
        combine(0xf087d);
        at(0xf087f); fp.st(0) = root(fp.st(0));
        if (usable_length<0xf0881>()) {
            v[7] = scalar(0xf0893, sp + 4);
            v[4] = scalar(0xf0899, sp + 0x18);
            at(0xf089f); flags.scalar_compare(v[7], v[6], true);
            at(0xf08a2); s.set(0, flags.bits() | 2u, 1, 8);
            at(0xf08a3); flags.logic(s.reg(0, 1, 8) & 0x44u, 1);
            at(0xf08a6); v[2] = v[3];
            at(0xf08a9); v[2] = _mm_div_ss(v[2], v[7]);
            at(0xf08ad); v[5] = v[2];
            v[5] = mul_scalar(v[5], scalar(0xf08b0, sp + 0x14));
            at(0xf08b6); v[4] = mul_scalar(v[4], v[2]);
            at(0xf08ba);
            if (flags.pf) return;
        }
        ax = read(0xf08bc, cx);
        cx = read(0xf08be, cx + 4);
        store(0xf08c1, sp + 0x14, ax);
        v[5] = scalar(0xf08c5, sp + 0x14);
        store(0xf08cb, sp + 0x18, cx);
        v[4] = scalar(0xf08cf, sp + 0x18);
    }

    void blended_heading() {
        at(0xf08d5); v[7] = v[4];
        at(0xf08d8); v[7] = mul_scalar(v[7], v[0]);
        at(0xf08dc); v[2] = v[5];
        at(0xf08df); v[2] = mul_scalar(v[2], v[1]);
        at(0xf08e3); v[7] = add_scalar(v[7], v[2]);
        at(0xf08e7); v[2] = v[3];
        at(0xf08ea); v[2] = _mm_sub_ss(v[2], v[7]);
        at(0xf08ee); v[0] = mul_scalar(v[0], v[2]);
        at(0xf08f2); v[0] = add_scalar(v[0], v[4]);
        write_float(0xf08f6, sp + 0x18, v[0]);
        extend(0xf08fc, sp + 0x18);
        scale(0xf0900, sp + 0x18);
        at(0xf0904); v[1] = mul_scalar(v[1], v[2]);
        at(0xf0908); v[1] = add_scalar(v[1], v[5]);
        write_float(0xf090c, sp + 0x14, v[1]);
        extend(0xf0912, sp + 0x14);
        scale(0xf0916, sp + 0x14);
        combine(0xf091a);
        at(0xf091c); fp.st(0) = root(fp.st(0));
        if (usable_length<0xf091e>()) {
            v[2] = scalar(0xf0930, sp + 4);
            at(0xf0936); flags.scalar_compare(v[2], v[6], true);
            at(0xf0939); v[3] = _mm_div_ss(v[3], v[2]);
            at(0xf093d); s.set(0, flags.bits() | 2u, 1, 8);
            at(0xf093e); flags.logic(s.reg(0, 1, 8) & 0x44u, 1);
            at(0xf0941); v[4] = v[3];
            at(0xf0944); v[4] = mul_scalar(v[4], v[1]);
            at(0xf0948); v[0] = mul_scalar(v[0], v[3]);
            write_float(0xf094c, sp + 0x14, v[4]);
            write_float(0xf0952, sp + 0x18, v[0]);
            at(0xf0958);
            if (flags.pf) return;
        }
        ax = slot(0xf095a, 0xc);
        cx = slot(0xf095e, 0x10);
        store(0xf0962, sp + 0x14, ax);
        store(0xf0966, sp + 0x18, cx);
    }

    void heading_error() {
        extend(0xf096a, sp + 0x18);
        push(0xf096e, bx);
        at(0xf096f); fp.st(0) = -fp.st(0);
        extend(0xf0971, sp + 0x24);
        scale(0xf0975, sp + 0x18);
        exchange(0xf0979);
        scale(0xf097b, sp + 0x20);
        combine(0xf097f);
        extend(0xf0981, sp + 0x1c);
        scale(0xf0985, sp + 0x24);
        extend(0xf0989, sp + 0x18);
        scale(0xf098d, sp + 0x20);
        combine(0xf0991);
        at(0xf0993); s.arctangent();
        at(0xf0995); fp.st(0) = std::fabs(fp.st(0));
        extend(0xf0997, address(0x465540));
        exchange(0xf099d);
        at(0xf099f); s.compare_and_pop(fp.st(1));
        at(0xf09a1); fp.pop();
        at(0xf09a3);
        if (!flags.cf) {
            at(0xf09a5); s.set(3, 1, 1);
            at(0xf09a7);
        } else {
            at(0xf09a9); s.set(3, flags.logic(0, 1), 1);
        }
        at(0xf09ab); flags.logic(bx & 255u, 1);
        extend(0xf09ad, sp + 0x24);
        scale(0xf09b1, sp + 0x10);
        extend(0xf09b5, sp + 0x28);
        scale(0xf09b9, sp + 0x20);
        combine(0xf09bd);
        extend(0xf09bf, sp + 0x14);
        scale(0xf09c3, sp + 0x24);
        extend(0xf09c7, sp + 0x10);
        scale(0xf09cb, sp + 0x20);
        combine(0xf09cf);
        at(0xf09d1); s.arctangent();
        round(0xf09d3, sp + 8);
        v[1] = scalar(0xf09d7, sp + 8);
        at(0xf09dd);
        if (flags.zf) {
            at(0xf09f8); v[0] = v[6];
            return;
        }
        compare(0xf09df, v[1], v[6]);
        at(0xf09e2);
        if (above()) {
            v[0] = constant(0xf09e4, 0x4653e8);
            at(0xf09ec);
        } else {
            v[0] = constant(0xf09ee, 0x46524c);
            at(0xf09f6);
        }
    }

    void heading_rate() {
        v[3] = scalar(0xf09fb, src + 0x1b0);
        v[2] = scalar(0xf0a03, src + 0x1b4);
        at(0xf0a0b); v[4] = v[3];
        at(0xf0a0e); v[4] = mul_scalar(v[4], v[3]);
        at(0xf0a12); v[3] = v[2];
        at(0xf0a15); v[3] = mul_scalar(v[3], v[2]);
        at(0xf0a19); v[0] = add_scalar(v[0], v[1]);
        v[1] = scalar(0xf0a1d, src + 0x1b8);
        at(0xf0a25); v[2] = v[1];
        at(0xf0a28); v[4] = add_scalar(v[4], v[3]);
        at(0xf0a2c); v[2] = mul_scalar(v[2], v[1]);
        at(0xf0a30); v[4] = add_scalar(v[4], v[2]);
        if (different(0xf0a34, 0xf0a37, 0xf0a38, 0xf0a3b, v[4], v[6])) {
            at(0xf0a3d); ax = flags.logic(0, 4);
            at(0xf0a3f); flags.logic(bx & 255u, 1);
            at(0xf0a41); s.set(0, flags.zf, 1);
            at(0xf0a44);
        } else ax = signed_byte(0xf0a46, src + 0x38b);
        store(0xf0a4d, src + 0x38b, ax & 255u, 1);
        v[1] = scalar(0xf0a53, dx + 0x220);
        at(0xf0a5b); v[1] = mul_scalar(v[1], v[0]);
        v[0] = constant(0xf0a5f, 0x465478);
        compare(0xf0a67, v[0], v[1]);
        at(0xf0a6a);
        if (!above()) {
            v[0] = constant(0xf0a6c, 0x4654b0);
            compare(0xf0a74, v[1], v[0]);
            at(0xf0a77);
        }
        if (above()) { at(0xf0a79); v[1] = v[0]; }
        v[1] = mul_scalar(v[1], constant(0xf0a7c, 0x46553c));
        at(0xf0a84); dx = flags.plus(dx, 0x22c, 4);
        compare(0xf0a8a, v[6], v[1]);
        at(0xf0a8d);
        if (above()) {
            v[3] = scalar(0xf0a8f, dx + 4);
            at(0xf0a94);
        } else v[3] = scalar(0xf0a96, dx);
        ax = global(0xf0a9a, 0x518444);
        v[0] = scalar(0xf0a9f, ax + 4);
        at(0xf0aa4); cx = src + 0x358;
        write_float(0xf0aaa, sp + 8, v[0]);
        v[0] = scalar(0xf0ab0, cx);
        at(0xf0ab4); v[3] = mul_scalar(v[3], v[1]);
        adjust_rate<0xf0ab8, 8>();
    }

    void alternate_steering() {
        at(0xf06b0); sp = flags.minus(sp, 0x28, 4);
        cx = global(0xf06b3, 0x4e78d0);
        dx = read(0xf06b9, cx + 0x44);
        cx = global(0xf06bc, 0x4eb114);
        at(0xf06c2); ax = flags.logic(ax & 0xffffu, 4);
        at(0xf06c7); ax *= 3;
        push(0xf06ca, src);
        src = read(0xf06cb, dx + 4 * ax + 8);
        ax = read(0xf06cf, src);
        at(0xf06d1); ax = flags.logic(ax & 0xffffu, 4);
        at(0xf06d6); ax = flags.shift(ax, 4, 4);
        dx = read(0xf06d9, ax + cx + 8);
        primary_heading();
        projected_heading();
        normalize_heading();
        blended_heading();
        heading_error();
        heading_rate();

        at(0xf0af2); flags.logic(bx & 255u, 1);
        bx = pop(0xf0af4);
        at(0xf0af5);
        bool active = !flags.zf;
        if (active) {
            v[0] = scalar(0xf0af7, sp + 8);
            flags.scalar_compare(v[0], constant(0xf0afd, 0x465420), false);
            at(0xf0b04); active = above();
        }
        if (active) {
            at(0xf0b06); s.set(0, 1, 1);
            at(0xf0b08);
        } else {
            at(0xf0b0a); s.set(0, flags.logic(0, 1), 1);
        }
        at(0xf0b0c); flags.logic(ax & 255u, 1);
        at(0xf0b0e);
        if (!flags.zf) {
            modify_control(src + 0x349, 0xf0b10, 2, true);
            src = pop(0xf0b17);
            at(0xf0b18); sp = flags.plus(sp, 0x28, 4);
            finish(0xf0b1b);
        } else {
            modify_control(src + 0x349, 0xf0b1c, 0xfd, false);
            src = pop(0xf0b23);
            at(0xf0b24); sp = flags.plus(sp, 0x28, 4);
            finish(0xf0b27);
        }
    }
};
} // namespace halo2::native_vehicle_controller
