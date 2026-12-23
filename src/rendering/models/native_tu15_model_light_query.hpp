#pragma once

#include "rendering/models/native_tu15_model_bitmap.hpp"

namespace halo2::native_model_bitmap {

// D3D90. The first argument is saved in EBP before its low byte becomes
// the result flag. A missing scene and an unsuccessful query both return
// EAX=1. Calls may update the referenced scene, object and stack storage.
template<class State> struct ModelLightQuery : Frame<State,0> {
    using Base=Frame<State,0>;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::at;
    using Base::read;
    using Base::store;
    using Base::push;
    using Base::pop;
    using Base::finish;
    using Child=typename Bitmap<State>::Child;

    bool scene_matches() {
        at(0xd3d90); gp[esp]=flags.minus(gp[esp],8,4);
        gp[eax]=read(0xd3d93,0x4ecc14);
        at(0xd3d98); flags.logic(gp[eax],4);
        push(0xd3d9a,gp[ebp]);
        gp[ebp]=read(0xd3d9b,gp[esp]+16);
        store(0xd3d9f,gp[esp]+16,1,0);
        at(0xd3da4); if (flags.zf) return false;
        gp[ecx]=read(0xd3daa,gp[eax]+0x80);
        at(0xd3db0); flags.logic(gp[ecx],4);
        at(0xd3db2); if (flags.zf || flags.sf!=flags.of) return false;
        gp[ecx]=read(0xd3db8,0x4ecc18);
        at(0xd3dbe); flags.logic(gp[ecx],4);
        at(0xd3dc0); if (flags.zf) return false;
        gp[eax]=read(0xd3dc6,gp[eax]+0x84);
        flags.minus(read(0xd3dcc,gp[eax]+0x1c),0xffffffffu,4);
        at(0xd3dd0); if (flags.zf) return false;
        gp[eax]=read(0xd3dd6,gp[eax]+4);
        flags.minus(gp[eax],read(0xd3dd9,gp[ecx]+8),4);
        at(0xd3ddc); return flags.zf;
    }

    // ESI is the object-row offset. The initial sample mode combines
    // object bit 13 and bit 1 of the definition's byte at +2.
    void resolve_object() {
        gp[ecx]=read(0xd3de2,0x4ecbd0);
        gp[edx]=read(0xd3de8,gp[ecx]+0x44);
        push(0xd3deb,gp[ebx]);
        at(0xd3dec); gp[eax]=gp[edi];
        at(0xd3dee); gp[eax]=flags.logic(gp[eax]&0xffff,4);
        push(0xd3df3,gp[esi]);
        at(0xd3df4); gp[esi]=3*gp[eax];
        at(0xd3df7); gp[esi]=flags.shift(gp[esi],2,4);
        gp[eax]=read(0xd3dfa,gp[edx]+gp[esi]+8);
        gp[ecx]=read(0xd3dfe,gp[eax]);
        gp[edx]=read(0xd3e00,0x4f0414);
        gp[ebx]=read(0xd3e06,gp[eax]+4);
        at(0xd3e09); gp[ecx]=flags.logic(gp[ecx]&0xffff,4);
        at(0xd3e0f); gp[ecx]=flags.shift(gp[ecx],4,4);
        gp[ecx]=read(0xd3e12,gp[ecx]+gp[edx]+8);
        at(0xd3e16); gp[ebx]=flags.right(gp[ebx],13,4,false);
        at(0xd3e19); gp[edx]=1;
        at(0xd3e1e); flags.logic(gp[edx]&gp[ebx]&255,1);
        store(0xd3e20,gp[esp]+16,4,gp[ecx]);
        store(0xd3e24,gp[esp]+12,4,0);
        at(0xd3e2c);
        if (!flags.zf) store(0xd3e2e,gp[esp]+12,4,gp[edx]);
        s.set(ecx,read(0xd3e32,gp[ecx]+2,1),1);
        at(0xd3e35); s.set(ecx,flags.right(gp[ecx]&255,1,1,false),1);
        at(0xd3e37); flags.logic(gp[edx]&gp[ecx]&255,1);
        at(0xd3e39);
        if (!flags.zf) {
            // OR [ESP+12],EDX is one read-modify-write instruction.
            const Word mode=flags.logic(read(0xd3e3b,gp[esp]+12)|gp[edx],4);
            w(s.memory,s.observe,0xd3e3b,gp[esp]+12,4,mode);
        }
    }

    template<Word site> bool accepted() {
        at(site); flags.minus(gp[eax],1,4);
        at(site+3); if (flags.zf) return true;
        at(site+5); flags.minus(gp[eax],2,4);
        at(site+8); if (flags.zf) return true;
        at(site+10); flags.minus(gp[eax],3,4);
        at(site+13); return flags.zf;
    }

    // A first miss ends the query. A miss on the optional second pass
    // retains the first success and proceeds to the object-specific test.
    bool sample_scene(Child sample) {
        gp[edx]=read(0xd3e3f,gp[esp]+0x1c);
        push(0xd3e43,0);
        push(0xd3e45,gp[edx]);
        push(0xd3e46,gp[ebp]);
        at(0xd3e47); gp[ebx]=gp[eax]+0x30;
        gp[eax]=read(0xd3e4a,gp[esp]+0x18);
        push(0xd3e4e,gp[edi]);
        push(0xd3e4f,gp[eax]);
        push(0xd3e50,0xd3e55); sample(s);
        if (!accepted<0xd3e55>()) return false;
        gp[ecx]=read(0xd3e68,gp[esp]+12);
        at(0xd3e6c); flags.logic(gp[ecx]&1,1);
        store(0xd3e6f,gp[esp]+0x18,1,1);
        at(0xd3e74);
        if (!flags.zf) {
            gp[edx]=read(0xd3e76,gp[esp]+0x1c);
            push(0xd3e7a,0);
            push(0xd3e7c,gp[edx]);
            push(0xd3e7d,gp[ebp]);
            at(0xd3e7e); gp[ecx]=flags.logic(gp[ecx]&0xfffffffeu,4);
            push(0xd3e81,gp[edi]);
            push(0xd3e82,gp[ecx]);
            push(0xd3e83,0xd3e88); sample(s);
            if (!accepted<0xd3e88>()) return true;
            store(0xd3e97,gp[esp]+0x18,1,1);
        }
        at(0xd3e9c); flags.minus(gp[eax],3,4);
        at(0xd3e9f); return !flags.zf;
    }

    // Types 1 and 12 look up the definition again after sampling. The
    // saved definition determines the type, even if the row has changed.
    bool supplemental(Child object_flag) {
        gp[eax]=read(0xd3ea5,gp[esp]+16);
        s.set(eax,read(0xd3ea9,gp[eax],2),2);
        at(0xd3eac); flags.minus(gp[eax]&0xffff,1,2);
        at(0xd3eb0);
        if (flags.zf) {
            gp[ecx]=read(0xd3eb2,0x4ecbd0);
            gp[edx]=read(0xd3eb8,gp[ecx]+0x44);
            gp[eax]=read(0xd3ebb,gp[edx]+gp[esi]+8);
            gp[ecx]=read(0xd3ebf,gp[eax]);
            gp[edx]=read(0xd3ec1,0x4f0414);
            at(0xd3ec7); gp[ecx]=flags.logic(gp[ecx]&0xffff,4);
            at(0xd3ecd); gp[ecx]=flags.shift(gp[ecx],4,4);
            gp[eax]=read(0xd3ed0,gp[ecx]+gp[edx]+8);
            s.set(ecx,read(0xd3ed4,gp[eax]+0x1f0,1),1);
            register_block(s,[&](auto step) {
                step(0xd3eda); gp[edx]=1;
                step(0xd3edf); gp[edx]=flags.shift(gp[edx],gp[ecx]&255,4);
                step(0xd3ee1); flags.logic(gp[edx]&0x28,1);
                step(0xd3ee4);
            });
        } else {
            at(0xd3ee6); flags.logic(gp[eax]&0xffff,2);
            at(0xd3ee9);
            if (flags.zf) {
                at(0xd3eeb); gp[eax]=gp[edi];
                push(0xd3eed,0xd3ef2); object_flag(s);
                at(0xd3ef2); flags.minus(gp[eax],2,4);
                at(0xd3ef5); if (!flags.zf) return false;
                at(0xd3ef7); return true;
            }
            at(0xd3ef9); flags.minus(gp[eax]&0xffff,12,2);
            at(0xd3efd); if (!flags.zf) return false;
            gp[eax]=read(0xd3eff,0x4ecbd0);
            gp[ecx]=read(0xd3f04,gp[eax]+0x44);
            gp[edx]=read(0xd3f07,gp[ecx]+gp[esi]+8);
            gp[eax]=read(0xd3f0b,gp[edx]);
            gp[ecx]=read(0xd3f0d,0x4f0414);
            at(0xd3f13); gp[eax]=flags.logic(gp[eax]&0xffff,4);
            at(0xd3f18); gp[eax]=flags.shift(gp[eax],4,4);
            gp[edx]=read(0xd3f1b,gp[eax]+gp[ecx]+8);
            gp[eax]=read(0xd3f1f,gp[edx]+0xd4);
            at(0xd3f25); gp[eax]=flags.right(gp[eax],4,4,false);
            at(0xd3f28); flags.logic(gp[eax]&1,1);
        }
        at(0xd3f2a); return !flags.zf;
    }

    void sample_object(Child sample) {
        gp[ecx]=read(0xd3f2c,gp[esp]+0x1c);
        push(0xd3f30,gp[ecx]);
        push(0xd3f31,gp[ebx]);
        push(0xd3f32,gp[edi]);
        push(0xd3f33,0xd3f38); sample(s);
        at(0xd3f38); flags.minus(gp[eax],1,4);
        at(0xd3f3b);
        if (!flags.zf) {
            at(0xd3f3d); flags.minus(gp[eax],2,4);
            at(0xd3f40);
            if (!flags.zf) {
                at(0xd3f42); flags.minus(gp[eax],3,4);
                store(0xd3f45,gp[esp]+0x18,1,0);
                at(0xd3f4a); if (!flags.zf) return;
            }
        }
        store(0xd3f4c,gp[esp]+0x18,1,1);
    }

    void query(Child scene_sample,Child object_flag,Child object_sample) {
        if (scene_matches()) {
            resolve_object();
            if (sample_scene(scene_sample) && supplemental(object_flag))
                sample_object(object_sample);
            pop(0xd3f51,esi);
            pop(0xd3f52,ebx);
        }
        s.set(ecx,read(0xd3f53,gp[esp]+16,1),1);
        at(0xd3f57); gp[eax]=flags.logic(0,4);
        at(0xd3f59); flags.logic(gp[ecx]&255,1);
        at(0xd3f5b); s.set(eax,flags.zf,1);
        pop(0xd3f5e,ebp);
        at(0xd3f5f); gp[esp]=flags.plus(gp[esp],8,4);
        finish(0xd3f62,8);
    }
};
} // namespace halo2::native_model_bitmap
