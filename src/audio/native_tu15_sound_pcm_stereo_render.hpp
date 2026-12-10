#pragma once

#include "audio/native_tu15_sound_pcm_fft.hpp"
#include "audio/native_tu15_sound_pcm_bit_reservoir.hpp"

namespace halo2::native_tu15_sound::pcm_stereo_render {
using pcm_fft::read_operand;
using pcm_fft::write_operand;
using pcm_bits::signed_word;
using source_eligibility::Call;
using source_eligibility::compare_flags;
using source_eligibility::logic_flags;

inline std::uint32_t signed_shift(std::uint32_t word,std::uint32_t count) {
    return std::uint32_t(signed_word(word)>>(count&31u));
}

inline std::uint64_t convert_pair(__m128 samples) {
    std::uint64_t words;
    // CVTPS2PI rounds two lanes using MXCSR. Retain that operation and
    // leave the host's MMX file clear between logical register updates.
    asm volatile("cvtps2pi %1,%%mm0; movq %%mm0,%0; emms"
        :"=m"(words):"x"(samples):"mm0","st","st(1)","st(2)","st(3)","st(4)","st(5)","st(6)","st(7)");
    return words;
}

inline std::uint16_t saturate(std::uint32_t sample) {
    return std::uint16_t(std::clamp(signed_word(sample),-32768,32767));
}

inline std::uint64_t pack_samples(std::uint64_t a,std::uint64_t b) {
    return std::uint64_t(saturate(std::uint32_t(a))) |
        (std::uint64_t(saturate(std::uint32_t(a>>32u)))<<16u) |
        (std::uint64_t(saturate(std::uint32_t(b)))<<32u) |
        (std::uint64_t(saturate(std::uint32_t(b>>32u)))<<48u);
}

inline std::uint64_t reverse_interleave(std::uint64_t a,std::uint64_t b) {
    return std::uint64_t(saturate(std::uint32_t(a>>32u))) |
        (std::uint64_t(saturate(std::uint32_t(b>>32u)))<<16u) |
        (std::uint64_t(saturate(std::uint32_t(a)))<<32u) |
        (std::uint64_t(saturate(std::uint32_t(b)))<<48u);
}

inline std::uint64_t add_pair(std::uint64_t left,std::uint64_t right) {
    return std::uint32_t(left+right) |
        (std::uint64_t(std::uint32_t(left>>32u)+std::uint32_t(right>>32u))<<32u);
}

inline std::uint32_t sign_pair(std::uint32_t raw) {
    const auto low=(raw&0x8000u)?0xffffu:0u;
    const auto high=(raw&0x80000000u)?0xffff0000u:0u;
    return low|high;
}

inline std::uint64_t signed_history(std::uint32_t samples,std::uint32_t signs) {
    return (samples&0xffffu) | (std::uint64_t(signs&0xffffu)<<16u) |
        (std::uint64_t(samples>>16u)<<32u) | (std::uint64_t(signs&0xffff0000u)<<32u);
}

inline void leave_mmx(Abi &abi) {
    abi.active_mmx.reset();abi.x87_depth=0;abi.x87_status&=std::uint16_t(~0x3800u);
}

struct StereoRender {
    Call &c;
    std::uint32_t workspace,output,count;
    std::uint32_t left,right,bits_left,bits_right,history,gains,position,requested,channels;
    std::uint32_t left_word{},right_word{};
    std::array<std::uint64_t,8> mmx{};

    std::uint32_t frame() const {return c.abi.gp[5];}
    void local(std::uint32_t instruction,unsigned offset,std::uint32_t value) {
        store(c.memory,c.observe,instruction,frame()-offset,value);
    }

    void initial_bit_words(std::uint32_t row) {
        auto &m=c.memory;
        const auto start_left=signed_shift(signed_shift(history-u32(m,row+0x40u),1u),channels-1u);
        const auto start_right=signed_shift(signed_shift(history-u32(m,row+0xb0u)+2u,1u),channels-1u);
        c.push(0x398be6u,16u);
        bits_left=u32(m,row+0x44u)+((start_left+15u)>>4u)*2u;
        local(0x398bf1u,16u,bits_left);
        c.pop();
        local(0x398c01u,0x30u,16u-(start_left&15u));
        if(!(start_left&15u)) {
            left_word=u16(m,bits_left);bits_left+=2u;
            local(0x398c09u,16u,bits_left);
        } else left_word=u16(m,bits_left-2u);
        local(0x398c16u,0x1cu,left_word);
        bits_right=u32(m,row+0xb4u)+((start_right+15u)>>4u)*2u;
        local(0x398c41u,0x28u,bits_right);
        if(!(start_right&15u)) {
            right_word=u16(m,bits_right);bits_right+=2u;
            local(0x398c4bu,0x28u,bits_right);
        } else right_word=u16(m,bits_right-2u);
        local(0x398c5au,0x24u,right_word);
        c.abi.gp[0]=right_word;
    }

    std::uint32_t available(std::uint32_t limit) const {
        const auto end=std::min(signed_word(limit),signed_word(requested));
        return signed_word(position)<end?std::uint32_t(end)-position:0u;
    }

    void overlap_group(__m128 (&x)[5],bool reverse,std::uint32_t first_store,std::uint32_t second_store) {
        auto &m=c.memory;
        x[3]=read_operand<__m128>(m,gains);gains+=16u;
        if(reverse){left-=16u;right-=16u;}
        x[4]=read_operand<__m128>(m,left);x[2]=read_operand<__m128>(m,right);
        if(reverse) {
            x[4]=_mm_shuffle_ps(x[4],x[4],0x1b);x[2]=_mm_shuffle_ps(x[2],x[2],0x1b);
        } else {left+=16u;right+=16u;}
        auto mask=std::uint32_t(mmx[0]);
        mmx[5]=sign_pair(mask);
        mmx[6]=sign_pair(mask<<1u);
        mmx[7]=sign_pair(mask<<2u);
        mmx[2]=signed_history(u32(m,history),std::uint32_t(mmx[5]));
        mmx[4]=signed_history(u32(m,history+4u),std::uint32_t(mmx[6]));
        x[0]=pcm_fft::multiply(_mm_shuffle_ps(x[3],x[3],0x50),_mm_unpacklo_ps(x[4],x[2]));
        mmx[1]=add_pair(convert_pair(x[0]),mmx[2]);
        mmx[3]=add_pair(convert_pair(_mm_shuffle_ps(x[0],x[0],0x0e)),mmx[4]);
        mmx[1]=pack_samples(mmx[1],mmx[3]);
        write_operand(c,first_store,output,mmx[1]);
        mmx[5]=sign_pair(mask<<3u);
        mmx[0]=mask<<4u;
        mmx[2]=signed_history(u32(m,history+8u),std::uint32_t(mmx[7]));
        mmx[4]=signed_history(u32(m,history+12u),std::uint32_t(mmx[5]));
        x[1]=_mm_unpackhi_ps(x[4],x[2]);
        x[0]=pcm_fft::multiply(_mm_shuffle_ps(x[3],x[3],0xfa),x[1]);
        mmx[1]=add_pair(convert_pair(x[0]),mmx[2]);
        x[0]=_mm_shuffle_ps(x[0],x[0],0x0e);
        mmx[3]=add_pair(convert_pair(x[0]),mmx[4]);
        mmx[1]=pack_samples(mmx[1],mmx[3]);
        write_operand(c,second_store,output+8u,mmx[1]);
        output+=16u;history+=16u;
    }

    // Both overlap passes use the same sample arithmetic. The first walks
    // each channel's coefficients forward and the second reverses them.
    bool overlap(FP fp,std::uint32_t limit,bool reverse) {
        const auto frames=available(limit);
        if(!frames)return false;
        const auto blocks=frames>>4u;
        if(!blocks)throw FormatError("WMA stereo overlap has no full source block");
        const auto remain=frames&15u;
        const auto advanced=blocks*16u;
        local(reverse?0x398fdfu:0x398c7fu,0x3cu,remain);
        local(reverse?0x398fe4u:0x398c84u,reverse?0x40u:0x30u,blocks);
        const auto produced=advanced+(reverse?u16(c.memory,count):0u);
        position+=advanced;
        if(!reverse)local(0x398c8du,4u,position);
        store16(c.memory,c.observe,reverse?0x398feau:0x398c90u,count,produced);
        if(reverse)local(0x398ff0u,4u,position);
        Floating floating(c.abi,fp);
        __m128 x[5];
        for(unsigned i=0;i<5u;++i)x[i]=xmm(c.abi,i);
        constexpr std::array<std::uint32_t,8> forward{0x398d20u,0x398d52u,0x398dc7u,0x398dfau,
            0x398e6fu,0x398ea2u,0x398f17u,0x398f4au};
        constexpr std::array<std::uint32_t,8> backward{0x399088u,0x3990bau,0x399137u,0x39916au,
            0x3991e7u,0x39921au,0x399297u,0x3992cau};
        const auto &instructions=reverse?backward:forward;
        for(unsigned block=0;block<blocks;++block) {
            mmx[0]=left_word|(right_word<<16u);
            for(unsigned group=0;group<4u;++group)
                overlap_group(x,reverse,instructions[group*2u],instructions[group*2u+1u]);
            local(reverse?0x3992d4u:0x398f54u,0x34u,gains);
            left_word=u16(c.memory,bits_left);bits_left+=2u;
            mmx[0]=left_word;
            local(reverse?0x3992e8u:0x398f68u,16u,bits_left);
            right_word=u16(c.memory,bits_right);bits_right+=2u;
            mmx[1]=right_word;
            local(reverse?0x3992fcu:0x398f7cu,0x28u,bits_right);
        }
        for(unsigned i=0;i<5u;++i)set_xmm(c.abi,i,x[i]);
        local(reverse?0x399309u:0x398f89u,0x20u,history);
        local(reverse?0x39930cu:0x398f8cu,0x14u,output);
        local(reverse?0x39930fu:0x398f8fu,0x2cu,gains);
        local(reverse?0x399312u:0x398f92u,8u,left);
        local(reverse?0x399315u:0x398f95u,12u,right);
        local(reverse?0x399318u:0x398f98u,0x1cu,left_word);
        local(reverse?0x39931cu:0x398f9cu,0x24u,right_word);
        compare_flags(c.abi,remain,0u);
        local(reverse?0x399324u:0x398fa4u,0x30u,16u);
        auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
        eax=0;ecx=left;edx=right;ebx=gains;esi=history;edi=output;
        return remain!=0u;
    }

    void publish_mmx() {
        leave_mmx(c.abi);
        SourcePhysicsMmxAlias alias{};
        alias.known_mask=0xffu;
        for(unsigned i=0;i<mmx.size();++i) {
            std::memcpy(alias.physical[i].data(),&mmx[i],8);
            alias.physical[i][8]=alias.physical[i][9]=std::byte{0xff};
        }
        c.abi.active_mmx=alias;
    }

    void final_window(FP fp,std::uint32_t limit) {
        const auto frames=available(limit);
        if(!frames)return;
        const auto groups=frames>>2u;
        const auto remainder=frames&3u;
        const auto frame_count=u16(c.memory,count);
        const auto group_frames=groups*4u;
        position+=group_frames;
        store16(c.memory,c.observe,0x399376u,count,frame_count+group_frames);
        store(c.memory,c.observe,0x399381u,frame()+16u,groups);
        store(c.memory,c.observe,0x399384u,frame()+8u,remainder);
        local(0x399387u,4u,position);
        Floating floating(c.abi,fp);
        if(groups) {
            auto x4=xmm(c.abi,4),x2=xmm(c.abi,2);
            for(unsigned group=0;group<groups;++group) {
                left-=16u;right-=16u;
                x4=read_operand<__m128>(c.memory,left);x2=read_operand<__m128>(c.memory,right);
                const auto lo_left=convert_pair(x4),lo_right=convert_pair(x2);
                x4=_mm_shuffle_ps(x4,x4,0x0e);x2=_mm_shuffle_ps(x2,x2,0x0e);
                const auto hi_left=convert_pair(x4),hi_right=convert_pair(x2);
                write_operand(c,0x3993c6u,output,reverse_interleave(hi_left,hi_right));
                write_operand(c,0x3993c9u,output+8u,reverse_interleave(lo_left,lo_right));
                output+=16u;
            }
            set_xmm(c.abi,4,x4);set_xmm(c.abi,2,x2);
            local(0x3993d3u,8u,left);local(0x3993d6u,12u,right);
            local(0x3993d9u,0x14u,output);
        }
        if(remainder) {
            leave_mmx(c.abi);
            position+=remainder;
            const auto stride=channels*2u;
            local(0x3993efu,4u,position);
            store(c.memory,c.observe,0x3993f2u,frame()+8u,remainder);
            store(c.memory,c.observe,0x3993f5u,frame()+12u,stride);
            for(auto remaining=remainder;remaining;--remaining) {
                left-=4u;local(0x399402u,8u,left);
                tail_sample(floating,left,output,0x39940bu,0x399411u,0x399429u,0x4cu);
                right-=4u;local(0x399425u,12u,right);
                tail_sample(floating,right,output+2u,0x399431u,0x399437u,0x39944bu,0x44u);
                output+=stride;
                store16(c.memory,c.observe,0x399452u,count,u16(c.memory,count)+1u);
                store(c.memory,c.observe,0x399455u,frame()+8u,remaining-1u);
            }
        }
    }

    void tail_sample(Floating &floating,std::uint32_t cursor,std::uint32_t destination,
            std::uint32_t input_store,std::uint32_t int_store,std::uint32_t output_store,unsigned slot) {
        const auto sample=f32(c.memory,cursor);
        write_operand(c,input_store,frame()+16u,sample);
        std::uint32_t word;std::uint16_t status;
        asm volatile("flds %2; fistpl %0; fnstsw %1":"=m"(word),"=m"(status):"m"(sample):"st");
        floating.a.x87_status=std::uint16_t((floating.a.x87_status&~0x200u)|(status&0x200u));
        local(int_store,slot,word);
        store16(c.memory,c.observe,output_store,destination,saturate(word));
    }

    void finish() {
        leave_mmx(c.abi);
        if(u32(c.memory,frame()-0x30u))store16(c.memory,c.observe,0x399469u,bits_left-2u,left_word);
        const auto row=u32(c.memory,workspace+0x3a0u);
        store(c.memory,c.observe,0x39947au,row+0x3cu,left);
        store16(c.memory,c.observe,0x399486u,row+0x38u,position);
        store(c.memory,c.observe,0x399493u,row+0x48u,history);
        if(u32(c.memory,frame()-0x30u))store16(c.memory,c.observe,0x39949fu,bits_right-2u,right_word);
        store(c.memory,c.observe,0x3994acu,row+0xacu,right);
        store16(c.memory,c.observe,0x3994b8u,row+0xa8u,position);
        store(c.memory,c.observe,0x3994c8u,row+0xb8u,history+2u);
        store(c.memory,c.observe,0x3994d1u,workspace+0x428u,gains);
        c.abi.gp[0]=0;c.abi.gp[1]=c.abi.gp[2]=row;
        logic_flags(c.abi,0u,4u);
    }
};

// 398B65 combines the two overlap passes and the reverse-only tail, then
// publishes the next coefficient, history and sign cursors for both channels.
inline void render(M &memory,Abi &abi,FP fp,const O &observe,const Services &services) {
    Call c{memory,abi,observe,services};
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=abi.gp;
    c.push(0x398b65u,ebp);ebp=esp;esp-=0x4cu;
    c.push(0x398b6bu,ebx);ebx=u32(memory,ebp+16u);
    c.push(0x398b6fu,esi);esi=u32(memory,ebp+8u);
    const auto forward=u32(memory,esi+0xa0u),reverse=u32(memory,esi+0x390u),tail=u32(memory,esi+0x394u);
    store(memory,observe,0x398b79u,ebp-0x34u,forward);
    store(memory,observe,0x398b82u,ebp-0x40u,reverse);
    store(memory,observe,0x398b8bu,ebp-0x48u,tail);
    const auto gains=u32(memory,esi+0x428u);
    store(memory,observe,0x398b94u,ebp-0x2cu,gains);
    const auto row=u32(memory,esi+0x3a0u);
    const auto left=u32(memory,row+0x3cu),position=s16(memory,row+0x38u);
    store(memory,observe,0x398ba4u,ebp-8u,left);
    const auto right=u32(memory,row+0xacu),history=u32(memory,row+0x48u);
    store(memory,observe,0x398bb0u,ebp-12u,right);
    const auto output=u32(memory,ebp+12u);
    store(memory,observe,0x398bb6u,ebp-0x14u,output);
    const auto requested=position+s16(memory,ebx);
    c.push(0x398bbeu,edi);
    const auto channels=u16(memory,esi+0x58u);
    store16(memory,observe,0x398bc3u,ebx,0u);
    store(memory,observe,0x398bc7u,ebp-0x20u,history);
    store(memory,observe,0x398bcau,ebp-4u,position);
    store(memory,observe,0x398bd6u,ebp-0x18u,requested);
    store(memory,observe,0x398be0u,ebp-0x38u,channels);
    StereoRender state{c,esi,output,ebx,left,right,0,0,history,gains,position,requested,channels};
    state.initial_bit_words(row);
    abi.active_mmx.reset();
    if(state.overlap(fp,forward,false) || state.overlap(fp,reverse,true)) {
        state.publish_mmx();
        c.push(0x39932du,u32(memory,ebp+20u));eax=state.workspace;
        c.push(0x399333u,state.count);
        store(memory,observe,0x399336u,eax+0x3f8u,0x396aecu);
        c.push(0x399340u,u32(memory,ebp+12u));c.push(0x399343u,eax);
        c.push(0x399344u,0x399349u);c.owner(0x399344u,0x396aecu,16u);
    } else {
        state.final_window(fp,tail);
        state.finish();
    }
    edi=c.pop();esi=c.pop();ebx=c.pop();esp=ebp;ebp=c.pop();
    pop_return(memory,abi,16u);
}
} // namespace halo2::native_tu15_sound::pcm_stereo_render

namespace halo2::native_tu15_sound {
inline std::span<const Kernel> pcm_stereo_render_kernels() {
    static constexpr Kernel entries[]{
        {0x398b65u,pcm_stereo_render::render,{0xffu,0u,0xffu},true},
    };
    return entries;
}
}
