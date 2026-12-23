#pragma once
#include "physics/runtime/native_tu15_frame_geometry_read.hpp"

#include "rendering/models/native_tu15_model_bitmap.hpp"

namespace halo2::native_model_bitmap {

// TU1.5 130EB0 in the shadow-frame provider. Reserve geometry-cache pages,
// bind a tracking row and submit the read through the World I/O owner.
template<class State> struct LightmapOwner : Frame<State,0> {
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
    using Dispatch=typename Bitmap<State>::Dispatch;

    // AL short-circuits the second argument's byte read. The cache
    // receives mode 5 when both bytes are zero, otherwise mode 1.
    unsigned long long *priority_reads{};

    bool reserve(Child allocate) {
        at(0x130eb0); flags.logic(gp[eax]&255,1);
        native_frame_geometry::Acquisition inputs{};
        bool handed=native_frame_geometry::initial(s,inputs);
        const auto save=[&](Word pc,Word value) {
            at(pc);
            if (handed && s.memory.try_callback_free_write(gp[esp]-4,std::as_bytes(std::span(&value,1)))) {
                gp[esp]-=4;
                return;
            }
            // No store escaped a refusal. Keep this PUSH and every
            // following input on the checked instruction path.
            handed=false;
            s.push(pc,value);
        };
        save(0x130eb2,gp[ebx]);
        save(0x130eb3,gp[ebp]);
        priority_reads=nullptr;
        if (handed && inputs.stats) {
            ++inputs.stats->direct;
            inputs.stats->fields += flags.zf ? 2 : 1;
            priority_reads=&inputs.stats->reloads;
        }
        if (handed) { at(0x130eb4); gp[ebp]=inputs.descriptor; }
        else gp[ebp]=read(0x130eb4,gp[esp]+12);
        at(0x130eb8);
        if (flags.zf) {
            if (handed) { at(0x130eba); s.set(eax,inputs.selective,1); }
            else s.set(eax,read(0x130eba,gp[esp]+16,1),1);
            at(0x130ebe); flags.logic(gp[eax]&255,1);
            at(0x130ec0);
        }
        if (flags.zf) {
            at(0x130ec2); s.set(ecx,flags.logic(0,1),1);
            at(0x130ec4);
        } else {
            at(0x130ec6); s.set(ecx,1,1);
        }
        gp[eax]=read(0x130ec8,gp[ebp]+4);
        register_block(s,[&](auto step) {
            step(0x130ecb); gp[edx]=flags.logic(0,4);
            step(0x130ecd); flags.logic(gp[ecx]&255,1);
            step(0x130ecf); s.set(edx,flags.zf,1);
            step(0x130ed2); gp[edx]=1+4*gp[edx];
        });
        push(0x130ed9,gp[edx]);
        push(0x130eda,gp[eax]);
        gp[eax]=read(0x130edb,0x4f2d6c);
        push(0x130ee0,gp[eax]);
        push(0x130ee1,0x130ee6); allocate(s);
        at(0x130ee6); gp[ebx]=gp[eax];
        at(0x130ee8); flags.minus(gp[ebx],0xffffffffu,4);
        at(0x130eeb); return !flags.zf;
    }

    // Resolve the reserved page's byte address from the current cache.
    // 16E770 receives the full page handle and the tracking pool in EDX.
    // Its returned low word indexes the 12-byte row even on a -1 return.
    void bind_row(Child allocate_row) {
        gp[ecx]=read(0x130ef1,0x4f2d6c);
        gp[edx]=read(0x130ef7,gp[ecx]+0x64);
        gp[edx]=read(0x130efa,gp[edx]+0x44);
        gp[ecx]=read(0x130efd,gp[ecx]+0x34);
        at(0x130f00); gp[eax]=flags.logic(gp[eax]&0xffff,4);
        at(0x130f05); gp[eax]*=3;
        push(0x130f08,gp[esi]);
        push(0x130f09,gp[edi]);
        gp[edi]=read(0x130f0a,gp[edx]+8*gp[eax]+8);
        gp[eax]=read(0x130f0e,0x4f2d64);
        gp[edx]=read(0x130f13,0x4f2d5c);
        at(0x130f19); gp[edi]=flags.shift(gp[edi],gp[ecx]&255,4);
        at(0x130f1b); gp[edi]=flags.plus(gp[edi],gp[eax],4);
        at(0x130f1d); gp[eax]=gp[ebx];
        push(0x130f1f,0x130f24); allocate_row(s);
        gp[ecx]=read(0x130f24,gp[edx]+0x44);
        at(0x130f27); gp[eax]=flags.logic(gp[eax]&0xffff,4);
        at(0x130f2c); gp[eax]*=3;
        at(0x130f2f); gp[esi]=gp[ecx]+4*gp[eax];
        store(0x130f32,gp[esi]+8,4,gp[ebp]);
        store(0x130f35,gp[ebp]+0x20,4,gp[ebx]);
        gp[edx]=read(0x130f38,gp[esi]+8);
        store(0x130f3b,gp[edx]+0x1e,1,0);
    }

    void submit_read(Dispatch dispatch) {
        // Round to 512-byte sectors with the original 32-bit overflow and
        // flag behavior. The descriptor may have changed since allocation.
        gp[eax]=read(0x130f3f,gp[ebp]+4);
        at(0x130f42); flags.logic(gp[eax]&0x1ff,4);
        at(0x130f47);
        if (!flags.zf) {
            at(0x130f49); gp[eax]=flags.logic(gp[eax]|0x1ff,4);
            at(0x130f4e); gp[eax]=flags.increment(gp[eax],4,false);
        }
        gp[edx]=read(0x130f4f,gp[ebp]+0x18);
        // 13FE50 and 16E770 can both change the physical priority word.
        gp[ebx]=read(0x130f52,gp[esp]+0x1c);
        if (priority_reads) ++*priority_reads;
        gp[ecx]=read(0x130f56,gp[ebp]);
        if (!native_frame_geometry::try_submit(s, {gp[ebp], gp[esi], gp[ecx], gp[eax], gp[edi], gp[ebx]}, gp[edx])) {
            push(0x130f59,gp[ebx]);
            push(0x130f5a,4);
            store(0x130f5c,gp[esp]+0x20,4,gp[edx]);
            at(0x130f60); gp[edx]=gp[esi]+2;
            push(0x130f63,gp[edx]);
            push(0x130f64,0);
            push(0x130f66,gp[edi]);
            push(0x130f67,gp[eax]);
            this->call(0x130f68,0x130f6d,0x1a3b70,dispatch);
        }
        pop(0x130f6d,edi);
        store(0x130f6e,gp[esi]+4,4,gp[eax]);
        store(0x130f71,gp[esi]+3,1,gp[ebx]&255);
        pop(0x130f74,esi);
    }

    void resolve(Dispatch dispatch,Child allocate,Child allocate_row) {
        if (!reserve(allocate)) {
            pop(0x130f7c,ebp);
            at(0x130f7d); s.set(eax,flags.logic(0,1),1);
            pop(0x130f7f,ebx);
            return finish(0x130f80,12);
        }
        bind_row(allocate_row);
        submit_read(dispatch);
        pop(0x130f75,ebp);
        at(0x130f76); s.set(eax,1,1);
        pop(0x130f78,ebx);
        finish(0x130f79,12);
    }
};
} // namespace halo2::native_model_bitmap
