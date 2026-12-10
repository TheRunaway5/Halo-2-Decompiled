#pragma once

#include "audio/native_tu15_sound_pcm_stereo_render.hpp"

namespace halo2::native_tu15_sound::pcm_scalar_render {
using source_eligibility::Call;
using source_eligibility::compare_flags;
using source_eligibility::logic_flags;
using source_eligibility::low16;
using pcm_bits::signed_word;
using pcm_fft::write_operand;
using pcm_stereo_render::saturate;
using pcm_stereo_render::signed_shift;

// FNSAVE's 32-bit environment and logical ST(0)..ST(7) slots. Save only
// x87 here so the borrowed execution state leaves the host's SSE untouched.
struct X87Image {
    std::array<std::uint32_t,7> environment{};
    std::array<std::array<std::byte,10>,8> stack{};
};
static_assert(offsetof(X87Image,stack)==28 && sizeof(X87Image)==108);

inline unsigned x87_tag(const std::array<std::byte,10> &bytes) {
    std::uint64_t significand;
    std::uint16_t exponent;
    std::memcpy(&significand,bytes.data(),8);
    std::memcpy(&exponent,bytes.data()+8,2);
    exponent&=0x7fffu;
    if(!exponent && !significand)return 1u;
    return exponent && exponent!=0x7fffu && (significand>>63u)?0u:2u;
}

struct ScalarFloat {
    explicit ScalarFloat(Abi &abi,FP fp):abi_(abi),control_(abi.floating_point.value_or(fp)) {
        if((control_.x87_control_word&0x3fu)!=0x3fu || (control_.mxcsr&0x1f80u)!=0x1f80u)
            throw FormatError("WMA scalar renderer requires masked floating-point exceptions");
        const auto top=(abi.x87_status>>11u)&7u;
        auto &env=source_.environment;
        env[0]=0xffff0000u|control_.x87_control_word;
        env[1]=0xffff0000u|abi.x87_status;
        env[2]=0xffffffffu;
        if(abi.active_mmx) {
            if(top || abi.x87_depth || abi.active_mmx->known_mask!=0xffu)
                throw FormatError("WMA scalar renderer lacks the original MMX alias");
            source_.stack=abi.active_mmx->physical;
            env[2]=0xffff0000u;
        } else {
            if(abi.x87_depth>8u)throw FormatError("WMA scalar renderer received invalid x87 depth");
            for(unsigned i=0;i<abi.x87_depth;++i) {
                auto &bytes=source_.stack[i];
                std::memcpy(bytes.data(),&abi.x87[i],10u);
                const auto shift=((top+i)&7u)*2u;
                env[2]=(env[2]&~(3u<<shift))|(x87_tag(bytes)<<shift);
            }
        }
    }

    struct Sample {float spill;std::uint32_t integer;};
    Sample overlap(float coefficient,float gain,std::int32_t history,bool reverse) {
        X87Image host;
        Sample result;
        // The first x87 load after the stereo downgrade can fault against
        // physical MMX tags. Keep the actual load order in both directions.
        asm volatile(
            "fnsave %[host]; frstor %[source];"
            "test %[reverse],%[reverse]; jnz 1f;"
            "flds %[gain]; fchs; fmuls %[coefficient]; fiaddl %[history]; jmp 2f;"
            "1: fildl %[history]; flds %[gain]; fmuls %[coefficient]; faddp %%st,%%st(1);"
            "2: fstps %[spill]; flds %[spill]; fistpl %[integer];"
            "fnsave %[source]; frstor %[host]"
            :[host]"=&m"(host),[source]"+m"(source_),[spill]"=&m"(result.spill),[integer]"=&m"(result.integer)
            :[coefficient]"m"(coefficient),[gain]"m"(gain),[history]"m"(history),[reverse]"r"(unsigned(reverse))
            :"memory","cc");
        used_=true;
        return result;
    }

    struct Rotation {float gain,input,previous;};
    Rotation rotate(float gain,float input,float addend,float previous,float step) {
        X87Image host;
        Rotation result;
        asm volatile(
            "fnsave %[host]; frstor %[source];"
            "flds %[input]; flds %[step]; fmul %%st(1),%%st; fadds %[addend];"
            "flds %[step]; fmuls %[gain]; fsubrs %[previous];"
            "fld %%st(1); fstps %[next_gain]; fld %%st(2); fstps %[next_previous];"
            "fsts %[next_input]; fstp %%st(0); fstp %%st(0); fstp %%st(0);"
            "fnsave %[source]; frstor %[host]"
            :[host]"=&m"(host),[source]"+m"(source_),[next_gain]"=&m"(result.gain),
             [next_input]"=&m"(result.input),[next_previous]"=&m"(result.previous)
            :[gain]"m"(gain),[input]"m"(input),[addend]"m"(addend),[previous]"m"(previous),[step]"m"(step)
            :"memory");
        return result;
    }

    std::uint32_t tail(float coefficient) {
        X87Image host;
        std::uint32_t result;
        asm volatile(
            "fnsave %[host]; frstor %[source]; flds %[coefficient]; fistpl %[result];"
            "fnsave %[source]; frstor %[host]"
            :[host]"=&m"(host),[source]"+m"(source_),[result]"=&m"(result)
            :[coefficient]"m"(coefficient):"memory");
        used_=true;
        return result;
    }

    void finish() {
        if(!used_)return;
        abi_.active_mmx.reset();
        abi_.x87_status=std::uint16_t(source_.environment[1]);
        const auto top=(abi_.x87_status>>11u)&7u, tags=source_.environment[2];
        abi_.x87_depth=0;
        for(unsigned i=0;i<8u;++i) {
            const auto tag=(tags>>(((top+i)&7u)*2u))&3u;
            if(tag==3u)continue;
            if(abi_.x87_depth!=i)throw FormatError("WMA scalar renderer returned sparse x87 tags");
            std::memcpy(&abi_.x87[i],source_.stack[i].data(),10u);
            ++abi_.x87_depth;
        }
        abi_.floating_point=control_;
    }

private:
    Abi &abi_;
    FP control_;
    X87Image source_{};
    bool used_{};
};

struct ChannelRender {
    Call &c;
    std::uint32_t row,count,channels,output,history,coefficient,position,stop;
    float gain,input,addend,previous,step;
    std::uint32_t bit_pointer{},sign_word{},available_bits{};
    bool rotated{};

    std::uint32_t frame() const {return c.abi.gp[5];}

    void local(std::uint32_t site,unsigned offset,std::uint32_t value) {
        store(c.memory,c.observe,site,frame()-offset,value);
    }

    void open_sign_word() {
        auto &m=c.memory;
        const auto offset=signed_shift(signed_shift(history-u32(m,row+0x40u),1u),channels-1u);
        auto &esp=c.abi.gp[4];
        c.push(0x395c53u,16u);
        available_bits=u32(m,esp)-(offset&15u);c.pop();
        bit_pointer=u32(m,row+0x44u)+((offset+15u)>>4u)*2u;
        store(m,c.observe,0x395c67u,frame()+16u,bit_pointer);
        if(available_bits==16u) {
            sign_word=s16(m,bit_pointer);bit_pointer+=2u;
            store(m,c.observe,0x395c71u,frame()+16u,bit_pointer);
        } else sign_word=s16(m,bit_pointer-2u);
        store(m,c.observe,0x395c7au,frame()+12u,sign_word);
    }

    unsigned frames_to(std::uint32_t limit) const {
        const auto end=std::min(signed_word(limit),signed_word(stop));
        return signed_word(position)<end?std::uint32_t(end)-position:0u;
    }

    void overlap(ScalarFloat &floating,std::uint32_t limit,bool reverse) {
        const auto frames=frames_to(limit);
        if(!frames)return;
        auto &m=c.memory;
        const auto ebp=frame(), stride=2u*channels;
        position+=frames;rotated=true;
        local(reverse?0x395d75u:0x395c9bu,0x28u,1u);
        store(m,c.observe,reverse?0x395d7cu:0x395ca2u,ebp+8u,position);
        local(reverse?0x395d7fu:0x395ca5u,0x2cu,frames);
        for(unsigned remaining=frames;remaining;--remaining) {
            if(!available_bits) {
                sign_word=s16(m,bit_pointer);bit_pointer+=2u;
                store(m,c.observe,reverse?0x395d8cu:0x395cb2u,ebp+16u,bit_pointer);
                c.push(reverse?0x395d90u:0x395cb6u,16u);
                store(m,c.observe,reverse?0x395d92u:0x395cb8u,ebp+12u,sign_word);
                available_bits=c.pop();
            }
            const auto signed_sample=signed_word(u16(m,history)|((sign_word&0x8000u)?0xffff0000u:0u));
            auto cursor=coefficient;
            if(reverse) {
                coefficient-=4u;cursor=coefficient;
                local(0x395da8u,4u,coefficient);
            }
            sign_word<<=1u;--available_bits;
            store(m,c.observe,reverse?0x395dacu:0x395cd0u,ebp+12u,sign_word);
            if(!reverse) {
                coefficient+=4u;local(0x395cd3u,4u,coefficient);
            }
            store(m,c.observe,reverse?0x395db9u:0x395ce6u,ebp+20u,std::uint32_t(signed_sample));
            const auto sample=floating.overlap(f32(m,cursor),gain,signed_sample,reverse);
            write_operand(c,reverse?0x395dc7u:0x395cedu,ebp+20u,sample.spill);
            local(reverse?0x395dcdu:0x395cf3u,0x3cu,sample.integer);
            store16(m,c.observe,reverse?0x395df0u:0x395d16u,output,saturate(sample.integer));
            history+=stride;output+=stride;
            local(reverse?0x395dfau:0x395d20u,16u,history);
            local(reverse?0x395dfdu:0x395d23u,12u,output);
            store16(m,c.observe,reverse?0x395e03u:0x395d29u,count,u16(m,count)+1u);
            local(reverse?0x395e06u:0x395d2cu,0x2cu,remaining-1u);
            const auto next=floating.rotate(gain,input,addend,previous,step);
            write_operand(c,reverse?0x395e0fu:0x395d35u,ebp-0x18u,gain);
            write_operand(c,reverse?0x395e1au:0x395d40u,ebp-8u,next.gain);
            write_operand(c,reverse?0x395e1fu:0x395d45u,ebp-0x1cu,next.previous);
            write_operand(c,reverse?0x395e22u:0x395d48u,ebp-0x14u,next.input);
            addend=gain;gain=next.gain;previous=next.previous;input=next.input;
        }
    }

    void tail(ScalarFloat &floating,std::uint32_t limit) {
        const auto frames=frames_to(limit);
        if(!frames)return;
        const auto stride=2u*channels;
        position+=frames;
        store(c.memory,c.observe,0x395e4fu,frame()+8u,position);
        local(0x395e52u,0x2cu,frames);
        local(0x395e55u,0x34u,stride);
        for(unsigned remaining=frames;remaining;--remaining) {
            coefficient-=4u;local(0x395e5du,4u,coefficient);
            const auto sample=f32(c.memory,coefficient);
            write_operand(c,0x395e66u,frame()+20u,sample);
            const auto integer=floating.tail(sample);
            local(0x395e6cu,0x3cu,integer);
            store16(c.memory,c.observe,0x395e86u,output,saturate(integer));
            output+=stride;
            store16(c.memory,c.observe,0x395e8cu,count,u16(c.memory,count)+1u);
            local(0x395e8fu,0x2cu,remaining-1u);
        }
    }

    void finish() {
        auto &m=c.memory;
        auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
        ecx=available_bits;
        if(available_bits) {
            ecx=bit_pointer;
            store16(m,c.observe,0x395ea2u,bit_pointer-2u,sign_word);
        }
        if(rotated) {
            write_operand(c,0x395eafu,row+0x4cu,gain);
            write_operand(c,0x395eb5u,row+0x50u,input);
            write_operand(c,0x395ebbu,row+0x54u,addend);
            write_operand(c,0x395ec1u,row+0x58u,previous);
        }
        store(m,c.observe,0x395ec7u,row+0x3cu,coefficient);
        store16(m,c.observe,0x395eceu,row+0x38u,position);
        store(m,c.observe,0x395ed5u,row+0x48u,history);
        eax=0;edx=row;logic_flags(c.abi,eax,4u);
    }
};

// 395BD0 renders one lane of the interleaved output, keeping its own sign
// word, history cursor and overlap recurrence across partial requests.
inline void channel(M &memory,Abi &abi,FP fp,const O &observe,const Services &services) {
    Call c{memory,abi,observe,services};
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=abi.gp;
    c.push(0x395bd0u,ebp);ebp=esp;esp-=0x3cu;
    c.push(0x395bd6u,ebx);c.push(0x395bd7u,esi);c.push(0x395bd8u,edi);
    const auto workspace=u32(memory,ebp+8u);
    const auto forward=u32(memory,workspace+0xa0u),reverse=u32(memory,workspace+0x390u),tail=u32(memory,workspace+0x394u);
    store(memory,observe,0x395be6u,ebp-0x28u,0u);
    store(memory,observe,0x395beau,ebp-0x2cu,forward);
    store(memory,observe,0x395bf9u,ebp-0x34u,tail);
    store(memory,observe,0x395bfcu,ebp-0x30u,reverse);
    const auto row=u32(memory,ebp+12u),output=u32(memory,ebp+16u),count=u32(memory,ebp+20u);
    const auto gain=f32(memory,row+0x4cu),input=f32(memory,row+0x50u),addend=f32(memory,row+0x54u);
    const auto previous=f32(memory,row+0x58u),step=f32(memory,row+0x5cu);
    write_operand(c,0x395c05u,ebp-8u,gain);
    write_operand(c,0x395c0bu,ebp-0x14u,input);
    write_operand(c,0x395c11u,ebp-0x18u,addend);
    write_operand(c,0x395c1bu,ebp-0x1cu,previous);
    write_operand(c,0x395c24u,ebp-0x20u,step);
    const auto position=s16(memory,row+0x38u),coefficient=u32(memory,row+0x3cu),history=u32(memory,row+0x48u);
    const auto channels=u16(memory,workspace+0x58u),stop=position+s16(memory,count);
    store(memory,observe,0x395c2au,ebp-4u,coefficient);
    store(memory,observe,0x395c30u,ebp-12u,output);
    store16(memory,observe,0x395c39u,count,0u);
    store(memory,observe,0x395c3du,ebp-16u,history);
    store(memory,observe,0x395c43u,ebp-0x24u,channels);
    store(memory,observe,0x395c4du,ebp+8u,position);
    ChannelRender renderer{c,row,count,channels,output,history,coefficient,position,stop,gain,input,addend,previous,step};
    renderer.open_sign_word();
    ScalarFloat floating(abi,fp);
    renderer.overlap(floating,forward,false);
    renderer.overlap(floating,reverse,true);
    renderer.tail(floating,tail);
    floating.finish();
    edi=c.pop();esi=c.pop();ebx=c.pop();
    renderer.finish();
    esp=ebp;ebp=c.pop();pop_return(memory,abi,20u);
}

// 396AEC advances the channel row and the destination lane independently.
inline void render_group(M &memory,Abi &abi,FP,const O &observe,const Services &services) {
    Call c{memory,abi,observe,services};
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=abi.gp;
    c.push(0x396aecu,ebp);ebp=esp;c.push(0x396aefu,ecx);
    c.push(0x396af0u,ebx);c.push(0x396af1u,esi);esi=u32(memory,ebp+8u);ebx=0;
    const auto channels=u16(memory,esi+0x58u);
    compare_flags(abi,channels,0u,2u);
    store(memory,observe,0x396afbu,ebp-4u,ebx);
    if(channels) {
        c.push(0x396b00u,edi);edi=u32(memory,ebp+12u);
        std::uint32_t index=0;
        do {
            c.push(0x396b04u,u32(memory,ebp+20u));eax=u32(memory,esi+0x3a0u);
            c.push(0x396b0du,u32(memory,ebp+16u));eax+=ebx;
            c.push(0x396b12u,edi);c.push(0x396b13u,eax);c.push(0x396b14u,esi);
            c.push(0x396b15u,0x396b1au);c.owner(0x396b15u,0x395bd0u,20u);
            store(memory,observe,0x396b1au,ebp-4u,++index);
            store(memory,observe,0x396b1du,ebp+8u,eax);
            eax=u16(memory,esi+0x58u);edi+=2u;ebx+=0x70u;compare_flags(abi,index,eax);
        }while(signed_word(index)<signed_word(eax));
        edi=c.pop();
    }
    eax=u32(memory,ebp+8u);
    esi=c.pop();ebx=c.pop();esp=ebp;ebp=c.pop();pop_return(memory,abi,16u);
}
} // namespace halo2::native_tu15_sound::pcm_scalar_render

namespace halo2::native_tu15_sound {
inline std::span<const Kernel> pcm_scalar_render_kernels() {
    static constexpr Kernel entries[]{
        {0x395bd0u,pcm_scalar_render::channel,{0xffu,0u,0xffu}},
        {0x396aecu,pcm_scalar_render::render_group,{0xffu,0u,0xffu},true},
    };
    return entries;
}
}
