#pragma once

#include "physics/runtime/native_tu15_observed_contact_frame.hpp"
#include "physics/vehicles/physics_vehicle_motion_math_internal.hpp"

namespace halo2::native_vehicle_remainder {
using namespace physics_vehicle_motion_math_detail;
using native_tu15_contact::Frame;
using native_tu15_contact::Word;
enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };

// Both executable images report Map Pack instruction and store sites.
// Values within the source stack, function pointers and global operands
// belong to the selected image. Classification stays with 32E35B/331ECB.
struct Remainder : Frame<MathState,0> {
    using Child=void (*)(MathState&);
    using Dispatch=void (*)(MathState&,Word,Word,bool);
    decltype(WorldState::fp)& fp=s.fp;

    Word address(Word pack, Word update) const {
        return s.image==SourcePhysicsContactImage::MapPack11 ? pack : update;
    }
    Word local(Word offset) const { return gp[ebp]-offset; }
    void exchange(Word site) {
        at(site);
        std::swap(fp.st(0),fp.st(1));
        fp.status&=~0x200u;
    }
    void keep_result(Word site) {
        at(site); fp.st(1)=fp.st(0); fp.pop();
    }
    void save_double(Word site,Word offset) {
        at(site); w(s.memory,s.observe,site,local(offset),8,double_word(fp.st(0)));
    }
    void status_flags(Word site) {
        at(site);
        const auto high=s.reg(eax,1,8);
        flags.cf=high&1u;
        flags.pf=high&4u;
        flags.af=high&16u;
        flags.zf=high&64u;
        flags.sf=high&128u;
    }
    void extend_byte(Word site) {
        at(site); gp[eax]=Word(std::bit_cast<std::int8_t>(std::uint8_t(gp[eax])));
    }

    void start(Child begin) {
        at(0x37a15a); gp[edx]=address(0x4875bc,0x48c8cc);
        at(0x37a15f); begin(s);
    }

    // FPREM may need several reductions. Store the status and test C2 on
    // every pass, including the last, before removing the denominator.
    void reduce() {
        exchange(0x37a164);
        do {
            at(0x37a166); s.remainder();
            at(0x37a168);
            at(0x37a169); s.set(eax,fp.word(),2,0);
            at(0x37a16b);
            status_flags(0x37a16c);
            at(0x37a16d);
        } while (flags.pf);
        keep_result(0x37a16f);
        finish(0x37a171,0);
    }

    void evaluate(Child classify, Child complete) {
        push(0x3799bc,gp[ebp]);
        at(0x3799bd); gp[ebp]=gp[esp];
        at(0x3799bf); gp[esp]=flags.plus(gp[esp],0xfffffd30u,4);
        push(0x3799c5,gp[ebx]);
        at(0x3799c6);
        at(0x3799c7); w(s.memory,s.observe,0x3799c7,local(0xa4),2,control_word());
        at(0x3799cd);
        flags.minus(read(0x3799ce,address(0x469c10,0x46ecd0)),0,4);
        at(0x3799d5);
        if (flags.zf) {
            exchange(0x3799eb);
            save_double(0x3799ed,0x86);
            exchange(0x3799f3);
            save_double(0x3799f5,0x7e);
            at(0x3799f8);
        }
        push(0x3799d7,address(0x3799dc,0x37d48c)); classify(s);
        const auto options=read(0x3799dc,local(0x2c8),1);
        w(s.memory,s.observe,0x3799dc,local(0x2c8),1,flags.logic(options|3,1));
        push(0x3799e3,address(0x3799e8,0x37d498)); complete(s);
        pop(0x3799e8,ebx);
        at(0x3799e9); gp[esp]=gp[ebp]; gp[ebp]=s.pop();
        finish(0x3799ea,0);
    }

    // The two range checks shift the result by +/-1536 before checking
    // the double-precision limits. The final multiply by zero or infinity
    // is a source operation and carries its own observable memory access.
    long double constant(Word site,Word pack) {
        at(site);
        return extended_double(read_double_word(s.memory,address(pack,pack+0x3a80)));
    }
    void scale_result(Word base,Word exponent,Word limit) {
        fp.push(constant(base,exponent));
        exchange(base+6);
        at(base+8); s.scale();
        keep_result(base+10);
        at(base+12); fp.push(fp.st(0));
        at(base+14); fp.st(0)=std::fabs(fp.st(0));
        fp.comparison(constant(base+16,limit),1);
        at(base+22);
        at(base+23); s.set(eax,fp.word(),2,0);
        status_flags(base+25);
        at(base+26);
    }
    void underflow() {
        store(0x379b11,local(0x8e),4,4);
        scale_result(0x379b1b,0x444bcc,0x444bbc);
        if (flags.cf) {
            const auto zero=constant(0x379b37,0x444bdc);
            fp.st(0)=mul(fp.st(0),zero);
            at(0x379b3d);
        }
    }
    void overflow() {
        store(0x379b3f,local(0x8e),4,3);
        scale_result(0x379b49,0x444bc4,0x444bb4);
        if (!flags.cf && !flags.zf) {
            const auto infinity=constant(0x379b65,0x444bd4);
            fp.st(0)=mul(fp.st(0),infinity);
        }
    }
    void test16(Word site,Word mask) {
        at(site); s.set(eax,flags.logic(s.reg(eax,2,0)&mask,2),2,0);
    }
    bool precision_error() {
        s.set(eax,read(0x379ab9,local(0xa4),2),2,0);
        test16(0x379ac0,0x20);
        at(0x379ac4);
        if (!flags.zf) return false;
        at(0x379ac6);
        at(0x379ac7); s.set(eax,fp.word(),2,0);
        test16(0x379ac9,0x20);
        at(0x379acd);
        if (flags.zf) return false;
        store(0x379acf,local(0x8e),4,8);
        at(0x379ad9);
        return true;
    }

    bool adjust() {
        flags.minus(read(0x379a86,address(0x4881f4,0x48d4f4)),0,4);
        at(0x379a8d);
        if (!flags.zf) return false;
        save_double(0x379a8f,0x2d0);
        s.set(eax,read(0x379a95,local(0x90),1),1,0);
        at(0x379a9b); s.set(eax,flags.logic(s.reg(eax,1,0),1),1,0);
        at(0x379a9d);
        if (flags.zf) return precision_error();
        at(0x379a9f); flags.minus(s.reg(eax,1,0),0xff,1);
        at(0x379aa1);
        if (flags.zf) {
            s.set(eax,read(0x379afe,local(0x2ca),2),2,0);
            test16(0x379b05,0x7ff0);
            at(0x379b09); flags.minus(s.reg(eax,2,0),0x7ff0,2);
            at(0x379b0d);
            if (flags.zf) { overflow(); return true; }
            at(0x379b0f);
            return precision_error();
        }
        at(0x379aa3); flags.minus(s.reg(eax,1,0),0xfe,1);
        at(0x379aa5);
        if (flags.zf) {
            s.set(eax,read(0x379ae6,local(0x2ca),2),2,0);
            test16(0x379aed,0x7ff0);
            at(0x379af1); s.set(eax,flags.logic(s.reg(eax,2,0),2),2,0);
            at(0x379af4);
            if (flags.zf) { underflow(); return true; }
            at(0x379af6); flags.minus(s.reg(eax,2,0),0x7ff0,2);
            at(0x379afa);
            if (flags.zf) { overflow(); return true; }
            at(0x379afc);
            return precision_error();
        }
        at(0x379aa7); s.set(eax,flags.logic(s.reg(eax,1,0),1),1,0);
        at(0x379aa9);
        if (flags.zf) return false;
        extend_byte(0x379aab);
        store(0x379aae,local(0x8e),4,gp[eax]);
        at(0x379ab4);
        return true;
    }

    // MOVSD is two separate four-byte stores per argument. Observers
    // can reject either half or change memory before the next read.
    void move_word(Word site) {
        const auto value=read(site,gp[esi]);
        w(s.memory,s.observe,site,gp[edi],4,value);
        const Word delta=(s.other_flags&1024u) ? 0xfffffffcu : 4u;
        gp[esi]+=delta;
        gp[edi]+=delta;
    }
    void copy_inputs() {
        at(0x379b83); s.other_flags&=~1024u;
        at(0x379b84); gp[esi]=gp[ebp]+8;
        at(0x379b87); gp[edi]=local(0x86);
        move_word(0x379b8d);
        move_word(0x379b8e);
        flags.minus(read(0x379b8f,gp[ebx]+12,1),1,1);
        at(0x379b93);
        if (!flags.zf) {
            at(0x379b95); gp[esi]=gp[ebp]+16;
            at(0x379b98); gp[edi]=local(0x7e);
            move_word(0x379b9b);
            move_word(0x379b9c);
        }
    }

    void report(Dispatch dispatch) {
        push(0x379b6b,gp[esi]);
        push(0x379b6c,gp[edi]);
        gp[ebx]=read(0x379b6d,local(0x94));
        at(0x379b73); gp[ebx]=flags.increment(gp[ebx],4,false);
        store(0x379b74,local(0x8a),4,gp[ebx]);
        flags.logic(read(0x379b7a,local(0x2c8),1)&1,1);
        at(0x379b81);
        if (flags.zf) copy_inputs();
        save_double(0x379b9d,0x76); fp.pop();
        at(0x379ba0); gp[eax]=local(0x8e);
        at(0x379ba6); gp[ebx]=local(0xa4);
        push(0x379bac,gp[ebx]);
        push(0x379bad,gp[eax]);
        gp[ebx]=read(0x379bae,local(0x94));
        s.set(eax,read(0x379bb4,gp[ebx]+14,1),1,0);
        extend_byte(0x379bb7);
        push(0x379bba,gp[eax]);
        push(0x379bbb,address(0x379bc0,0x37d670));
        dispatch(s,address(0x32f980,0x3334f0),0x379bbb,false);
        at(0x379bc0); gp[esp]=flags.plus(gp[esp],12,4);
        pop(0x379bc3,edi);
        pop(0x379bc4,esi);
        at(0x379bc5);
        fp.push(extended_double(read_double_word(s.memory,local(0x76))));
        at(0x379bc8);
    }

    void complete(Dispatch dispatch) {
        if (adjust()) report(dispatch);
        load_control_word(std::uint16_t(read(0x379ade,local(0xa4),2)));
        at(0x379ae4);
        finish(0x379ae5,0);
    }
};
} // namespace halo2::native_vehicle_remainder
