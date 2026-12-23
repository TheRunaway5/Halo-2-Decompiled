#pragma once

#include "physics/runtime/native_tu15_convex_process_prefix.hpp"
#include "physics/runtime/native_tu15_observed_contact_frame.hpp"
#include "physics/runtime/native_tu15_register_block.hpp"
#include "physics/runtime/native_tu15_frame_moving_shape_types.hpp"

namespace halo2::native_convex_process_prefix_detail {
using native_tu15_contact::Word;
using native_tu15_contact::register_block;
using native_tu15_leaves::ordered_add_ps;
using native_tu15_leaves::ordered_mul_ps;

// The two transform calls and simplex solver share an aligned 0x224-byte
// workspace. The contact callbacks can modify it. Reload their outputs in
// source order and retain both the guest argument slots and the return PCs.
template<class State> struct Contact : native_tu15_contact::Frame<State, 0> {
    using Base = native_tu15_contact::Frame<State, 0>;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::at;
    using Base::read;
    using Base::store;
    using Base::push;
    using Base::pop;
    using Base::finish;
    using Base::call;

    long double scalar(Word site, Word address) {
        return physics_step_detail::ext(physics_step_detail::f(read(site,address)));
    }
    void spill_pop(Word site, Word address) {
        using namespace physics_step_detail;
        at(site);
        w(s.memory,s.observe,site,address,4,u(spill(s.fp.st(0))));
        s.fp.pop();
    }
    __m128 vector(Word site, Word offset) {
        at(site);
        return physics_step_detail::v(s.memory,gp[esp]+offset);
    }
    void put(Word site, Word address, unsigned reg) {
        at(site);
        physics_step_detail::vw(s.memory,s.observe,site,address,s.xmm[reg]);
    }
    void discard(Word site, unsigned bytes) {
        at(site);
        gp[esp] = flags.plus(gp[esp],bytes,4);
    }

    template<class Dispatch> bool solve(Dispatch &dispatch) {
        call(0x2f8c8e,0x2f8c93,0x2e4550,dispatch);
        at(0x2f8c93); gp[ecx] = gp[esp]+0x70;
        push(0x2f8c97,gp[ecx]);
        gp[ecx] = read(0x2f8c98,gp[esp]+0x1c);
        at(0x2f8c9c); gp[eax] = gp[esi]+12;
        push(0x2f8c9f,gp[eax]);
        gp[eax] = read(0x2f8ca0,gp[esp]+0x24);
        at(0x2f8ca4); gp[edx] = gp[esp]+0x88;
        push(0x2f8cab,gp[edx]);
        push(0x2f8cac,gp[eax]);
        push(0x2f8cad,gp[ecx]);
        at(0x2f8cae); gp[ecx] = gp[esp]+0xd4;
        store(0x2f8cb5,gp[esp]+0xe0,1,0);
        call(0x2f8cbd,0x2f8cc2,0x30e930,dispatch);
        at(0x2f8cc2); flags.logic(gp[eax],4);
        at(0x2f8cc4);
        if (!flags.zf) return false;

        at(0x2f8cca); gp[edx] = gp[esp]+0x20;
        push(0x2f8cce,gp[edx]);
        at(0x2f8ccf); gp[eax] = gp[esp]+0x74;
        push(0x2f8cd3,gp[eax]);
        at(0x2f8cd4); gp[eax] = gp[esi]+12;
        push(0x2f8cd7,gp[eax]);
        at(0x2f8cd8); gp[ecx] = gp[esp]+0xcc;
        call(0x2f8cdf,0x2f8ce4,0x30d350,dispatch);
        gp[edx] = read(0x2f8ce4,gp[edi]+8);
        at(0x2f8ce7); gp[ecx] = gp[esp]+0x20;
        push(0x2f8ceb,gp[ecx]);
        at(0x2f8cec); gp[edx] = flags.plus(gp[edx],0x20,4);
        push(0x2f8cef,gp[edx]);
        at(0x2f8cf0); gp[ecx] = gp[esp]+0x68;
        call(0x2f8cf4,0x2f8cf9,0x2e4760,dispatch);
        return true;
    }

    bool within_tolerance() {
        using namespace physics_step_detail;
        // The compare uses the rounded distance after both radii, including
        // the original x87 status-word parity test for unordered inputs.
        auto &fp = s.fp;
        fp.push(scalar(0x2f8cf9,gp[esp]+0x40));
        gp[edx] = read(0x2f8cfd,gp[esp]+0x18);
        fp.st(0) = sub(fp.st(0),scalar(0x2f8d01,gp[edx]+12));
        gp[eax] = read(0x2f8d04,gp[esp]+0x1c);
        fp.st(0) = sub(fp.st(0),scalar(0x2f8d08,gp[eax]+12));
        spill_pop(0x2f8d0b,gp[esp]+0x18);
        gp[ecx] = read(0x2f8d0f,gp[esp]+0x18);
        fp.push(scalar(0x2f8d13,gp[esp]+0x18));
        store(0x2f8d17,gp[esp]+0x40,4,gp[ecx]);
        gp[ecx] = read(0x2f8d1b,gp[ebp]+16);
        fp.comparison(scalar(0x2f8d1e,gp[ecx]+8),1);
        at(0x2f8d21); s.set(eax,fp.word(),2,0);
        at(0x2f8d23); flags.logic((gp[eax] >> 8) & 5u,1);
        at(0x2f8d26);
        return !flags.pf;
    }

    void contact_points() {
        using namespace physics_step_detail;
        auto &fp = s.fp;
        auto &x = s.xmm;
        // Shift the witness point by the first radius, then the separation
        // along the normal. Both scale factors pass through scalar memory.
        fp.push(scalar(0x2f8d2c,gp[edx]+12));
        x[2] = vector(0x2f8d2f,0x20);
        x[3] = vector(0x2f8d34,0xb0);
        at(0x2f8d3c); fp.st(0) = -fp.st(0);
        x[5] = vector(0x2f8d3e,0x90);
        spill_pop(0x2f8d46,gp[esp]+0x14);
        x[0] = _mm_set_ss(f(read(0x2f8d4a,gp[esp]+0x14)));
        fp.push(scalar(0x2f8d50,gp[esp]+0x18));
        at(0x2f8d54); x[1] = x[0];
        at(0x2f8d57); fp.st(0) = -fp.st(0);
        at(0x2f8d59); x[1] = _mm_shuffle_ps(x[1],x[0],0);
        spill_pop(0x2f8d5d,gp[esp]+0x14);
        x[0] = vector(0x2f8d61,0x30);
        at(0x2f8d66); x[1] = ordered_mul_ps(x[1],x[2]);
        at(0x2f8d69); x[0] = ordered_add_ps(x[0],x[1]);
        x[1] = _mm_set_ss(f(read(0x2f8d6c,gp[esp]+0x14)));
        at(0x2f8d72); x[4] = x[1];
        at(0x2f8d75); x[4] = _mm_shuffle_ps(x[4],x[1],0);
        at(0x2f8d79); x[4] = ordered_mul_ps(x[4],x[2]);
        at(0x2f8d7c); gp[eax] = gp[esi]+0x18;
        push(0x2f8d7f,gp[eax]);
        put(0x2f8d80,gp[esp]+0x34,0);
        at(0x2f8d85); x[0] = ordered_add_ps(x[0],x[4]);
        x[4] = vector(0x2f8d88,0xa4);
        at(0x2f8d90); x[0] = _mm_sub_ps(x[0],x[3]);
        x[3] = vector(0x2f8d93,0x84);
    }

    void local_point() {
        auto &x = s.xmm;
        // Transpose the relative rotation while staging the seven manifold
        // arguments. Each push can change tracing or stop the operation.
        register_block(s,[&](auto visit) {
            visit(0x2f8d9b); x[2] = x[4];
            visit(0x2f8d9e); x[2] = _mm_shuffle_ps(x[2],x[4],0x44);
            visit(0x2f8da2); x[7] = x[4];
            visit(0x2f8da5); gp[edx] = gp[esi]+0x30;
        });
        push(0x2f8da8,gp[edx]);
        register_block(s,[&](auto visit) {
            visit(0x2f8da9); x[1] = x[3];
            visit(0x2f8dac); x[1] = _mm_shuffle_ps(x[1],x[5],0x44);
            visit(0x2f8db0); x[7] = _mm_shuffle_ps(x[7],x[4],0xee);
            visit(0x2f8db4); x[3] = _mm_shuffle_ps(x[3],x[5],0xee);
            visit(0x2f8db8); x[5] = x[1];
        });
        store(0x2f8dbb,gp[esp]+0x1c,4,gp[eax]);
        gp[eax] = read(0x2f8dbf,gp[esi]+8);
        push(0x2f8dc2,gp[eax]);
        store(0x2f8dc3,gp[esp]+0x28,4,gp[edx]);
        at(0x2f8dc7); gp[edx] = gp[esp]+0x2c;
        push(0x2f8dcb,gp[edx]);
        register_block(s,[&](auto visit) {
            visit(0x2f8dcc); x[4] = x[0];
            visit(0x2f8dcf); x[4] = _mm_shuffle_ps(x[4],x[0],0x55);
            visit(0x2f8dd3); x[5] = _mm_shuffle_ps(x[5],x[2],0xdd);
            visit(0x2f8dd7); x[5] = ordered_mul_ps(x[5],x[4]);
            visit(0x2f8dda); x[1] = _mm_shuffle_ps(x[1],x[2],0x88);
        });
        push(0x2f8dde,gp[ecx]);
        register_block(s,[&](auto visit) {
            visit(0x2f8ddf); x[4] = x[0];
            visit(0x2f8de2); x[6] = x[0];
            visit(0x2f8de5); x[4] = _mm_shuffle_ps(x[4],x[0],0);
            visit(0x2f8de9); x[1] = ordered_mul_ps(x[1],x[4]);
            visit(0x2f8dec); x[6] = _mm_shuffle_ps(x[6],x[0],0xaa);
            visit(0x2f8df0); x[3] = _mm_shuffle_ps(x[3],x[7],0x88);
            visit(0x2f8df4); x[3] = ordered_mul_ps(x[3],x[6]);
            visit(0x2f8df7); x[1] = ordered_add_ps(x[1],x[5]);
        });
        push(0x2f8dfa,gp[ebx]);
        at(0x2f8dfb); x[1] = ordered_add_ps(x[1],x[3]);
        push(0x2f8dfe,gp[edi]);
        put(0x2f8dff,gp[esp]+0x6c,1);
    }

    template<class Dispatch> void confirm(Dispatch &dispatch) {
        push(0x2f8e04,0x2f8e09);
        native_frame_moving_shape_types::confirm(s, dispatch);
    }

    template<class Dispatch> void publish(Dispatch &dispatch) {
        using namespace physics_step_detail;
        contact_points();
        local_point();
        confirm(dispatch);
        s.fp.push(scalar(0x2f8e09,gp[esp]+0x5c));
        gp[eax] = read(0x2f8e0d,gp[esi]+8);
        s.fp.st(0) = sub(s.fp.st(0),scalar(0x2f8e10,0x46a180));
        gp[ecx] = read(0x2f8e16,gp[ebp]+20);
        gp[edx] = read(0x2f8e19,gp[esp]+0x30);
        discard(0x2f8e1d,28);
        push(0x2f8e20,gp[eax]);
        gp[eax] = read(0x2f8e21,gp[esp]+0x20);
        push(0x2f8e25,gp[ecx]);
        push(0x2f8e26,gp[edx]);
        push(0x2f8e27,gp[eax]);
        push(0x2f8e28,gp[ecx]);
        gp[ecx] = read(0x2f8e29,gp[ebp]+16);
        spill_pop(0x2f8e2c,gp[esp]);
        push(0x2f8e2f,gp[ecx]);
        push(0x2f8e30,gp[ebx]);
        push(0x2f8e31,gp[edi]);
        call(0x2f8e32,0x2f8e37,0x30cf40,dispatch);
        discard(0x2f8e37,32);
        at(0x2f8e3a);
    }

    void cache_separation() {
        using namespace physics_step_detail;
        gp[eax] = read(0x2f8e3c,gp[esi]+0x18);
        at(0x2f8e3f); flags.logic(gp[eax],4);
        at(0x2f8e41);
        if (!flags.zf) return;
        gp[edx] = read(0x2f8e43,gp[ecx]+12);
        flags.minus(read(0x2f8e46,gp[edx],1),0,1);
        at(0x2f8e49);
        if (flags.zf) return;
        s.xmm[0] = vector(0x2f8e4b,0x60);
        put(0x2f8e50,gp[esi]+0x20,0);
        s.fp.push(scalar(0x2f8e54,gp[ecx]+8));
        s.fp.st(0) = mul(s.fp.st(0),scalar(0x2f8e57,0x46a190));
        s.fp.st(0) = sub(scalar(0x2f8e5d,gp[esp]+0x18),s.fp.st(0));
        spill_pop(0x2f8e61,gp[esi]+0x2c);
    }
    template<class Dispatch> void remove_cached(Dispatch &dispatch) {
        gp[edx] = read(0x2f8e64,gp[esi]+8);
        push(0x2f8e67,gp[edx]);
        at(0x2f8e68); gp[eax] = gp[esi]+0x18;
        push(0x2f8e6b,gp[eax]);
        at(0x2f8e6c); gp[esi] = flags.plus(gp[esi],0x30,4);
        push(0x2f8e6f,gp[esi]);
        call(0x2f8e70,0x2f8e75,0x30ca60,dispatch);
        discard(0x2f8e75,12);
    }
    void close() {
        gp[ecx] = read(0x2f8e78,0x48c974);
        flags.minus(gp[ecx],read(0x2f8e7e,0x48c978),4);
        at(0x2f8e84);
        if (flags.cf) {
            // Re-read the profile cursor after dispatch. A child can fill it.
            store(0x2f8e86,gp[ecx],4,0x41cabc);
            at(0x2f8e8c);
            if (!s.services.timestamp_counter)
                throw std::runtime_error("Required original contact RDTSC owner unavailable");
            const auto stamp = s.services.timestamp_counter();
            gp[eax] = Word(stamp);
            gp[edx] = Word(stamp >> 32);
            store(0x2f8e8e,gp[esp]+0x14,4,gp[eax]);
            gp[edx] = read(0x2f8e92,gp[esp]+0x14);
            store(0x2f8e96,gp[ecx]+4,4,gp[edx]);
            at(0x2f8e99); gp[ecx] = flags.plus(gp[ecx],12,4);
            store(0x2f8e9c,0x48c974,4,gp[ecx]);
        }
        pop(0x2f8ea2,edi);
        pop(0x2f8ea3,esi);
        pop(0x2f8ea4,ebx);
        at(0x2f8ea5); gp[esp] = gp[ebp];
        pop(0x2f8ea7,ebp);
        finish(0x2f8ea8,16);
    }
    template<class Dispatch, class Reference> void run(Dispatch &dispatch, Reference reference) {
        auto next = prefix(s,reference);
        if (next == Continuation::retained) {
            ClockSamples clocks;
            ConvexProcess<State,false,true>{s,nullptr,nullptr,clocks,next}.run();
        }
        if (next == Continuation::compose_transforms && solve(dispatch)) {
            if (within_tolerance()) {
                publish(dispatch);
                return close();
            }
            cache_separation();
        }
        remove_cached(dispatch);
        close();
    }
};
} // namespace halo2::native_convex_process_prefix_detail
