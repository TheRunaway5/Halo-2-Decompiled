#pragma once

#include "physics/runtime/native_tu15_observed_contact_frame.hpp"

namespace halo2::native_render_records {
using namespace native_tu15_contact;

template<class State> struct Records : Frame<State,0> {
    using Base=Frame<State,0>;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::at;
    using Base::read;
    using Base::finish;
    static constexpr unsigned eax=0, ecx=1, edx=2;

    // TU1.5 1E2B0. The signed limit, wrapping offset and order of these
    // three writes are visible when the pool overlaps a counter or RET.
    void allocate() {
        constexpr Word count=0x4c2aa0, base=0x4c2aa8, enabled=0x4c2ab1;
        gp[ecx]=read(0x1e2b0,count);
        at(0x1e2b6); gp[edx]=flags.logic(0,4);
        at(0x1e2b8); gp[eax]=flags.logic(0,4);
        at(0x1e2ba); flags.minus(gp[ecx],1024,4);
        at(0x1e2c0);
        if (flags.sf==flags.of) {
            at(0x1e2da); flags.minus(r(s.memory,enabled,1),gp[edx]&255u,1);
            at(0x1e2e0);
            if (!flags.zf) {
                at(0x1e2e2); w(s.memory,s.observe,0x1e2e2,enabled,1,gp[edx]&255u);
            }
            return finish(0x1e2e8,0);
        }
        at(0x1e2c2); gp[eax]=gp[ecx];
        at(0x1e2c4); gp[eax]=flags.product(gp[eax],0x70);
        at(0x1e2c7); gp[eax]=flags.plus(gp[eax],r(s.memory,base,4),4);
        at(0x1e2cd); gp[ecx]=flags.increment(gp[ecx],4,false);
        at(0x1e2ce); w(s.memory,s.observe,0x1e2ce,gp[eax],4,gp[edx]);
        at(0x1e2d0); w(s.memory,s.observe,0x1e2d0,count,4,gp[ecx]);
        at(0x1e2d6); w(s.memory,s.observe,0x1e2d6,gp[eax]+12,1,gp[edx]&255u);
        finish(0x1e2d9,0);
    }

    // TU1.5 22ACE0. Publish the intermediate pointer even on a fault
    // reading its field. Both additions wrap as 32-bit addresses.
    void particle_field() {
        at(0x22ace0); gp[eax]=r(s.memory,gp[ecx]+8,4);
        at(0x22ace3); gp[eax]=r(s.memory,gp[eax]+0x90,4);
        finish(0x22ace9,0);
    }
};
} // namespace halo2::native_render_records
