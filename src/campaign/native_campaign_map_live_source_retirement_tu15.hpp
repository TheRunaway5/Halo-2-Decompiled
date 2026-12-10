#pragma once

#include "audio/native_tu15_sound_binding_cache.hpp"
#include "campaign/native_campaign_map_sound_pool_reset_tu15.hpp"
#include "campaign/native_campaign_map_static_voice_retirement_tu15.hpp"
#include "gameplay/weapons/native_tu15_effect_slot_scan.hpp"
#include "halo2/native_campaign_audio_retirement.hpp"
#include "physics/runtime/native_tu15_datum_delete_abi.hpp"

namespace halo2::native_campaign_map_retirement_tu15 {

enum class MapSoundSourcePhase { ActiveShutdown, TimedFade };

inline bool supports_map_source_cache_release(const SourcePhysicsContactMemory &memory,std::uint32_t source) {
    using namespace native_tu15_sound;
    try {
        const auto tags=u32(memory,tag_instances),tag=u32(memory,source+0xcu);
        if(!tags || tag==0xffffffffu)return false;
        const auto definition=u32(memory,tags+(tag&0xffffu)*16u+8u);
        if(!definition)return false;
        const auto chunk=binding_chunk_row<true>(memory,source,binding_pitch_range(memory,source,definition),
                                                 u32(memory,sound_gestalt));
        if(!chunk)return false;
        const auto handle=u32(memory,chunk+8u),pool=u32(memory,0x50ebdcu),index=handle&0xffffu;
        if(!pool || handle==0xffffffffu || u32(memory,pool+0x24u)!=16u ||
           index>=u32(memory,pool+0x20u) || index>=u32(memory,pool+0x38u))return false;
        const auto rows=u32(memory,pool+0x44u),bitmap=u32(memory,pool+0x48u),entry=rows+index*16u;
        return rows && bitmap && (u32(memory,bitmap+(index>>5u)*4u)&(1u<<(index&31u))) &&
               u16(memory,entry)==(handle>>16u) && u8(memory,entry+4u);
    } catch(const std::runtime_error &) {
        return false;
    }
}

inline bool supports_map_source_controller(const SourcePhysicsContactMemory &memory,std::uint32_t datum) {
    using physics_step_detail::r;
    const auto pool=r(memory,0x52d668u,4),index=datum&0xffffu;
    if(!pool || !matches_map_sound_pool(memory,pool,false) || index>=64u || index>=r(memory,pool+0x38u,4))return false;
    const auto rows=r(memory,pool+0x44u,4),bitmap=r(memory,pool+0x48u,4);
    return rows && bitmap && (r(memory,bitmap+(index>>5u)*4u,4)&(1u<<(index&31u))) &&
           r(memory,rows+index*0x1cu,2)==(datum>>16u);
}

inline bool supports_map_sound_source_retirement(const SourcePhysicsContactMemory &memory,std::uint32_t pool,
                                                 MapSoundSourcePhase phase) {
    using physics_step_detail::r;
    const auto limit=r(memory,pool+0x38u,4);
    if(!limit)return true;
    if(limit>0x180u || r(memory,pool+0x20u,4)!=0x180u || r(memory,pool+0x24u,4)!=0xbcu)return false;
    const auto rows=r(memory,pool+0x44u,4),bitmap=r(memory,pool+0x48u,4);
    if(!rows || !bitmap)return false;
    const bool timed=phase==MapSoundSourcePhase::TimedFade;
    for(unsigned index=0;index<limit;++index) {
        if(!(r(memory,bitmap+(index>>5u)*4u,4)&(1u<<(index&31u))))continue;
        const auto row=rows+index*0xbcu;
        const auto source_flags=r(memory,row+4u,1);
        if((timed && (source_flags&0x82u)) || r(memory,row+0x14u,4))return false;
        if((source_flags&2u) && !supports_map_source_cache_release(memory,row))return false;
        const auto controller=r(memory,row+0xa8u,4);
        if(controller!=0xffffffffu && (timed || !supports_map_source_controller(memory,controller)))return false;
        const auto voice=r(memory,row+0xacu,2);
        if(voice!=0xffffu && (timed ||
           !supports_map_static_voice_retirement(memory,voice,(r(memory,row,2)<<16u)|index)))return false;
    }
    return true;
}

template<class State> class MapLiveSourceRetirement {
    using Word=std::uint32_t;
    enum Register : unsigned {eax,ecx,edx,ebx,esp,ebp,esi,edi};
    static constexpr Word none=0xffffffffu,sources=0x4f2c4cu,controllers=0x52d668u;
    State &s;
    decltype(State::gp) &g;
    decltype(State::flags) &flags;

    Word read(Word address,unsigned width=4) {return physics_step_detail::r(s.memory,address,width);}
    void store(Word pc,Word address,Word value,unsigned width=4) {
        s.instruction_literal(pc);
        physics_step_detail::w(s.memory,s.observe,pc,address,width,value);
    }
    void push(Word pc,Word value) {s.instruction_literal(pc);s.push(pc,value);}
    void low_byte(Register reg,Word value) {g[reg]=(g[reg]&0xffffff00u)|value;}

    bool scan(Word site,Word continuation) {
        g[ecx]=g[ebp];push(site,continuation);
        auto eflags=s.other_flags|flags.bits();
        native_effect_slot_scan_detail::run(s.memory,g,eflags,s.observe);
        s.other_flags=eflags&~0x8d5u;flags.load(eflags);
        g[ecx]=flags.logic(none,4);
        if(flags.minus(g[eax],none,4)) {
            g[ecx]=read(g[ebp]+0x24u);g[edx]=read(g[ebp]+0x44u);
            g[ecx]=flags.product(g[ecx],g[eax]);
            const auto salt=std::bit_cast<std::int16_t>(std::uint16_t(read(g[ecx]+g[edx],2)));
            g[ecx]=flags.logic(flags.shift(Word(std::int32_t(salt)),16u,4)|g[eax],4);
        }
        flags.minus(g[ecx],none,4);g[ebx]=g[ecx];
        return !flags.zf;
    }

    // 220690 preserves the owner flag while consuming one reference. The
    // last reference transfers control directly to the native datum owner.
    void release_controller() {
        if(!flags.minus(g[esi],none,4)) {s.pop();return;}
        g[edx]=read(controllers);g[ecx]=flags.product(flags.logic(g[esi]&0xffffu,4),0x1cu);
        push(0x2206a6u,g[ebx]);g[ebx]=read(g[edx]+0x44u);
        const auto old=read(g[ecx]+g[ebx]+2u,1);low_byte(eax,old);
        g[ecx]=flags.plus(g[ecx],g[ebx],4);
        const auto count=native_campaign_controller_refs_after_release(std::uint8_t(old));
        low_byte(ebx,flags.logic(count,1));store(0x2206bbu,g[ecx]+2u,count,1);
        flags.logic(count&0x7fu,1);g[ebx]=s.pop();
        if(flags.zf) {
            g[eax]=g[esi];native_datum_delete_detail::run_source_abi(s);
        } else s.pop();
    }

    // The original source lookup is repeated after publishing the optional
    // side-reference decrement, before entering the controller owner.
    void detach_controller() {
        g[eax]=flags.product(flags.logic(g[eax]&0xffffu,4),0x1cu);
        push(0x129ecdu,g[esi]);g[esi]=read(controllers);
        g[eax]=flags.plus(g[eax],read(g[esi]+0x44u),4);
        if(!flags.minus(read(g[ecx]+3u,1),g[edx]&0xffu,1) && flags.minus(read(g[eax]+4u),g[edx],4)) {
            const auto previous=read(g[eax]+3u,1);
            const auto count=flags.logic(flags.increment(previous,1,true)&0x7fu,1);
            low_byte(edx,count);store(0x129ee9u,g[eax]+3u,count,1);
        }
        g[esi]=read(g[ecx]+0xa8u);push(0x129ef2u,0x129ef7u);release_controller();g[esi]=s.pop();
    }

    // 129EA0 retains the source pool until its final datum release.
    void erase_source() {
        g[ecx]=flags.product(flags.logic(g[edi]&0xffffu,4),0xbcu);
        push(0x129eaeu,g[ebx]);g[ebx]=read(sources);
        g[ecx]=flags.plus(g[ecx],read(g[ebx]+0x44u),4);
        g[eax]=read(g[ecx]+0xa8u);g[edx]=flags.logic(none,4);flags.minus(g[eax],g[edx],4);
        if(!flags.zf)detach_controller();
        g[edx]=g[ebx];g[eax]=g[edi];g[ebx]=s.pop();
        native_datum_delete_detail::run_source_abi(s);
    }

    // 129470 resolves the source's held chunk in the same gestalt used by
    // sound rebinding, drops its cache count, and clears the held flag.
    void release_cache_pin() {
        using namespace native_tu15_sound;
        const auto binding=g[ecx];
        low_byte(eax,flags.right(read(binding+4u,1),1u,1,false));
        if(flags.logic(g[eax]&1u,1)) {
            const auto definition=tag_data(s.memory,read(binding+0xcu));
            const auto range=binding_pitch_range(s.memory,binding,definition);
            const auto gestalt=read(sound_gestalt);
            push(0x1294a4u,g[esi]);
            const auto chunk=binding_chunk_row(s.memory,binding,range,gestalt);
            const auto handle=read(chunk+8u);
            g[edx]=read(0x50ebdcu);
            g[eax]=read(g[edx]+0x44u)+(handle&0xffffu)*16u;
            const auto count=flags.increment(read(g[eax]+4u,1),1,true);
            low_byte(edx,count);store(0x1294edu,g[eax]+4u,count,1);
            store(0x1294f0u,binding+4u,flags.logic(read(binding+4u,1)&0xfdu,1),1);
            g[esi]=s.pop();
        }
        s.pop();
    }

    // 129E30 releases the static voice and cache pin before the admitted
    // source reaches the final controller and datum retirement.
    void retire_source() {
        push(0x129e30u,g[esi]);push(0x129e31u,g[edi]);g[edi]=g[eax];
        g[eax]=read(sources);g[edx]=read(g[eax]+0x44u);
        g[esi]=flags.plus(flags.product(flags.logic(g[edi]&0xffffu,4),0xbcu),g[edx],4);
        g[eax]=read(g[esi]+0xacu,2);flags.minus(g[eax],0xffffu,2);
        if(!flags.zf) {
            push(0x129e5bu,0x129e60u);retire_map_static_voice(s);
            store(0x129e60u,g[esi]+0xacu,0xffffu,2);
        }
        g[ecx]=g[esi];push(0x129e6bu,0x129e70u);release_cache_pin();
        g[eax]=read(g[esi]+0x14u);flags.logic(g[eax],4);
        push(0x129e8au,0x129e8fu);erase_source();
        g[edi]=s.pop();g[esi]=s.pop();s.pop();g[esp]+=4u;
    }

public:
    explicit MapLiveSourceRetirement(State &state):s(state),g(state.gp),flags(state.flags) {}
    void run() {
        g[ebp]=read(sources);g[edx]=flags.logic(0,4);
        if(!scan(0x129022u,0x129027u))return;
        push(0x12904cu,g[esi]);push(0x12904du,g[edi]);
        do {
            g[ecx]=read(g[ebp]+0x44u);g[edi]=flags.logic(g[ebx]&0xffffu,4);
            g[eax]=flags.product(g[edi],0xbcu);g[esi]=g[eax]+g[ecx];
            low_byte(eax,read(g[esp]+0x18u,1));flags.logic(g[eax]&0xffu,1);
            push(0x1290a5u,0xau);g[eax]=g[ebx];push(0x1290a9u,0x1290aeu);retire_source();
            g[ebp]=read(sources);flags.minus(g[ebx],none,4);g[edx]=g[edi]+1u;
        } while(scan(0x1290e9u,0x1290eeu));
        g[edi]=s.pop();g[esi]=s.pop();
    }
};

} // namespace halo2::native_campaign_map_retirement_tu15
