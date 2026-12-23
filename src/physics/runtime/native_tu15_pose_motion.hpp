#pragma once

#include "physics/runtime/native_tu15_observed_contact_frame.hpp"
#include "physics/runtime/native_tu15_portal_predicate_leaves.hpp"
#include "physics/runtime/native_tu15_register_block.hpp"

namespace halo2::native_pose_motion {
using namespace native_tu15_contact;
using native_tu15_leaves::ordered_add_ss;
using native_tu15_leaves::ordered_mul_ss;
enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };

// C97E0 constructs a one-dimensional acceleration / coast / braking
// profile. C9AB0 synchronizes two profiles before C9C30 samples them.
// The same source stack is used by the caller and the sign-reversed solve.
// Preserve the single-precision round trips and each observable store.
template<class State> struct Motion : Frame<State,0> {
    using Base = Frame<State,0>;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::at;
    using Base::read;
    using Base::store;
    using Base::push;
    using Base::pop;
    using Base::finish;
    decltype(WorldState::xmm) &x = s.xmm;
    decltype(WorldState::fp) &fp = s.fp;

    __m128 scalar(Word site, Word address) {
        return _mm_set_ss(f(read(site,address)));
    }
    long double extended(Word site, Word address) {
        return ext(f(read(site,address)));
    }
    void spill_pop(Word site, Word address) {
        at(site);
        w(s.memory,s.observe,site,address,4,u(spill(fp.st(0))));
        fp.pop();
    }
    void save(Word site, Word address, unsigned lane) {
        store(site,address,4,u(_mm_cvtss_f32(x[lane])));
    }
    void test_direction(Word site) {
        at(site); flags.logic(gp[eax] & 255u,1);
    }
    bool above(Word branch) {
        at(branch); return !flags.cf && !flags.zf;
    }
    void compare(Word site, unsigned a, unsigned b) {
        at(site); flags.scalar_compare(x[a],x[b],false);
    }
    void leave(Word restore, Word ret) {
        pop(restore,esi);
        finish(ret,20);
    }
    bool stationary() {
        fp.push(extended(0xc97e0,gp[esp]+4));
        x[1] = scalar(0xc97e4,gp[esp]+4);
        x[5] = scalar(0xc97ea,gp[esp]+8);
        at(0xc97f0); fp.st(0) = std::fabs(fp.st(0));
        fp.push(extended(0xc97f2,0x46a180));
        push(0xc97f8,gp[esi]);
        gp[esi] = read(0xc97f9,gp[esp]+24);
        at(0xc97fd); s.compare_and_pop(fp.st(1));
        at(0xc97ff); fp.pop();
        save(0xc9801,gp[esi]+4,1);
        save(0xc9806,gp[esi]+8,5);
        if (!above(0xc980b)) return false;
        fp.push(extended(0xc980d,gp[esp]+12));
        at(0xc9811); fp.st(0) = std::fabs(fp.st(0));
        fp.push(extended(0xc9813,0x46a180));
        at(0xc9819); s.compare_and_pop(fp.st(1));
        at(0xc981b); fp.pop();
        return above(0xc981d);
    }
    bool initialize() {
        if (stationary()) {
            at(0xc981f); gp[eax] = 1;
            at(0xc9824);
        } else {
            at(0xc9826); gp[eax] = flags.logic(0,4);
        }
        test_direction(0xc9828);
        at(0xc982a); x[0] = _mm_setzero_ps();
        store(0xc982d,gp[esi],1,gp[eax] & 255u);
        at(0xc982f);
        if (flags.zf) return true;
        save(0xc9831,gp[esi]+12,0);
        save(0xc9836,gp[esi]+16,0);
        save(0xc983b,gp[esi]+24,0);
        save(0xc9840,gp[esi]+28,0);
        save(0xc9845,gp[esi]+20,0);
        return false;
    }
    bool reverse_motion() {
        compare(0xc984e,5,0);
        fp.push(extended(0xc9851,0x46a0d0));
        fp.st(0) = divide(fp.st(0),extended(0xc9857,gp[esp]+20));
        spill_pop(0xc985b,gp[esp]+8);
        fp.push(extended(0xc985f,gp[esp]+12));
        at(0xc9863); fp.st(0) = std::fabs(fp.st(0));
        fp.st(0) = mul(fp.st(0),extended(0xc9865,gp[esp]+8));
        spill_pop(0xc9869,gp[esp]+12);
        if (above(0xc986d)) {
            at(0xc986f); s.set(eax,1,1,0);
            at(0xc9871);
        } else {
            at(0xc9873); s.set(eax,flags.logic(0,1),1,0);
        }
        x[4] = scalar(0xc9875,gp[esp]+12);
        x[2] = scalar(0xc987b,0x46a0cc);
        register_block(s,[&](auto visit) {
            visit(0xc9883); x[3] = x[4];
            visit(0xc9886); x[3] = ordered_mul_ss(x[3],x[2]);
            visit(0xc988a); x[3] = ordered_mul_ss(x[3],x[5]);
            visit(0xc988e); x[3] = ordered_mul_ss(x[3],x[2]);
            visit(0xc9892); x[3] = ordered_add_ss(x[3],x[1]);
            visit(0xc9896); flags.scalar_compare(x[0],x[3],false);
        });
        return above(0xc9899);
    }

    void reflect_component(Word load, Word product, Word write, Word offset) {
        x[1] = scalar(load,gp[esi]+offset);
        at(product); x[1] = ordered_mul_ss(x[1],x[0]);
        save(write,gp[esi]+offset,1);
    }
    void reflect() {
        gp[eax] = read(0xc989b,gp[esp]+20);
        gp[ecx] = read(0xc989f,gp[esp]+16);
        push(0xc98a3,gp[esi]);
        push(0xc98a4,gp[eax]);
        push(0xc98a5,gp[ecx]);
        at(0xc98a6); x[2] = x[0];
        at(0xc98a9); gp[esp] = flags.minus(gp[esp],8,4);
        at(0xc98ac); x[2] = _mm_sub_ss(x[2],x[5]);
        save(0xc98b0,gp[esp]+4,2);
        at(0xc98b6); x[0] = _mm_sub_ss(x[0],x[1]);
        save(0xc98ba,gp[esp],0);
        push(0xc98bf,0xc98c4);
        plan();
        x[0] = scalar(0xc98c4,0x46a0dc);
        reflect_component(0xc98cc,0xc98d1,0xc98d5,4);
        reflect_component(0xc98da,0xc98df,0xc98e3,8);
        reflect_component(0xc98e8,0xc98ed,0xc98f1,12);
        reflect_component(0xc98f6,0xc98fb,0xc98ff,24);
    }

    bool brake_only() {
        register_block(s,[&](auto visit) {
            visit(0xc9908); x[3] = x[5];
            visit(0xc990b); x[3] = ordered_mul_ss(x[3],x[2]);
            visit(0xc990f); x[3] = ordered_mul_ss(x[3],x[4]);
            visit(0xc9913); x[3] = ordered_add_ss(x[3],x[1]);
            visit(0xc9917); flags.scalar_compare(x[0],x[3],false);
        });
        save(0xc991a,gp[esp]+24,3);
        if (!above(0xc9920)) return false;
        x[1] = ordered_mul_ss(x[1],scalar(0xc9922,0x46a11c));
        register_block(s,[&](auto visit) {
            visit(0xc992a); x[2] = x[5];
            visit(0xc992d); x[2] = ordered_mul_ss(x[2],x[5]);
            visit(0xc9931); x[2] = _mm_div_ss(x[2],x[1]);
            visit(0xc9935); x[5] = _mm_div_ss(x[5],x[2]);
            visit(0xc9939); x[1] = x[0];
            visit(0xc993c); x[1] = _mm_sub_ss(x[1],x[5]);
        });
        save(0xc9940,gp[esi]+12,0);
        save(0xc9945,gp[esi]+16,0);
        save(0xc994a,gp[esi]+24,2);
        save(0xc994f,gp[esi]+28,1);
        save(0xc9954,gp[esi]+20,0);
        return true;
    }

    void solve_quadratic() {
        at(0xc997f); x[1] = x[0];
        x[1] = _mm_sub_ss(x[1],scalar(0xc9982,gp[esp]+20));
        register_block(s,[&](auto visit) {
            visit(0xc9988); x[2] = x[5];
            visit(0xc998b); x[2] = ordered_mul_ss(x[2],x[6]);
            visit(0xc998f); x[7] = x[1];
            visit(0xc9992); x[7] = ordered_mul_ss(x[7],x[3]);
        });
        x[7] = ordered_mul_ss(x[7],scalar(0xc9996,0x46a120));
        at(0xc999e); x[4] = x[2];
        at(0xc99a1); x[4] = ordered_mul_ss(x[4],x[2]);
        at(0xc99a5); x[4] = _mm_sub_ss(x[4],x[7]);
        save(0xc99a9,gp[esp]+24,4);
        fp.push(extended(0xc99af,gp[esp]+24));
        at(0xc99b3); x[3] = x[0];
        at(0xc99b6); fp.st(0) = root(fp.st(0));
        at(0xc99b8); x[3] = _mm_sub_ss(x[3],x[2]);
        at(0xc99bc); x[1] = ordered_mul_ss(x[1],x[6]);
        spill_pop(0xc99c0,gp[esp]+24);
        x[4] = scalar(0xc99c4,gp[esp]+24);
        at(0xc99ca); x[3] = _mm_sub_ss(x[3],x[4]);
        at(0xc99ce); x[3] = _mm_div_ss(x[3],x[1]);
        compare(0xc99d2,3,0);
        at(0xc99d5); x[4] = _mm_sub_ss(x[4],x[2]);
        at(0xc99d9); x[4] = _mm_div_ss(x[4],x[1]);
        at(0xc99dd);
        if (!flags.cf) {
            compare(0xc99df,0,4);
            if (above(0xc99e2)) return;
            compare(0xc99e4,4,3);
            if (above(0xc99e7)) return;
        }
        compare(0xc99e9,0,4);
        at(0xc99ec); x[3] = x[0];
        if (above(0xc99ef)) return;
        at(0xc99f1); x[3] = x[4];
    }

    void duration() {
        test_direction(0xc995d);
        x[6] = scalar(0xc995f,0x46a11c);
        at(0xc9967);
        if (flags.zf) {
            solve_quadratic();
        } else {
            fp.push(extended(0xc9969,gp[esp]+8));
            fp.st(0) = mul(fp.st(0),extended(0xc996d,gp[esp]+24));
            at(0xc9971); fp.st(0) = root(fp.st(0));
            spill_pop(0xc9973,gp[esp]+24);
            x[3] = scalar(0xc9977,gp[esp]+24);
            at(0xc997d);
        }
        x[2] = scalar(0xc99f4,gp[esp]+16);
        compare(0xc99fa,2,0);
        if (above(0xc99fd)) {
            test_direction(0xc99ff);
            at(0xc9a01);
            if (flags.zf) {
                at(0xc9a0f); x[1] = x[5];
                at(0xc9a12); x[1] = ordered_add_ss(x[1],x[2]);
                x[1] = ordered_mul_ss(x[1],scalar(0xc9a16,gp[esp]+8));
            } else {
                x[1] = scalar(0xc9a03,gp[esp]+8);
                at(0xc9a09); x[1] = ordered_mul_ss(x[1],x[2]);
                at(0xc9a0d);
            }
            compare(0xc9a1c,0,1);
            if (above(0xc9a1f)) {
                at(0xc9a21); x[1] = x[0];
            }
            compare(0xc9a24,3,1);
            at(0xc9a27); x[2] = x[1];
            if (above(0xc9a2a)) return;
        }
        at(0xc9a2c); x[2] = x[3];
    }

    void phases() {
        test_direction(0xc9a2f);
        x[4] = scalar(0xc9a31,gp[esp]+20);
        at(0xc9a37); x[1] = x[0];
        at(0xc9a3a); x[1] = _mm_sub_ss(x[1],x[4]);
        save(0xc9a3e,gp[esi]+24,4);
        at(0xc9a43); x[4] = x[2];
        x[4] = ordered_add_ss(x[4],scalar(0xc9a46,gp[esp]+12));
        save(0xc9a4c,gp[esi]+12,1);
        at(0xc9a51);
        if (flags.zf) {
            save(0xc9a5f,gp[esi]+16,2);
            save(0xc9a64,gp[esi]+28,4);
        } else {
            save(0xc9a53,gp[esi]+16,4);
            save(0xc9a58,gp[esi]+28,2);
            at(0xc9a5d);
        }
        compare(0xc9a69,3,2);
        if (above(0xc9a6c)) {
            x[1] = ordered_mul_ss(x[1],scalar(0xc9a6e,gp[esi]+16));
            register_block(s,[&](auto visit) {
                visit(0xc9a73); x[3] = _mm_sub_ss(x[3],x[2]);
                visit(0xc9a77); x[0] = x[3];
                visit(0xc9a7a); x[2] = x[0];
                visit(0xc9a7d); x[1] = ordered_add_ss(x[1],x[5]);
                visit(0xc9a81); x[0] = ordered_mul_ss(x[0],x[1]);
                visit(0xc9a85); x[0] = ordered_mul_ss(x[0],x[6]);
                visit(0xc9a89); x[3] = ordered_mul_ss(x[3],x[2]);
            });
            x[3] = ordered_mul_ss(x[3],scalar(0xc9a8d,gp[esp]+20));
            at(0xc9a93); x[0] = _mm_sub_ss(x[0],x[3]);
            at(0xc9a97); x[0] = _mm_div_ss(x[0],x[1]);
        }
        save(0xc9a9b,gp[esi]+20,0);
    }
    void plan() {
        if (!initialize()) return leave(0xc984a,0xc984b);
        if (reverse_motion()) {
            reflect();
            return leave(0xc9904,0xc9905);
        }
        if (brake_only()) return leave(0xc9959,0xc995a);
        duration();
        phases();
        leave(0xc9aa0,0xc9aa1);
    }

    bool choose_shorter() {
        flags.minus(read(0xc9ab1,gp[eax],1),0,1);
        at(0xc9ab4);
        if (!flags.zf) return false;
        flags.minus(read(0xc9aba,gp[ecx],1),0,1);
        at(0xc9abd);
        if (!flags.zf) return false;
        x[0] = scalar(0xc9ac3,gp[eax]+28);
        x[1] = scalar(0xc9ac8,gp[ecx]+28);
        x[2] = scalar(0xc9acd,gp[eax]+16);
        at(0xc9ad2); x[3] = _mm_setzero_ps();
        compare(0xc9ad5,2,3);
        x[0] = ordered_add_ss(x[0],scalar(0xc9ad8,gp[eax]+20));
        x[1] = ordered_add_ss(x[1],scalar(0xc9add,gp[ecx]+20));
        x[0] = ordered_add_ss(x[0],scalar(0xc9ae2,gp[eax]+16));
        x[1] = ordered_add_ss(x[1],scalar(0xc9ae7,gp[ecx]+16));
        if (above(0xc9aec)) {
            compare(0xc9aee,1,0);
            if (above(0xc9af1)) {
                at(0xc9af3); x[1] = _mm_sub_ss(x[1],x[0]);
                save(0xc9af7,gp[esp],1);
                at(0xc9afc);
                return true;
            }
        }
        x[2] = scalar(0xc9afe,gp[ecx]+16);
        compare(0xc9b03,2,3);
        if (!above(0xc9b06)) return false;
        compare(0xc9b0c,0,1);
        if (!above(0xc9b0f)) return false;
        at(0xc9b15); x[0] = _mm_sub_ss(x[0],x[1]);
        at(0xc9b19); gp[eax] = gp[ecx];
        save(0xc9b1b,gp[esp],0);
        return true;
    }
    // Solve for the adjustment in extended precision. The original
    // comparisons select the shorter ramp even for equality or unordered.
    void adjustment() {
        fp.push(extended(0xc9b28,gp[esp]));
        x[0] = scalar(0xc9b2b,gp[eax]+16);
        flags.scalar_compare(x[0],scalar(0xc9b30,gp[eax]+28),false);
        fp.st(0) = add(fp.st(0),extended(0xc9b34,gp[eax]+20));
        fp.st(0) = mul(fp.st(0),extended(0xc9b37,gp[esp]+8));
        at(0xc9b3b); fp.push(fp.st(0));
        at(0xc9b3d); fp.st(0) = mul(fp.st(0),fp.st(1));
        fp.push(extended(0xc9b3f,gp[eax]+16));
        fp.st(0) = mul(fp.st(0),extended(0xc9b42,gp[eax]+12));
        fp.st(0) = add(fp.st(0),extended(0xc9b45,gp[eax]+8));
        at(0xc9b48); fp.st(0) = std::fabs(fp.st(0));
        at(0xc9b4a); std::swap(fp.st(0),fp.st(1));
        at(0xc9b4c); std::swap(fp.st(0),fp.st(1));
        fp.st(0) = mul(fp.st(0),extended(0xc9b4e,gp[esp]));
        at(0xc9b51); fp.st(0) = -fp.st(0);
        fp.st(0) = mul(fp.st(0),extended(0xc9b53,gp[esp]+8));
        fp.st(0) = mul(fp.st(0),extended(0xc9b57,0x46a120));
        at(0xc9b5d); fp.st(1) = sub(fp.st(1),fp.st(0)); fp.pop();
        at(0xc9b5f); fp.st(0) = root(fp.st(0));
        at(0xc9b61); fp.st(0) = sub(fp.st(0),fp.st(1));
        fp.push(extended(0xc9b63,gp[esp]+8));
        at(0xc9b67); fp.st(0) = add(fp.st(0),fp.st(0));
        at(0xc9b69); fp.st(1) = divide(fp.st(1),fp.st(0)); fp.pop();
        spill_pop(0xc9b6b,gp[esp]+8);
        at(0xc9b6f); fp.pop();
        if (above(0xc9b71)) {
            x[0] = scalar(0xc9b73,gp[eax]+28);
            at(0xc9b78);
        } else {
            x[0] = scalar(0xc9b7a,gp[eax]+16);
        }
        x[1] = scalar(0xc9b7f,gp[esp]+8);
        compare(0xc9b85,1,0);
        if (above(0xc9b88)) {
            x[0] = scalar(0xc9b8a,gp[eax]+16);
            flags.scalar_compare(x[0],scalar(0xc9b8f,gp[eax]+28),false);
            if (above(0xc9b93)) {
                x[1] = scalar(0xc9b95,gp[eax]+28);
                at(0xc9b9a);
            } else {
                x[1] = scalar(0xc9b9c,gp[eax]+16);
            }
        }
    }
    bool retime() {
        at(0xc9b20); flags.logic(gp[eax],4);
        at(0xc9b22);
        if (flags.zf) return false;
        adjustment();
        compare(0xc9ba1,1,3);
        if (!above(0xc9ba4)) return false;
        x[2] = scalar(0xc9ba6,gp[eax]+16);
        at(0xc9bab); x[2] = _mm_sub_ss(x[2],x[1]);
        at(0xc9baf); x[0] = x[2];
        x[0] = ordered_mul_ss(x[0],scalar(0xc9bb2,gp[eax]+12));
        x[0] = ordered_add_ss(x[0],scalar(0xc9bb7,gp[eax]+8));
        save(0xc9bbc,gp[esp]+8,0);
        fp.push(extended(0xc9bc2,gp[esp]+8));
        at(0xc9bc6); fp.st(0) = std::fabs(fp.st(0));
        fp.push(extended(0xc9bc8,0x46a0ec));
        at(0xc9bce); s.compare_and_pop(fp.st(1));
        at(0xc9bd0); fp.pop();
        if (above(0xc9bd2)) {
            store(0xc9bd4,gp[eax],1,1);
            save(0xc9bd7,gp[eax]+16,3);
            save(0xc9bdc,gp[eax]+28,3);
            save(0xc9be1,gp[eax]+20,3);
            return true;
        }
        save(0xc9bea,gp[eax]+16,2);
        x[2] = scalar(0xc9bef,gp[eax]+28);
        at(0xc9bf4); x[2] = _mm_sub_ss(x[2],x[1]);
        save(0xc9bf8,gp[eax]+28,2);
        x[2] = scalar(0xc9bfd,gp[eax]+12);
        at(0xc9c02); x[2] = ordered_mul_ss(x[2],x[1]);
        at(0xc9c06); x[3] = x[0];
        x[3] = ordered_mul_ss(x[3],scalar(0xc9c09,0x46a11c));
        at(0xc9c11); x[2] = ordered_add_ss(x[2],x[3]);
        at(0xc9c15); x[2] = ordered_mul_ss(x[2],x[1]);
        at(0xc9c19); x[2] = _mm_div_ss(x[2],x[0]);
        save(0xc9c1d,gp[eax]+20,2);
        return false;
    }
    void synchronize() {
        push(0xc9ab0,gp[ecx]);
        if (choose_shorter() && retime()) {
            pop(0xc9be6,ecx);
            return finish(0xc9be7,4);
        }
        pop(0xc9c22,ecx);
        finish(0xc9c23,4);
    }
};

// C9D20 advances a direction and angular velocity in an optional pose
// basis. The trigonometric backends come from this TU1.5 provider. The
// output direction may alias an input, so each store keeps its source PC.
template<class State, auto Atan, auto Cosine, auto Sine>
struct Direction : Motion<State> {
    using Base = Motion<State>;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::x;
    using Base::fp;
    using Base::at;
    using Base::read;
    using Base::store;
    using Base::push;
    using Base::pop;
    using Base::finish;
    using Base::scalar;
    using Base::extended;
    using Base::spill_pop;
    using Base::save;
    using Base::compare;
    using Base::above;

    void byte_test(Word site, unsigned reg) {
        at(site); flags.logic(gp[reg]&255u,1);
    }
    void write(Word site, Word address, Word value) {
        store(site,address,4,value);
    }
    void argument(Word site, Word displacement, Word value) {
        write(site,gp[esp]+displacement,value);
    }
    __m128 local(Word site, Word displacement) {
        return scalar(site,gp[esp]+displacement);
    }
    void publish(Word site, Word displacement, unsigned reg) {
        save(site,gp[esp]+displacement,reg);
    }
    void load(Word site, Word displacement) {
        fp.push(extended(site,gp[esp]+displacement));
    }
    void spill_local(Word site, Word displacement) {
        spill_pop(site,gp[esp]+displacement);
    }
    void multiply(Word site, Word displacement) {
        fp.st(0) = mul(fp.st(0),extended(site,gp[esp]+displacement));
    }
    void sum(Word site) {
        at(site); fp.st(1) = add(fp.st(1),fp.st(0)); fp.pop();
    }
    void exchange(Word site, unsigned index = 1) {
        at(site); std::swap(fp.st(0),fp.st(index));
    }
    void atan2(Word site) {
        at(site); fp.st(1) = Atan(fp.st(1),fp.st(0)); fp.pop();
    }
    template<auto Function> void trig(Word site) {
        at(site);
        std::uint16_t status;
        fp.st(0) = Function(fp.st(0),status);
        fp.status = (fp.status & ~0x600u) | (status & 0x600u);
    }
    void copy_inputs() {
        at(0xc9e40); gp[ecx] = gp[edi];
        gp[edx] = read(0xc9e42,gp[ecx]);
        argument(0xc9e44,12,gp[edx]);
        gp[edx] = read(0xc9e48,gp[ecx]+4);
        gp[ecx] = read(0xc9e4b,gp[ecx]+8);
        argument(0xc9e4e,16,gp[edx]);
        argument(0xc9e52,20,gp[ecx]);
        at(0xc9e56); gp[edx] = gp[eax];
        gp[ecx] = read(0xc9e58,gp[edx]);
        argument(0xc9e5a,52,gp[ecx]);
        gp[ecx] = read(0xc9e5e,gp[edx]+4);
        gp[edx] = read(0xc9e61,gp[edx]+8);
        argument(0xc9e64,56,gp[ecx]);
        argument(0xc9e68,60,gp[edx]);
    }

    // The first row and the last row accumulate X,Z,Y. The middle
    // row accumulates Y,X,Z for the current vector and X,Z,Y for the goal.
    void project_inputs() {
        const auto basis = [&](Word pc, unsigned offset) { return scalar(pc,gp[esi]+offset); };
        x[0] = scalar(0xc9d2e,gp[edi]);
        x[2] = scalar(0xc9d32,gp[edi]+8);
        x[1] = scalar(0xc9d37,gp[edi]+4);
        x[3] = basis(0xc9d3c,4);
        x[4] = basis(0xc9d41,12);
        at(0xc9d46); x[3] = ordered_mul_ss(x[3],x[0]);
        at(0xc9d4a); x[4] = ordered_mul_ss(x[4],x[2]);
        at(0xc9d4e); x[3] = ordered_add_ss(x[3],x[4]);
        x[4] = basis(0xc9d52,8);
        at(0xc9d57); x[4] = ordered_mul_ss(x[4],x[1]);
        at(0xc9d5b); x[3] = ordered_add_ss(x[3],x[4]);
        publish(0xc9d5f,12,3);
        x[3] = basis(0xc9d65,20);
        at(0xc9d6a); x[3] = ordered_mul_ss(x[3],x[1]);
        at(0xc9d6e); x[4] = x[0];
        x[4] = ordered_mul_ss(x[4],basis(0xc9d71,16));
        at(0xc9d76); x[3] = ordered_add_ss(x[3],x[4]);
        x[4] = basis(0xc9d7a,24);
        at(0xc9d7f); x[4] = ordered_mul_ss(x[4],x[2]);
        at(0xc9d83); x[3] = ordered_add_ss(x[3],x[4]);
        x[4] = basis(0xc9d87,12);
        publish(0xc9d8c,16,3);
        x[3] = basis(0xc9d92,28);
        at(0xc9d97); x[3] = ordered_mul_ss(x[3],x[0]);
        x[0] = basis(0xc9d9b,36);
        at(0xc9da0); x[0] = ordered_mul_ss(x[0],x[2]);
        x[2] = scalar(0xc9da4,gp[eax]+8);
        at(0xc9da9); x[3] = ordered_add_ss(x[3],x[0]);
        x[0] = basis(0xc9dad,32);
        at(0xc9db2); x[0] = ordered_mul_ss(x[0],x[1]);
        x[1] = scalar(0xc9db6,gp[eax]+4);
        at(0xc9dbb); x[3] = ordered_add_ss(x[3],x[0]);
        x[0] = scalar(0xc9dbf,gp[eax]);
        publish(0xc9dc3,20,3);
        x[3] = basis(0xc9dc9,4);
        at(0xc9dce); x[3] = ordered_mul_ss(x[3],x[0]);
        at(0xc9dd2); x[4] = ordered_mul_ss(x[4],x[2]);
        at(0xc9dd6); x[3] = ordered_add_ss(x[3],x[4]);
        x[4] = basis(0xc9dda,8);
        at(0xc9ddf); x[4] = ordered_mul_ss(x[4],x[1]);
        at(0xc9de3); x[3] = ordered_add_ss(x[3],x[4]);
        x[4] = basis(0xc9de7,24);
        publish(0xc9dec,52,3);
        at(0xc9df2); x[3] = x[0];
        x[3] = ordered_mul_ss(x[3],basis(0xc9df5,16));
        at(0xc9dfa); x[4] = ordered_mul_ss(x[4],x[2]);
        at(0xc9dfe); x[3] = ordered_add_ss(x[3],x[4]);
        x[4] = basis(0xc9e02,20);
        at(0xc9e07); x[4] = ordered_mul_ss(x[4],x[1]);
        at(0xc9e0b); x[3] = ordered_add_ss(x[3],x[4]);
        publish(0xc9e0f,56,3);
        x[3] = basis(0xc9e15,28);
        at(0xc9e1a); x[3] = ordered_mul_ss(x[3],x[0]);
        x[0] = basis(0xc9e1e,36);
        at(0xc9e23); x[0] = ordered_mul_ss(x[0],x[2]);
        at(0xc9e27); x[3] = ordered_add_ss(x[3],x[0]);
        x[0] = basis(0xc9e2b,32);
        at(0xc9e30); x[0] = ordered_mul_ss(x[0],x[1]);
        at(0xc9e34); x[3] = ordered_add_ss(x[3],x[0]);
        publish(0xc9e38,60,3);
        at(0xc9e3e);
    }

    // Convert both directions to yaw and pitch. X87 holds Z and the
    // horizontal length until atan2, then the caller consumes scalar spills.
    void input_angles() {
        gp[ecx] = read(0xc9e6c,gp[esp]+0x8c);
        x[0] = scalar(0xc9e73,gp[ecx]+4);
        x[0] = _mm_sub_ss(x[0],scalar(0xc9e78,gp[ecx]));
        x[1] = scalar(0xc9e7c,0x44923c);
        at(0xc9e84); x[0] = _mm_sub_ss(x[0],x[1]);
        flags.scalar_compare(x[0],scalar(0xc9e88,0x46a30c),false);
        push(0xc9e8f,gp[ebx]);
        if (above(0xc9e90)) {
            at(0xc9e92); s.set(ebx,1,1,0);
            store(0xc9e94,gp[esp]+7,1,gp[ebx]&255u);
            at(0xc9e98);
        } else {
            store(0xc9e9a,gp[esp]+7,1,0);
            s.set(ebx,read(0xc9e9f,gp[esp]+7,1),1,0);
        }
        byte_test(0xc9ea3,ebx);
        load(0xc9ea5,20);
        load(0xc9ea9,16);
        x[2] = scalar(0xc9ead,gp[ecx]);
        atan2(0xc9eb1);
        at(0xc9eb3); s.set(edx,1,1,0);
        spill_local(0xc9eb5,36);
        load(0xc9eb9,24);
        load(0xc9ebd,20);
        multiply(0xc9ec1,20);
        load(0xc9ec5,16);
        multiply(0xc9ec9,16);
        sum(0xc9ecd);
        at(0xc9ecf); fp.st(0) = root(fp.st(0));
        exchange(0xc9ed1);
        exchange(0xc9ed3);
        atan2(0xc9ed5);
        spill_local(0xc9ed7,40);
        load(0xc9edb,60);
        load(0xc9edf,56);
        atan2(0xc9ee3);
        spill_local(0xc9ee5,28);
        load(0xc9ee9,64);
        x[0] = local(0xc9eed,28);
        load(0xc9ef3,60);
        multiply(0xc9ef7,60);
        load(0xc9efb,56);
        multiply(0xc9eff,56);
        sum(0xc9f03);
        at(0xc9f05); fp.st(0) = root(fp.st(0));
        exchange(0xc9f07);
        exchange(0xc9f09);
        atan2(0xc9f0b);
        spill_local(0xc9f0d,32);
    }

    void goal_yaw() {
        at(0xc9f11);
        if (!flags.zf) {
            compare(0xc9f13,2,0);
            if (above(0xc9f16)) {
                at(0xc9f18); x[0] = ordered_add_ss(x[0],x[1]);
                at(0xc9f1c);
            } else {
                flags.scalar_compare(x[0],scalar(0xc9f1e,gp[ecx]+4),false);
                if (!above(0xc9f22)) return;
                at(0xc9f24); x[0] = _mm_sub_ss(x[0],x[1]);
                at(0xc9f28);
            }
        } else {
            compare(0xc9f2a,2,0);
            if (above(0xc9f2d)) {
                x[0] = scalar(0xc9f2f,gp[ecx]);
                at(0xc9f33);
            } else {
                flags.scalar_compare(x[0],scalar(0xc9f35,gp[ecx]+4),false);
                if (!above(0xc9f39)) return;
                x[0] = scalar(0xc9f3b,gp[ecx]+4);
            }
            at(0xc9f40); s.set(edx,flags.logic(0,1),1,0);
        }
        publish(0xc9f42,28,0);
    }

    bool goal_pitch() {
        x[2] = scalar(0xc9f48,gp[ecx]+8);
        x[0] = local(0xc9f4d,32);
        compare(0xc9f53,2,0);
        if (above(0xc9f56)) {
            at(0xc9f5c); x[0] = x[2];
        } else {
            flags.scalar_compare(x[0],scalar(0xca261,gp[ecx]+12),false);
            if (!above(0xca265)) {
                byte_test(0xca271,edx);
                at(0xca273);
                if (flags.zf) return true;
                // Unchanged goal. Keep the three original words, including
                // signed zero and any non-unit length.
                gp[ecx] = read(0xca279,gp[eax]);
                gp[edx] = read(0xca27b,gp[eax]+4);
                gp[eax] = read(0xca27e,gp[eax]+8);
                argument(0xca281,56,gp[ecx]);
                argument(0xca285,60,gp[edx]);
                argument(0xca289,64,gp[eax]);
                at(0xca28d);
                return false;
            }
            x[0] = scalar(0xca267,gp[ecx]+12);
            at(0xca26c);
        }
        publish(0xc9f5f,32,0);
        return true;
    }
    template<class Normalize> void rebuild_goal(Normalize normalize) {
        at(0xc9f65); flags.logic(gp[esi],4);
        load(0xc9f67,32);
        trig<Cosine>(0xc9f6b);
        load(0xc9f6d,28);
        trig<Cosine>(0xc9f71);
        at(0xc9f73); fp.st(0) = mul(fp.st(0),fp.st(1));
        spill_local(0xc9f75,56);
        load(0xc9f79,28);
        trig<Sine>(0xc9f7d);
        at(0xc9f7f); fp.st(0) = mul(fp.st(0),fp.st(1));
        spill_local(0xc9f81,60);
        at(0xc9f85); fp.pop();
        load(0xc9f87,32);
        trig<Sine>(0xc9f8b);
        spill_local(0xc9f8d,64);
        at(0xc9f91);
        if (flags.zf) return;
        x[1] = local(0xc9f97,60);
        x[2] = local(0xc9f9d,64);
        x[0] = local(0xc9fa3,56);
        x[3] = scalar(0xc9fa9,gp[esi]+28);
        x[4] = scalar(0xc9fae,gp[esi]+16);
        at(0xc9fb3); x[3] = ordered_mul_ss(x[3],x[2]);
        at(0xc9fb7); x[4] = ordered_mul_ss(x[4],x[1]);
        at(0xc9fbb); x[3] = ordered_add_ss(x[3],x[4]);
        x[4] = scalar(0xc9fbf,gp[esi]+4);
        at(0xc9fc4); x[4] = ordered_mul_ss(x[4],x[0]);
        at(0xc9fc8); x[3] = ordered_add_ss(x[3],x[4]);
        x[4] = scalar(0xc9fcc,gp[esi]+20);
        publish(0xc9fd1,56,3);
        x[3] = scalar(0xc9fd7,gp[esi]+32);
        at(0xc9fdc); x[3] = ordered_mul_ss(x[3],x[2]);
        at(0xc9fe0); x[4] = ordered_mul_ss(x[4],x[1]);
        at(0xc9fe4); x[3] = ordered_add_ss(x[3],x[4]);
        x[4] = scalar(0xc9fe8,gp[esi]+8);
        at(0xc9fed); x[4] = ordered_mul_ss(x[4],x[0]);
        at(0xc9ff1); x[3] = ordered_add_ss(x[3],x[4]);
        publish(0xc9ff5,60,3);
        x[3] = scalar(0xc9ffb,gp[esi]+36);
        at(0xca000); x[3] = ordered_mul_ss(x[3],x[2]);
        x[2] = scalar(0xca004,gp[esi]+24);
        at(0xca009); x[2] = ordered_mul_ss(x[2],x[1]);
        x[1] = scalar(0xca00d,gp[esi]+12);
        at(0xca012); x[3] = ordered_add_ss(x[3],x[2]);
        at(0xca016); x[1] = ordered_mul_ss(x[1],x[0]);
        at(0xca01a); x[3] = ordered_add_ss(x[3],x[1]);
        at(0xca01e); gp[eax] = gp[esp]+56;
        publish(0xca022,64,3);
        push(0xca028,0xca02d);
        normalize(s);
        x[1] = scalar(0xca02d,0x44923c);
    }

    bool angular_axis() {
        gp[ecx] = read(0xca035,gp[esp]+0x8c);
        gp[edx] = read(0xca03c,gp[ecx]);
        gp[eax] = read(0xca03e,gp[ecx]+4);
        gp[ecx] = read(0xca041,gp[ecx]+8);
        argument(0xca044,44,gp[edx]);
        load(0xca048,44);
        multiply(0xca04c,44);
        argument(0xca050,52,gp[ecx]);
        load(0xca054,52);
        argument(0xca058,48,gp[eax]);
        multiply(0xca05c,52);
        x[3] = local(0xca060,40);
        x[4] = local(0xca066,36);
        at(0xca06c); x[7] = _mm_setzero_ps();
        sum(0xca06f);
        load(0xca071,48);
        multiply(0xca075,48);
        sum(0xca079);
        at(0xca07b); fp.st(0) = root(fp.st(0));
        at(0xca07d); w(s.memory,s.observe,0xca07d,gp[esp]+8,4,u(spill(fp.st(0))));
        at(0xca081); fp.st(0) = std::fabs(fp.st(0));
        fp.push(extended(0xca083,0x46a0ec));
        at(0xca089); s.compare_and_pop(fp.st(1));
        at(0xca08b); fp.pop();
        if (above(0xca08d)) return false;
        x[5] = local(0xca093,8);
        x[2] = scalar(0xca099,0x46a0d0);
        x[0] = local(0xca0a1,48);
        x[1] = local(0xca0a7,52);
        register_block(s,[&](auto visit) {
            visit(0xca0ad); flags.scalar_compare(x[5],x[7],true);
            visit(0xca0b0); x[2] = _mm_div_ss(x[2],x[5]);
            visit(0xca0b4); s.set(eax,flags.bits() | 2u,1,8);
            visit(0xca0b5); flags.logic((gp[eax] >> 8) & 0x44u,1);
            visit(0xca0b8); x[6] = x[2];
        });
        x[6] = ordered_mul_ss(x[6],local(0xca0bb,44));
        at(0xca0c1); x[0] = ordered_mul_ss(x[0],x[2]);
        at(0xca0c5); x[1] = ordered_mul_ss(x[1],x[2]);
        at(0xca0c9);
        if (flags.pf) return true;
        x[1] = scalar(0xca292,0x44923c);
        return false;
    }

    // Rotate the current direction about the angular velocity axis for
    // one step. Cosine and sine use the same extended-precision argument.
    void predict() {
        load(0xca0cf,8);
        gp[edx] = read(0xca0d3,gp[esp]+16);
        multiply(0xca0d7,0x88);
        gp[ecx] = read(0xca0de,gp[esp]+24);
        gp[eax] = read(0xca0e2,gp[esp]+20);
        argument(0xca0e6,52,gp[ecx]);
        at(0xca0ea); fp.push(fp.st(0));
        x[4] = local(0xca0ec,52);
        trig<Sine>(0xca0f2);
        argument(0xca0f4,44,gp[edx]);
        x[3] = local(0xca0f8,44);
        register_block(s,[&](auto visit) {
            visit(0xca0fe); x[2] = x[3];
            visit(0xca101); x[2] = ordered_mul_ss(x[2],x[6]);
            visit(0xca105); x[5] = x[4];
            visit(0xca108); x[5] = ordered_mul_ss(x[5],x[1]);
            visit(0xca10c); x[2] = ordered_add_ss(x[2],x[5]);
        });
        argument(0xca110,48,gp[eax]);
        x[7] = local(0xca114,48);
        at(0xca11a); x[5] = x[7];
        at(0xca11d); x[5] = ordered_mul_ss(x[5],x[0]);
        at(0xca121); x[2] = ordered_add_ss(x[2],x[5]);
        x[5] = scalar(0xca125,0x46a0d0);
        at(0xca12d); x[7] = ordered_mul_ss(x[7],x[6]);
        at(0xca131); x[4] = ordered_mul_ss(x[4],x[6]);
        spill_local(0xca135,16);
        trig<Cosine>(0xca139);
        spill_local(0xca13b,8);
        x[5] = _mm_sub_ss(x[5],local(0xca13f,8));
        register_block(s,[&](auto visit) {
            visit(0xca145); x[2] = ordered_mul_ss(x[2],x[5]);
            visit(0xca149); x[5] = x[1];
            visit(0xca14c); x[5] = ordered_mul_ss(x[5],x[3]);
            visit(0xca150); x[4] = _mm_sub_ss(x[4],x[5]);
            visit(0xca154); x[5] = x[0];
            visit(0xca157); x[5] = ordered_mul_ss(x[5],x[3]);
        });
        x[3] = ordered_mul_ss(x[3],local(0xca15b,8));
        at(0xca161); x[5] = _mm_sub_ss(x[5],x[7]);
        at(0xca165); x[7] = x[2];
        at(0xca168); x[7] = ordered_mul_ss(x[7],x[6]);
        x[6] = local(0xca16c,52);
        at(0xca172); x[3] = ordered_add_ss(x[3],x[7]);
        x[7] = local(0xca176,48);
        at(0xca17c); x[6] = ordered_mul_ss(x[6],x[0]);
        at(0xca180); x[7] = ordered_mul_ss(x[7],x[1]);
        at(0xca184); x[7] = _mm_sub_ss(x[7],x[6]);
        x[6] = local(0xca188,16);
        at(0xca18e); x[7] = ordered_mul_ss(x[7],x[6]);
        at(0xca192); x[3] = _mm_sub_ss(x[3],x[7]);
        x[7] = local(0xca196,8);
        publish(0xca19c,44,3);
        x[3] = local(0xca1a2,48);
        register_block(s,[&](auto visit) {
            visit(0xca1a8); x[0] = ordered_mul_ss(x[0],x[2]);
            visit(0xca1ac); x[3] = ordered_mul_ss(x[3],x[7]);
            visit(0xca1b0); x[0] = ordered_add_ss(x[0],x[3]);
            visit(0xca1b4); x[4] = ordered_mul_ss(x[4],x[6]);
            visit(0xca1b8); x[0] = _mm_sub_ss(x[0],x[4]);
        });
        publish(0xca1bc,48,0);
        load(0xca1c2,48);
        load(0xca1c6,44);
        x[0] = local(0xca1ca,52);
        atan2(0xca1d0);
        register_block(s,[&](auto visit) {
            visit(0xca1d2); x[1] = ordered_mul_ss(x[1],x[2]);
            visit(0xca1d6); x[0] = ordered_mul_ss(x[0],x[7]);
            visit(0xca1da); x[1] = ordered_add_ss(x[1],x[0]);
            visit(0xca1de); x[5] = ordered_mul_ss(x[5],x[6]);
            visit(0xca1e2); x[1] = _mm_sub_ss(x[1],x[5]);
        });
        publish(0xca1e6,52,1);
        spill_local(0xca1ec,8);
    }

    void angular_rates() {
        if (!angular_axis()) {
            publish(0xca29a,16,7);
            publish(0xca2a0,20,7);
            return;
        }
        predict();
        load(0xca1f0,52);
        load(0xca1f4,44);
        multiply(0xca1f8,44);
        load(0xca1fc,48);
        multiply(0xca200,48);
        sum(0xca204);
        at(0xca206); fp.st(0) = root(fp.st(0));
        exchange(0xca208);
        x[0] = scalar(0xca20a,0x46a0d0);
        exchange(0xca212);
        x[0] = _mm_div_ss(x[0],local(0xca214,0x88));
        atan2(0xca21d);
        x[1] = local(0xca21f,8);
        x[4] = local(0xca225,36);
        x[3] = local(0xca22b,40);
        at(0xca231); x[1] = _mm_sub_ss(x[1],x[4]);
        at(0xca235); x[1] = ordered_mul_ss(x[1],x[0]);
        publish(0xca239,16,1);
        spill_local(0xca23f,12);
        x[1] = local(0xca243,12);
        at(0xca249); x[1] = _mm_sub_ss(x[1],x[3]);
        at(0xca24d); x[1] = ordered_mul_ss(x[1],x[0]);
        publish(0xca251,20,1);
        x[1] = scalar(0xca257,0x44923c);
        at(0xca25f);
    }

    void differences() {
        byte_test(0xca2a6,ebx);
        x[4] = _mm_sub_ss(x[4],local(0xca2a8,28));
        x[3] = _mm_sub_ss(x[3],local(0xca2ae,32));
        publish(0xca2b4,8,4);
        publish(0xca2ba,12,3);
        at(0xca2c0);
        if (flags.zf) return;
        flags.scalar_compare(x[4],scalar(0xca2c2,0x46a2ec),false);
        if (above(0xca2c9)) {
            at(0xca2cb); x[4] = _mm_sub_ss(x[4],x[1]);
            at(0xca2cf);
        } else {
            x[0] = scalar(0xca2d1,0x46a488);
            compare(0xca2d9,0,4);
            if (!above(0xca2dc)) return;
            at(0xca2de); x[4] = ordered_add_ss(x[4],x[1]);
        }
        publish(0xca2e2,8,4);
    }

    template<class Sample> bool advance(Sample sample) {
        gp[eax] = read(0xca2e8,gp[esp]+16);
        gp[ecx] = read(0xca2ec,gp[esp]+8);
        push(0xca2f0,gp[ebp]);
        gp[ebp] = read(0xca2f1,gp[esp]+0x98);
        at(0xca2f8); gp[edx] = gp[esp]+72;
        push(0xca2fc,gp[edx]);
        gp[edx] = read(0xca2fd,gp[esp]+0xa0);
        push(0xca304,gp[edx]);
        push(0xca305,gp[ebp]);
        push(0xca306,gp[eax]);
        push(0xca307,gp[ecx]);
        push(0xca308,0xca30d);
        this->plan();
        gp[ecx] = read(0xca30d,gp[esp]+24);
        at(0xca311); gp[eax] = gp[esp]+104;
        push(0xca315,gp[eax]);
        gp[eax] = read(0xca316,gp[esp]+20);
        push(0xca31a,gp[edx]);
        push(0xca31b,gp[ebp]);
        push(0xca31c,gp[ecx]);
        push(0xca31d,gp[eax]);
        push(0xca31e,0xca323);
        this->plan();
        push(0xca323,gp[edx]);
        at(0xca324); gp[ecx] = gp[esp]+108;
        at(0xca328); gp[eax] = gp[esp]+76;
        push(0xca32c,0xca331);
        this->synchronize();
        x[4] = local(0xca331,20);
        x[5] = local(0xca337,12);
        x[3] = local(0xca33d,0x8c);
        at(0xca346); gp[ecx] = gp[esp]+12;
        push(0xca34a,gp[ecx]);
        at(0xca34b); gp[edx] = gp[esp]+44;
        at(0xca34f); gp[ecx] = gp[esp]+76;
        push(0xca353,0xca358);
        sample(s);
        x[4] = local(0xca358,24);
        x[5] = local(0xca35e,16);
        x[3] = local(0xca364,0x8c);
        at(0xca36d); gp[edx] = gp[esp]+16;
        push(0xca371,gp[edx]);
        at(0xca372); gp[edx] = gp[esp]+48;
        at(0xca376); gp[ecx] = gp[esp]+108;
        at(0xca37a); s.set(ebx,gp[eax]&255u,1,0);
        push(0xca37c,0xca381);
        sample(s);
        byte_test(0xca381,ebx);
        pop(0xca383,ebp);
        at(0xca384);
        if (flags.zf) return false;
        byte_test(0xca386,eax);
        at(0xca388);
        return !flags.zf;
    }

    void complete() {
        gp[eax] = read(0xca38a,gp[esp]+56);
        gp[ecx] = read(0xca38e,gp[esp]+60);
        gp[edx] = read(0xca392,gp[esp]+64);
        write(0xca396,gp[edi],gp[eax]);
        gp[eax] = read(0xca398,gp[esp]+0x8c);
        write(0xca39f,gp[edi]+4,gp[ecx]);
        gp[ecx] = read(0xca3a2,0x474d04);
        write(0xca3a8,gp[edi]+8,gp[edx]);
        gp[edx] = read(0xca3ab,gp[ecx]);
        write(0xca3ad,gp[eax],gp[edx]);
        gp[edx] = read(0xca3af,gp[ecx]+4);
        write(0xca3b2,gp[eax]+4,gp[edx]);
        gp[ecx] = read(0xca3b5,gp[ecx]+8);
        write(0xca3b8,gp[eax]+8,gp[ecx]);
    }
    void bound_yaw() {
        s.set(eax,read(0xca3c5,gp[esp]+7,1),1,0);
        x[0] = local(0xca3c9,8);
        x[1] = local(0xca3cf,12);
        x[0] = ordered_add_ss(x[0],local(0xca3d5,28));
        x[1] = ordered_add_ss(x[1],local(0xca3db,32));
        byte_test(0xca3e1,eax);
        gp[eax] = read(0xca3e3,gp[esp]+0x90);
        x[2] = scalar(0xca3ea,gp[eax]);
        publish(0xca3ee,16,0);
        publish(0xca3f4,20,1);
        at(0xca3fa);
        if (flags.zf) {
            compare(0xca427,2,0);
            if (above(0xca42a)) {
                x[0] = scalar(0xca42c,gp[eax]);
                at(0xca430);
                publish(0xca444,16,0);
            } else {
                flags.scalar_compare(x[0],scalar(0xca432,gp[eax]+4),false);
                if (above(0xca436)) {
                    gp[edx] = read(0xca438,gp[esp]+0x90);
                    x[0] = scalar(0xca43f,gp[edx]+4);
                    publish(0xca444,16,0);
                }
            }
            gp[eax] = read(0xca44a,gp[esp]+0x90);
        } else {
            compare(0xca3fc,2,0);
            if (above(0xca3ff)) {
                x[0] = ordered_add_ss(x[0],scalar(0xca401,0x44923c));
                publish(0xca409,16,0);
                at(0xca40f);
            } else {
                flags.scalar_compare(x[0],scalar(0xca411,gp[eax]+4),false);
                if (above(0xca415)) {
                    x[0] = _mm_sub_ss(x[0],scalar(0xca417,0x44923c));
                    publish(0xca41f,16,0);
                    at(0xca425);
                }
            }
        }
    }
    void bound_pitch() {
        x[0] = scalar(0xca451,gp[eax]+8);
        compare(0xca456,0,1);
        if (above(0xca459)) {
            at(0xca45b);
        } else {
            flags.scalar_compare(x[1],scalar(0xca45d,gp[eax]+12),false);
            if (!above(0xca461)) return;
            x[0] = scalar(0xca463,gp[eax]+12);
        }
        publish(0xca468,20,0);
    }

    // Reconstruct the sample and the direction one time step later.
    // The dot and cross products below need the rounded components.
    void directions() {
        load(0xca46e,20);
        trig<Cosine>(0xca472);
        load(0xca474,16);
        trig<Cosine>(0xca478);
        at(0xca47a); fp.st(0) = mul(fp.st(0),fp.st(1));
        spill_local(0xca47c,56);
        x[3] = local(0xca480,56);
        load(0xca486,16);
        trig<Sine>(0xca48a);
        at(0xca48c); fp.st(0) = mul(fp.st(0),fp.st(1));
        spill_local(0xca48e,60);
        x[5] = local(0xca492,60);
        at(0xca498); fp.pop();
        load(0xca49a,20);
        trig<Sine>(0xca49e);
        spill_local(0xca4a0,64);
        load(0xca4a4,36);
        x[4] = local(0xca4a8,64);
        multiply(0xca4ae,0x88);
        fp.st(0) = add(fp.st(0),extended(0xca4b5,gp[esp]+16));
        load(0xca4b9,40);
        multiply(0xca4bd,0x88);
        fp.st(0) = add(fp.st(0),extended(0xca4c4,gp[esp]+20));
        at(0xca4c8); fp.push(fp.st(0));
        trig<Cosine>(0xca4ca);
        at(0xca4cc); fp.push(fp.st(2));
        trig<Cosine>(0xca4ce);
        at(0xca4d0); fp.st(0) = mul(fp.st(0),fp.st(1));
        spill_local(0xca4d2,44);
        x[6] = local(0xca4d6,44);
        exchange(0xca4dc,2);
        at(0xca4de); x[0] = x[6];
        trig<Sine>(0xca4e1);
        at(0xca4e3); x[0] = ordered_mul_ss(x[0],x[3]);
        at(0xca4e7); fp.st(0) = mul(fp.st(0),fp.st(2));
        spill_local(0xca4e9,48);
        at(0xca4ed); fp.st(1) = fp.st(0); fp.pop();
        trig<Sine>(0xca4ef);
        spill_local(0xca4f1,52);
    }
    void dot_product() {
        x[2] = local(0xca4f5,52);
        at(0xca4fb); x[1] = x[2];
        at(0xca4fe); x[1] = ordered_mul_ss(x[1],x[4]);
        at(0xca502); x[0] = ordered_add_ss(x[0],x[1]);
        x[1] = local(0xca506,48);
        at(0xca50c); x[7] = x[1];
        at(0xca50f); x[7] = ordered_mul_ss(x[7],x[5]);
        at(0xca513); x[0] = ordered_add_ss(x[0],x[7]);
        x[7] = scalar(0xca517,0x46a0dc);
        compare(0xca51f,7,0);
        publish(0xca522,8,0);
        if (!above(0xca528)) {
            x[7] = scalar(0xca52a,0x46a0d0);
            compare(0xca532,0,7);
            if (!above(0xca535)) return;
        }
        publish(0xca537,8,7);
    }

    template<class Normalize> void cross_product(Normalize normalize) {
        gp[ebx] = read(0xca53d,gp[esp]+0x8c);
        register_block(s,[&](auto visit) {
            visit(0xca544); x[7] = x[1];
            visit(0xca547); x[0] = x[2];
            visit(0xca54a); x[7] = ordered_mul_ss(x[7],x[4]);
            visit(0xca54e); x[0] = ordered_mul_ss(x[0],x[5]);
            visit(0xca552); x[4] = ordered_mul_ss(x[4],x[6]);
            visit(0xca556); x[2] = ordered_mul_ss(x[2],x[3]);
            visit(0xca55a); x[1] = ordered_mul_ss(x[1],x[3]);
            visit(0xca55e); x[5] = ordered_mul_ss(x[5],x[6]);
            visit(0xca562); x[0] = _mm_sub_ss(x[0],x[7]);
            visit(0xca566); x[4] = _mm_sub_ss(x[4],x[2]);
            visit(0xca56a); x[1] = _mm_sub_ss(x[1],x[5]);
            visit(0xca56e); gp[eax] = gp[ebx];
        });
        save(0xca570,gp[ebx],0);
        save(0xca574,gp[ebx]+4,4);
        save(0xca579,gp[ebx]+8,1);
        push(0xca57e,0xca583);
        normalize(s);
    }

    void scale_component(Word pc, Word product, Word put, Word offset) {
        x[1] = scalar(pc,gp[ebx]+offset);
        at(product); x[1] = ordered_mul_ss(x[1],x[0]);
        save(put,gp[ebx]+offset,1);
    }
    template<class Angle> void set_velocity(Angle angle) {
        // Recheck the dot product after the call. The second clamp
        // publishes the upper bound before replacing it with an in-range value.
        x[1] = scalar(0xca583,0x46a0dc);
        x[0] = local(0xca58b,8);
        compare(0xca591,1,0);
        if (above(0xca594)) {
            publish(0xca596,8,1);
            at(0xca59c);
        } else {
            x[1] = scalar(0xca59e,0x46a0d0);
            compare(0xca5a6,0,1);
            publish(0xca5a9,8,1);
            if (!above(0xca5af)) publish(0xca5b1,8,0);
        }
        load(0xca5b7,8);
        push(0xca5bb,0xca5c0);
        angle(s);
        fp.st(0) = divide(fp.st(0),extended(0xca5c0,gp[esp]+0x88));
        x[0] = local(0xca5c7,0x94);
        spill_local(0xca5d0,8);
        load(0xca5d4,0x94);
        load(0xca5db,8);
        at(0xca5df); s.compare_and_pop(fp.st(1));
        at(0xca5e1); fp.pop();
        if (!above(0xca5e3)) x[0] = local(0xca5e5,8);
        at(0xca5eb); flags.logic(gp[esi],4);
        scale_component(0xca5ed,0xca5f1,0xca5f5,0);
        scale_component(0xca5f9,0xca5fe,0xca602,4);
        scale_component(0xca607,0xca60c,0xca610,8);
    }
    template<class Normalize> void to_world(Normalize normalize) {
        x[3] = scalar(0xca61b,gp[esi]+28);
        x[1] = local(0xca620,64);
        x[0] = scalar(0xca626,gp[esi]+16);
        x[2] = local(0xca62b,60);
        x[4] = scalar(0xca631,gp[esi]+4);
        at(0xca636); x[3] = ordered_mul_ss(x[3],x[1]);
        at(0xca63a); x[0] = ordered_mul_ss(x[0],x[2]);
        at(0xca63e); x[3] = ordered_add_ss(x[3],x[0]);
        x[0] = local(0xca642,56);
        at(0xca648); x[4] = ordered_mul_ss(x[4],x[0]);
        at(0xca64c); x[3] = ordered_add_ss(x[3],x[4]);
        save(0xca650,gp[edi],3);
        x[3] = scalar(0xca654,gp[esi]+32);
        x[4] = scalar(0xca659,gp[esi]+20);
        at(0xca65e); x[3] = ordered_mul_ss(x[3],x[1]);
        at(0xca662); x[4] = ordered_mul_ss(x[4],x[2]);
        at(0xca666); x[3] = ordered_add_ss(x[3],x[4]);
        x[4] = scalar(0xca66a,gp[esi]+8);
        at(0xca66f); x[4] = ordered_mul_ss(x[4],x[0]);
        at(0xca673); x[3] = ordered_add_ss(x[3],x[4]);
        save(0xca677,gp[edi]+4,3);
        x[3] = scalar(0xca67c,gp[esi]+36);
        at(0xca681); x[3] = ordered_mul_ss(x[3],x[1]);
        x[1] = scalar(0xca685,gp[esi]+24);
        at(0xca68a); x[1] = ordered_mul_ss(x[1],x[2]);
        at(0xca68e); x[3] = ordered_add_ss(x[3],x[1]);
        x[1] = scalar(0xca692,gp[esi]+12);
        at(0xca697); x[1] = ordered_mul_ss(x[1],x[0]);
        at(0xca69b); x[3] = ordered_add_ss(x[3],x[1]);
        at(0xca69f); gp[eax] = gp[edi];
        save(0xca6a1,gp[edi]+8,3);
        push(0xca6a6,0xca6ab);
        normalize(s);
    }
    void close(Word restore, Word release, Word ret) {
        pop(restore,ebx);
        at(release); gp[esp] = flags.plus(gp[esp],128,4);
        finish(ret,20);
    }
    template<class Normalize, class Sample, class Angle>
    void update(Normalize normalize, Sample sample, Angle angle) {
        at(0xc9d20); gp[esp] = flags.minus(gp[esp],128,4);
        at(0xc9d26); flags.logic(gp[esi],4);
        at(0xc9d28);
        if (flags.zf) copy_inputs();
        else project_inputs();
        input_angles();
        goal_yaw();
        if (goal_pitch()) rebuild_goal(normalize);
        angular_rates();
        differences();
        if (advance(sample)) {
            complete();
            return close(0xca3bb,0xca3bc,0xca3c2);
        }

        bound_yaw();
        bound_pitch();
        directions();
        dot_product();
        cross_product(normalize);
        set_velocity(angle);
        at(0xca615);
        if (!flags.zf) {
            to_world(normalize);
            return close(0xca6ab,0xca6ac,0xca6b2);
        }
        gp[eax] = read(0xca6b5,gp[esp]+56);
        gp[ecx] = read(0xca6b9,gp[esp]+60);
        gp[edx] = read(0xca6bd,gp[esp]+64);
        write(0xca6c1,gp[edi],gp[eax]);
        write(0xca6c3,gp[edi]+4,gp[ecx]);
        write(0xca6c6,gp[edi]+8,gp[edx]);
        close(0xca6c9,0xca6ca,0xca6d0);
    }
};
} // namespace halo2::native_pose_motion
