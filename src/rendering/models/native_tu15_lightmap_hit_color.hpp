#pragma once
#include "rendering/models/native_tu15_lightmap_hit_frame.hpp"

namespace halo2::native_model_bitmap {
// D4350, object probe colors (D49BD through D4E6B). The two samplers
// supply RGB at +28/+14 and matching direction vectors at +58/+34.
template<class State> struct HitColor : HitFrame<State> {
    using Base=HitFrame<State>;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::at;
    using Base::read;
    using Base::store;
    using Base::push;
    using Base::calls;
    using Base::invoke;
    using Base::x;
    using Base::scalar;
    using Base::save;
    using Base::multiply;
    using Base::add;

    // The first comparison is zero against the sample. Unordered values
    // take both JBE branches, leaving the original channel bits in memory.
    void clamp_branch(Word pc,Word offset,unsigned lane) {
        at(pc);
        if (!flags.cf && !flags.zf) {
            save(pc+2,gp[esp]+offset,0);
            at(pc+8);
        } else {
            at(pc+10); flags.scalar_compare(x[lane],x[1],false);
            at(pc+13);
            if (!flags.cf && !flags.zf) save(pc+15,gp[esp]+offset,1);
        }
    }
    void clamp(Word pc,Word offset,unsigned lane) {
        at(pc); flags.scalar_compare(x[0],x[lane],false);
        clamp_branch(pc+3,offset,lane);
    }

    // The color argument stays on the stack during the direction copy.
    // A destination can overlap a source word that has yet to be loaded.
    void publish(Word pc,Word direction) {
        invoke(pc,calls.run_1349e0);
        gp[ecx]=read(pc+5,gp[esp]+0xac);
        gp[edx]=read(pc+12,gp[esp]+direction);
        store(pc+16,gp[ecx]+16,4,gp[eax]);
        gp[eax]=read(pc+19,gp[esp]+direction+4);
        store(pc+23,gp[ecx],4,gp[edx]);
        gp[edx]=read(pc+25,gp[esp]+direction+8);
        store(pc+29,gp[ecx]+4,4,gp[eax]);
        at(pc+32); gp[esp]=flags.plus(gp[esp],4,4);
        store(pc+35,gp[ecx]+8,4,gp[edx]);
        at(pc+38);
    }

    // D4D38 and D4DB7 share the first two clamps. Only the +28 route
    // prepares the color argument inside its final lower-bound branch.
    void single(Word pc,Word offset) {
        x[2]=scalar(pc,gp[esp]+offset);
        at(pc+6); x[0]=_mm_setzero_ps();
        at(pc+9); flags.scalar_compare(x[0],x[2],false);
        x[1]=scalar(pc+12,0x46a0d0);
        clamp_branch(pc+20,offset,2);
        x[2]=scalar(pc+41,gp[esp]+offset+4);
        clamp(pc+47,offset+4,2);
        x[2]=scalar(pc+71,gp[esp]+offset+8);
        at(pc+77); flags.scalar_compare(x[0],x[2],false);
        if (offset==0x14) {
            clamp_branch(0xd4e07,0x1c,2);
            at(0xd4e1c); gp[eax]=gp[esp]+0x14;
            push(0xd4e20,gp[eax]);
            return publish(0xd4e21,0x38);
        }
        at(0xd4d88);
        if (!flags.cf && !flags.zf) {
            at(0xd4d8a); gp[eax]=gp[esp]+0x28;
            save(0xd4d8e,gp[esp]+0x30,0);
            push(0xd4d94,gp[eax]);
            at(0xd4d95);
        } else {
            at(0xd4d9a); flags.scalar_compare(x[2],x[1],false);
            at(0xd4d9d);
            if (!flags.cf && !flags.zf) save(0xd4d9f,gp[esp]+0x30,1);
            at(0xd4da5); gp[eax]=gp[esp]+0x28;
            push(0xd4da9,gp[eax]);
            at(0xd4daa);
        }
        publish(0xd4c8d,0x5c);
    }

    void fallback() {
        gp[eax]=read(0xd4e49,gp[esp]+0xa8);
        at(0xd4e50); gp[ecx]=flags.logic(0,4);
        store(0xd4e52,gp[eax]+16,4,gp[ecx]);
        store(0xd4e55,gp[eax]+12,4,gp[ecx]);
        gp[ecx]=read(0xd4e58,0x474d10);
        gp[edx]=read(0xd4e5e,gp[ecx]);
        store(0xd4e60,gp[eax],4,gp[edx]);
        gp[edx]=read(0xd4e62,gp[ecx]+4);
        store(0xd4e65,gp[eax]+4,4,gp[edx]);
        gp[ecx]=read(0xd4e68,gp[ecx]+8);
        store(0xd4e6b,gp[eax]+8,4,gp[ecx]);
    }

    // D49D1 evaluates both luminances in blue, green, red addition
    // order. The result slots and the live SSE lanes are both consumed.
    void luminances() {
        x[2]=scalar(0xd49d1,0x46a7a0);
        x[6]=scalar(0xd49d9,0x46a79c);
        x[0]=scalar(0xd49e1,gp[esp]+0x30);
        x[1]=scalar(0xd49e7,gp[esp]+0x2c);
        x[5]=scalar(0xd49ed,gp[esp]+0x28);
        x[7]=scalar(0xd49f3,0x456918);
        x[4]=scalar(0xd49fb,gp[esp]+0x1c);
        x[3]=scalar(0xd4a01,gp[esp]+0x18);
        register_block(s,[&](auto step) {
            step(0xd4a07); multiply(1,6);
            step(0xd4a0b); multiply(0,2);
            step(0xd4a0f); add(0,1);
            step(0xd4a13); x[1]=x[5];
            step(0xd4a16); multiply(1,7);
            step(0xd4a1a); add(0,1);
            step(0xd4a1e); x[1]=x[4];
            step(0xd4a21); multiply(1,2);
            step(0xd4a25); x[2]=x[3];
            step(0xd4a28); multiply(2,6);
            step(0xd4a2c); add(1,2);
        });
        x[2]=scalar(0xd4a30,gp[esp]+0x14);
        register_block(s,[&](auto step) {
            step(0xd4a36); x[6]=x[2];
            step(0xd4a39); multiply(6,7);
            step(0xd4a3d); add(1,6);
        });
        x[6]=scalar(0xd4a41,0x46a0ec);
        save(0xd4a49,gp[esp]+0x50,0);
        at(0xd4a4f); flags.scalar_compare(x[0],x[6],false);
        at(0xd4a52); x[0]=_mm_setzero_ps();
        save(0xd4a55,gp[esp]+0x54,1);
    }

    void sum_colors() {
        x[3]=native_tu15_leaves::ordered_add_ss(x[3],scalar(0xd4a72,gp[esp]+0x2c));
        x[4]=native_tu15_leaves::ordered_add_ss(x[4],scalar(0xd4a78,gp[esp]+0x30));
        at(0xd4a7e); add(2,5);
        at(0xd4a82); flags.scalar_compare(x[0],x[2],false);
        save(0xd4a85,gp[esp]+0x68,2);
        save(0xd4a8b,gp[esp]+0x6c,3);
        save(0xd4a91,gp[esp]+0x70,4);
        clamp_branch(0xd4a97,0x68,2);
        clamp(0xd4aac,0x6c,3);
        clamp(0xd4ac4,0x70,4);
        at(0xd4adc); gp[eax]=gp[esp]+0x68;
        push(0xd4ae0,gp[eax]);
        invoke(0xd4ae1,calls.run_1349e0);
        gp[esi]=read(0xd4ae6,gp[esp]+0xac);
        store(0xd4aed,gp[esi]+16,4,gp[eax]);
        at(0xd4af0); gp[esp]=flags.plus(gp[esp],4,4);
    }

    // 24570 leaves an extended length. The FSTP rounds it under the live
    // control word and sets C1 before a possible store fault. The pop is
    // committed only after both the write and the store observer succeed.
    void length(Word pc,Word vector,Word slot) {
        at(pc); gp[eax]=gp[esp]+vector;
        invoke(pc+4,calls.run_24570);
        at(pc+9);
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        const auto bits=native_tu15_leaves::portal_spill_word(s.fp.st(0),s.fp.status);
        w(s.memory,s.observe,pc+9,gp[esp]+slot,4,bits);
        s.fp.pop();
#else
        (void)s.fp.st(0);
        throw std::runtime_error("Required TU1.5 FSTP32 backend unavailable");
#endif
        load_extended(pc+13,0x46a0ec);
    }
    void load_extended(Word pc,Word address) {
        s.fp.push(ext(f(read(pc,address))));
        if (!calls.retain_c1) s.fp.status&=~0x200u;
    }
    bool exceeds_epsilon(Word pc) {
        at(pc); s.compare_and_pop(s.fp.st(1));
        at(pc+2); s.fp.st(0)=s.fp.st(0);
        if (!calls.retain_c1) s.fp.status&=~0x200u;
        s.fp.pop();
        at(pc+4);
        return !flags.cf && !flags.zf;
    }
    void unit_directions() {
        length(0xd4af3,0x34,0x48);
        load_extended(0xd4b06,gp[esp]+0x48);
        if (exceeds_epsilon(0xd4b0a)) {
            x[0]=scalar(0xd4b10,0x46a0d0);
            x[0]=_mm_div_ss(x[0],scalar(0xd4b18,gp[esp]+0x48));
            for (Word i=0;i<3;++i) {
                const Word pc=0xd4b1eu+16*i;
                x[1]=scalar(pc,gp[esp]+0x34+4*i);
                at(pc+6); multiply(1,0);
                save(pc+10,gp[esp]+0x34+4*i,1);
            }
        }

        // The second vector stays in registers. Its loads straddle the
        // FLD of the rounded length, including on the short-vector path.
        length(0xd4b4e,0x58,0x20);
        x[0]=scalar(0xd4b61,gp[esp]+0x60);
        load_extended(0xd4b67,gp[esp]+0x20);
        x[1]=scalar(0xd4b6b,gp[esp]+0x5c);
        x[2]=scalar(0xd4b71,gp[esp]+0x58);
        if (exceeds_epsilon(0xd4b77)) {
            x[3]=scalar(0xd4b7d,0x46a0d0);
            x[3]=_mm_div_ss(x[3],scalar(0xd4b85,gp[esp]+0x20));
            register_block(s,[&](auto step) {
                step(0xd4b8b); multiply(2,3);
                step(0xd4b8f); multiply(1,3);
                step(0xd4b93); multiply(0,3);
            });
        }
    }

    void blend_directions() {
        x[4]=scalar(0xd4b97,gp[esp]+0x54);
        x[3]=scalar(0xd4b9d,gp[esp]+0x34);
        at(0xd4ba3); multiply(3,4);
        at(0xd4ba7); x[5]=x[3];
        x[3]=scalar(0xd4baa,gp[esp]+0x38);
        at(0xd4bb0); multiply(3,4);
        at(0xd4bb4); x[6]=x[3];
        x[3]=scalar(0xd4bb7,gp[esp]+0x3c);
        at(0xd4bbd); multiply(3,4);
        x[4]=scalar(0xd4bc1,gp[esp]+0x50);
        register_block(s,[&](auto step) {
            step(0xd4bc7); multiply(2,4);
            step(0xd4bcb); multiply(1,4);
            step(0xd4bcf); multiply(0,4);
            step(0xd4bd3); add(2,5);
            step(0xd4bd7); add(1,6);
            step(0xd4bdb); add(0,3);
            step(0xd4bdf); gp[eax]=gp[esi];
        });
        save(0xd4be1,gp[esi],2);
        save(0xd4be5,gp[esi]+4,1);
        save(0xd4bea,gp[esi]+8,0);
        this->call(0xd4bef,0xd4bf4,0x30bd0,calls.dispatch);

        // Rescale the normalized output. Ties and unordered comparisons
        // select the first length. The middle product reverses operands.
        x[0]=scalar(0xd4bf4,gp[esp]+0x20);
        x[1]=scalar(0xd4bfa,gp[esp]+0x48);
        at(0xd4c00); flags.scalar_compare(x[0],x[1],false);
        at(0xd4c03);
        if (flags.cf || flags.zf) {
            at(0xd4c05); x[0]=x[1];
        }
        x[1]=scalar(0xd4c08,gp[esi]);
        at(0xd4c0c); multiply(1,0);
        save(0xd4c10,gp[esi],1);
        at(0xd4c14); x[1]=x[0];
        x[1]=native_tu15_leaves::ordered_mul_ss(x[1],scalar(0xd4c17,gp[esi]+4));
        save(0xd4c1c,gp[esi]+4,1);
        x[1]=scalar(0xd4c21,gp[esi]+8);
        at(0xd4c26); multiply(1,0);
        save(0xd4c2a,gp[esi]+8,1);
        at(0xd4c2f);
    }

    void paired() {
        luminances();
        at(0xd4a5b);
        if (flags.cf || flags.zf) {
            at(0xd4cb8); flags.scalar_compare(x[0],x[2],false);
            x[1]=scalar(0xd4cbb,0x46a0d0);
            clamp_branch(0xd4cc3,0x14,2);
            clamp(0xd4cd8,0x18,3);
            clamp(0xd4cf0,0x1c,4);
            at(0xd4d08); gp[eax]=gp[esp]+0x14;
            push(0xd4d0c,gp[eax]);
            return publish(0xd4d0d,0x38);
        }
        at(0xd4a61); flags.scalar_compare(x[1],x[6],false);
        x[1]=scalar(0xd4a64,0x46a0d0);
        at(0xd4a6c);
        if (flags.cf || flags.zf) {
            clamp(0xd4c34,0x28,5);
            x[2]=scalar(0xd4c4c,gp[esp]+0x2c);
            clamp(0xd4c52,0x2c,2);
            x[2]=scalar(0xd4c6a,gp[esp]+0x30);
            clamp(0xd4c70,0x30,2);
            at(0xd4c88); gp[ecx]=gp[esp]+0x28;
            push(0xd4c8c,gp[ecx]);
            return publish(0xd4c8d,0x5c);
        }
        sum_colors();
        unit_directions();
        blend_directions();
    }

    void evaluate() {
        s.set(ecx,read(0xd49bd,gp[esp]+0x13,1),1);
        at(0xd49c1); flags.logic(gp[ecx]&255,1);
        at(0xd49c3);
        if (flags.zf) {
            at(0xd4daf); flags.logic(gp[eax]&255,1);
            at(0xd4db1);
            if (flags.zf) return fallback();
            return single(0xd4db7,0x14);
        }
        at(0xd49c9); flags.logic(gp[eax]&255,1);
        at(0xd49cb);
        if (flags.zf) return single(0xd4d38,0x28);
        paired();
    }
};
} // namespace halo2::native_model_bitmap
