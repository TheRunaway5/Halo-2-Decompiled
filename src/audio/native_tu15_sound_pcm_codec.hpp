#pragma once

#include "audio/native_tu15_sound_pcm_decoder.hpp"

namespace halo2::native_tu15_sound::pcm_codec {
using source_eligibility::Call;
using source_eligibility::compare_flags;
using source_eligibility::logic_flags;

constexpr std::uint32_t workspace_bytes=0x430u,frame_words=0x34u;

// 39527F sets individual defaults and leaves the padding and deferred
// function slots alone. The allocation is owned by the codec destructor.
inline void allocate_workspace(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x39527fu,esi);
    c.push(0x395280u,workspace_bytes);
    c.push(0x395285u,0x39528au);
    c.owner(0x395285u,pcm_decoder::heap_allocate,0u);
    edx=eax;eax=0;esi=0;ecx=c.pop();
    compare_flags(c.abi,edx,0u);
    if(edx) {
        c.push(0x395299u,ebx);c.push(0x39529cu,edi);c.push(0x39529du,frame_words);
        store(c.memory,c.observe,0x3952a1u,edx,0u);
        store(c.memory,c.observe,0x3952a2u,edx+0x34u,0u);
        ecx=c.pop();
        store(c.memory,c.observe,0x3952a8u,edx+0x38u,0u);
        struct DefaultField {std::uint32_t site,offset,value=0;unsigned bytes=4u;};
        constexpr DefaultField prefix[]{
            {0x3952b0u,0x4u},{0x3952b3u,0x8u},{0x3952b6u,0xcu},{0x3952b9u,0x10u},
            {0x3952bcu,0x14u},{0x3952bfu,0x18u},{0x3952c2u,0x1cu},{0x3952c5u,0x20u,0u,2u},{0x3952c9u,0x24u},
            {0x3952ccu,0x28u},{0x3952cfu,0x2cu},{0x3952d2u,0x30u},{0x3952d5u,0x3cu,9u},
            {0x3952dcu,0x40u,0x1ffu},{0x3952e3u,0x44u},{0x3952e6u,0x48u},{0x3952e9u,0x4cu},
            {0x3952ecu,0x50u},{0x3952efu,0x54u},{0x3952f2u,0x58u,0u,2u},{0x3952f6u,0x60u},{0x3952f9u,0x64u},
            {0x3952fcu,0x68u},{0x3952ffu,0x70u},{0x395302u,0x78u,1u},{0x395305u,0x7cu},
            {0x395308u,0x80u,1u},{0x39530eu,0x84u},{0x395314u,0x88u},{0x39531au,0x8cu},
            {0x395320u,0x90u},{0x395326u,0x94u},{0x39532cu,0x98u},{0x395332u,0x9cu},
            {0x395338u,0xa0u},
        };
        for(const auto [site,offset,value,bytes]:prefix)store_bytes(c.memory,c.observe,site,edx+offset,value,bytes);
        c.push(0x39533eu,frame_words);
        for(unsigned i=0;i<frame_words;++i)store(c.memory,c.observe,0x395346u,edx+0xa4u+4u*i,0u);
        ecx=c.pop();
        for(unsigned i=0;i<frame_words;++i)store(c.memory,c.observe,0x39534fu,edx+0x174u+4u*i,0u);
        c.push(0x395351u,frame_words);ecx=c.pop();
        for(unsigned i=0;i<frame_words;++i)store(c.memory,c.observe,0x39535au,edx+0x244u+4u*i,0u);
        constexpr DefaultField suffix[]{
            {0x39535cu,0x34cu},{0x395364u,0x358u},{0x39536cu,0x35cu},{0x395372u,0x314u},
            {0x39537au,0x318u},{0x395380u,0x31cu},{0x395386u,0x360u},{0x39538cu,0x320u},
            {0x395392u,0x324u},{0x395398u,0x328u},{0x39539eu,0x32cu},{0x3953a4u,0x330u},
            {0x3953aau,0x334u},{0x3953b0u,0x338u},{0x3953b6u,0x33cu},{0x3953bcu,0x340u,0x3d23d70au},
            {0x3953c6u,0x344u,0x40u},{0x3953d0u,0x348u,0x3f000000u},{0x3953dau,0x350u},
            {0x3953e0u,0x354u},{0x3953e8u,0x3c8u,1u},{0x3953eeu,0x364u},{0x3953f4u,0x410u},
            {0x3953fcu,0x414u},{0x395402u,0x368u},{0x395408u,0x418u},{0x395410u,0x41cu},
            {0x395416u,0x420u},{0x39541cu,0x36cu},{0x395422u,0x424u},{0x39542au,0x428u},
            {0x395430u,0x42cu},{0x395436u,0x370u},{0x39543cu,0x380u},{0x395444u,0x384u},
            {0x39544au,0x388u},{0x395450u,0x374u},{0x395456u,0x38cu},{0x39545eu,0x390u},
            {0x395464u,0x394u},{0x39546au,0x378u},{0x395470u,0x398u},{0x395476u,0x39cu},
            {0x39547eu,0x3a0u},{0x395484u,0x37cu},{0x39548au,0x3a4u},{0x395490u,0x3a8u},
            {0x395498u,0x3acu},{0x39549eu,0x3bcu},{0x3954a4u,0x3b0u},{0x3954aau,0x3b4u},
            {0x3954b0u,0x3b8u},{0x3954b6u,0x3c0u},{0x3954bcu,0x3c4u},{0x3954c2u,0x3ccu},
            {0x3954c8u,0x3d0u},{0x3954ceu,0x3d4u},{0x3954d4u,0x3d8u},{0x3954dau,0x3dcu},
            {0x3954e0u,0x3e0u},{0x3954e6u,0x3e4u},{0x3954ecu,0x3e8u},{0x3954f2u,0x404u},
            {0x3954f8u,0x3ecu,0x39a9fbu},{0x395502u,0x3f0u},{0x39550eu,0x3f4u},
        };
        for(const auto [site,offset,value,bytes]:suffix)store_bytes(c.memory,c.observe,site,edx+offset,value,bytes);
        edi=c.pop();
        store(c.memory,c.observe,0x395515u,edx+0x408u,0u);
        store(c.memory,c.observe,0x395517u,edx+0x40cu,0u);
        eax=edx;ecx=0;ebx=c.pop();
        logic_flags(c.abi,1u,4u);
    }
    esi=c.pop();
    pop_return(c.memory,c.abi);
}

// 395166 chooses a frame size from the source rate bands and increases it
// when the bitrate would represent less than one byte per frame.
inline void samples_per_frame(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x395166u,ebp);ebp=esp;c.push(0x395169u,ebx);
    ebx=u32(c.memory,ebp+0xcu);c.push(0x39516fu,esi);
    bool supported=ebx!=0;
    if(supported) {
        eax=u32(c.memory,ebp+0x14u);
        supported=std::bit_cast<std::int32_t>(eax)<=2;
        if(supported) {
            edx=u32(c.memory,ebp+8u);
            supported=std::bit_cast<std::int32_t>(edx)<=48000;
        }
    }
    if(supported) {
        const auto sample_rate=edx;
        const auto signed_rate=std::bit_cast<std::int32_t>(sample_rate);
        if(!sample_rate)throw FormatError("PCM codec frame sizing requires a nonzero sample rate");
        if(signed_rate<=16000)esi=512u;
        else if(signed_rate<=22050 || (signed_rate<=32000 && eax==1u))esi=1024u;
        else esi=2048u;
        ecx=esi*ebx;
        c.push(0x3951ecu,edi);
        edi=std::uint32_t(signed_rate/2);
        const auto divide=[&](std::uint32_t numerator,std::uint32_t denominator) {
            edx=numerator%denominator;
            return numerator/denominator;
        };
        eax=(divide(edi+ecx,sample_rate)+7u)>>3u;
        if(!eax && !ecx) {
            ebx=sample_rate;
            eax=(divide(esi*ebx+edi,ebx)+7u)>>3u;
        }
        if(eax>1u)compare_flags(c.abi,eax,1u);
        else if(eax==1u)logic_flags(c.abi,eax,4u);
        else {
            do {
                esi*=2u;
                if(!esi)throw FormatError("PCM codec frame sizing overflow");
                eax=(divide(esi*ebx+edi,sample_rate)+7u)&0xfffffff8u;
            }while(!eax);
            logic_flags(c.abi,eax,4u);
        }
        eax=esi;edi=c.pop();
    } else {eax=0;logic_flags(c.abi,eax,4u);}
    esi=c.pop();ebx=c.pop();ebp=c.pop();pop_return(c.memory,c.abi,16u);
}

// 3943B3 wires each channel descriptor to the backing created by the
// workspace configurator, including the shared and separate transform paths.
inline void initialize_channels(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x3943b3u,ebp);ebp=esp;esp-=0x10u;
    c.push(0x3943b9u,ebx);c.push(0x3943bau,esi);esi=u32(c.memory,ebp+8u);
    const auto frames=u16(c.memory,esi+0x31cu);
    const auto channels=u16(c.memory,esi+0x58u);
    eax=channels;ecx=frames;
    c.push(0x3943d1u,edi);
    edi=u32(c.memory,esi+0x3b4u);
    ebx=0;
    compare_flags(c.abi,eax,ebx);
    const auto secondary_output=edi+2u*channels*frames;
    edx=secondary_output;
    store(c.memory,c.observe,0x3943dfu,ebp-0x10u,edx);
    store(c.memory,c.observe,0x3943e2u,ebp-8u,0u);
    if(channels) {
        store(c.memory,c.observe,0x3943ebu,ebp-4u,frames);
        store(c.memory,c.observe,0x3943eeu,ebp-4u,frames>>4u);
        store(c.memory,c.observe,0x3943f2u,ebp+8u,0u);
    }
    for(unsigned index=0;index<channels;++index) {
        const auto table=u32(c.memory,esi+0x3a0u);
        const auto row=table+0x70u*index;
        const auto set=[&](std::uint32_t site,std::uint32_t offset,std::uint32_t value) {
            store(c.memory,c.observe,site,row+offset,value);
        };
        set(0x394405u,0x0u,0u);
        const auto transform_stride=u32(c.memory,esi+0x350u);
        const auto transform=u32(c.memory,esi+0x3a8u)+4u*index*transform_stride;
        set(0x39441au,0x4u,transform);
        set(0x39441du,0x14u,0u);set(0x394420u,0x18u,0u);set(0x394423u,0x1cu,0u);
        set(0x394432u,0x24u,0u);
        set(0x394435u,0x20u,u32(c.memory,esi+0x328u)-u32(c.memory,esi+0x324u));
        set(0x394438u,0x28u,0u);
        const auto stride=u32(c.memory,esi+0x60u);
        const auto spectrum=u32(c.memory,esi+0x3a4u)+4u*index*stride;
        set(0x39444bu,0x30u,spectrum);set(0x39444eu,0x34u,0u);
        store16(c.memory,c.observe,0x394458u,row+0x38u,u16(c.memory,esi+0x9cu));
        store(c.memory,c.observe,0x39445fu,ebp-0xcu,spectrum);
        set(0x394470u,0x3cu,spectrum+4u*std::uint32_t(std::bit_cast<std::int32_t>(stride)/2));
        set(0x39447fu,0x6cu,0u);
        const auto primary_output=u32(c.memory,esi+0x3b4u)+2u*index;
        set(0x394482u,0x40u,primary_output);
        set(0x394491u,0x44u,secondary_output+2u*index*(frames>>4u));
        set(0x394497u,0x48u,primary_output);
        set(0x39449du,0x4cu,0u);set(0x3944a0u,0x50u,0u);
        set(0x3944a3u,0x54u,0u);set(0x3944a6u,0x58u,0u);set(0x3944a9u,0x5cu,0u);
        set(0x3944acu,0x60u,spectrum);
        const bool shared=u32(c.memory,esi+0x334u)!=0;
        const auto analysis=shared?transform:u32(c.memory,esi+0x3e4u)+4u*index*stride;
        set(shared?0x3944e6u:0x3944c7u,0x2cu,analysis);
        set(0x3944f3u,0x68u,analysis);
        set(0x3944f9u,0x8u,0u);set(0x3944fcu,0xcu,0u);set(0x3944ffu,0x10u,0u);
        set(0x394502u,0x64u,0u);
        set(0x39451au,0x8u,u32(c.memory,esi+0x3d0u)+index*transform_stride);
        set(0x394536u,0xcu,u32(c.memory,esi+0x3d4u)+4u*index*transform_stride);
        set(0x394552u,0x10u,u32(c.memory,esi+0x3d8u)+4u*index*transform_stride);
        store(c.memory,c.observe,0x394565u,ebp-8u,index+1u);
        set(0x394571u,0x64u,u32(c.memory,esi+0x3dcu)+4u*index*transform_stride);
        eax=index+1u;ecx=channels;edx=table;
        compare_flags(c.abi,eax,ecx);
        store(c.memory,c.observe,0x39457fu,ebp+8u,eax);
    }
    edi=c.pop();esi=c.pop();ebx=c.pop();esp=ebp;ebp=c.pop();pop_return(c.memory,c.abi,4u);
}

inline void initialize_packet_reader(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    eax=argument(c.memory,c.abi,0u);
    constexpr std::array clear_sites{0x396f00u,0x396f02u,0x396f05u,0x396f08u,0x396f0bu,0x396f0eu,
        0x396f11u,0x396f14u,0x396f17u,0x396f1au};
    for(unsigned i=0;i<clear_sites.size();++i)store(c.memory,c.observe,clear_sites[i],eax+4u*i,0u);
    ecx=argument(c.memory,c.abi,1u);logic_flags(c.abi,0u,4u);
    store(c.memory,c.observe,0x396f21u,eax+0x28u,15u);
    store(c.memory,c.observe,0x396f28u,eax+0x2cu,ecx);
    store(c.memory,c.observe,0x396f2bu,eax+0x30u,1u);
    pop_return(c.memory,c.abi,8u);
}

inline bool install_entropy_tables(Call &c,std::uint32_t workspace) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    struct EntropyTables {std::uint32_t mode;std::array<std::uint32_t,3> sites,addresses;};
    constexpr EntropyTables choices[]{
        {3u,{0x39504fu,0x395058u,0x395061u},{0x39ccf8u,0x3a5978u,0x3a5d30u}},
        {1u,{0x395077u,0x395080u,0x395089u},{0x3a0050u,0x3a8d58u,0x3a9288u}},
        {2u,{0x3950a3u,0x3950acu,0x3950b5u},{0x39d3c8u,0x3a67b8u,0x3a7228u}},
    };
    eax=u32(c.memory,workspace+0x33cu);
    for(const auto &choice:choices) {
        compare_flags(c.abi,eax,choice.mode);
        if(eax!=choice.mode)continue;
        eax=workspace+0x3a0u;
        for(unsigned i=0;i<2u;++i) {
            ecx=u32(c.memory,eax);
            store(c.memory,c.observe,choice.sites[i],ecx+0x14u+4u*i,choice.addresses[i]);
        }
        eax=u32(c.memory,eax);
        store(c.memory,c.observe,choice.sites[2],eax+0x1cu,choice.addresses[2]);
        return true;
    }
    return false;
}

inline void publish_ready_codec(Call &c,std::uint32_t codec) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    ecx=u32(c.memory,ebx+0x31cu);
    store(c.memory,c.observe,0x3950c2u,ebx+0xe8u,0u);
    store(c.memory,c.observe,0x3950c9u,ebx+0x128u,0xffffffffu);
    store(c.memory,c.observe,0x3950d0u,ebx+0x12cu,0xffffffffu);
    store(c.memory,c.observe,0x3950d7u,ebx+0xa8u,ecx);
    c.push(0x3950ddu,frame_words);eax=ebx+0xa4u;ecx=c.pop();
    store(c.memory,c.observe,0x3950e6u,eax,1u);
    edi=ebx+0x174u;esi=eax;
    for(;ecx;--ecx,esi+=4u,edi+=4u)store(c.memory,c.observe,0x3950f4u,edi,u32(c.memory,esi));
    c.push(0x3950f6u,frame_words);edi=ebx+0x244u;ecx=c.pop();esi=eax;
    for(;ecx;--ecx,esi+=4u,edi+=4u)store(c.memory,c.observe,0x395101u,edi,u32(c.memory,esi));
    esi=0;
    store(c.memory,c.observe,0x39510bu,ebx+0x48u,3u);
    store(c.memory,c.observe,0x395112u,ebx+4u,0xfffffffeu);
    eax=codec;
    const bool alternate=u32(c.memory,ebx+0x334u) && !u32(c.memory,ebx+0x30u);
    store(c.memory,c.observe,alternate?0x395123u:0x395132u,eax+0x198u,alternate?0x394c8cu:0x394966u);
    edi=u32(c.memory,ebp+0x34u);
    compare_flags(c.abi,edi,0u);
    if(edi) {
        c.push(0x395143u,0x395148u);eax=0;logic_flags(c.abi,eax,4u);pop_return(c.memory,c.abi);
        store(c.memory,c.observe,0x395148u,edi,eax);
    }
    c.push(0x39514au,0u);c.push(0x39514bu,0u);c.push(0x39514cu,1u);
    c.push(0x39514eu,0x395153u);pop_return(c.memory,c.abi,12u);
}

// 394F57 links frame sizing, WMA configuration, channel buffers, the reader
// callback, and processing tables. A rejected workspace never becomes ready.
inline void initialize_codec(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x394f57u,ebp);ebp=esp;
    c.push(0x394f5au,ecx);store(c.memory,c.observe,0x394f5bu,ebp-4u,0u);
    c.push(0x394f5fu,ebx);c.push(0x394f60u,esi);esi=u32(c.memory,ebp+8u);
    const auto codec=esi;
    ebx=u32(c.memory,esi);logic_flags(c.abi,ebx,4u);
    if(!ebx) {
        c.push(0x394f6au,0x394f6fu);c.owner(0x394f6au,0x39527fu,0u);
        ebx=eax;logic_flags(c.abi,ebx,4u);
        if(ebx)store(c.memory,c.observe,0x394f75u,esi,ebx);
        else store(c.memory,c.observe,0x394fe3u,ebp-4u,0x8007000eu);
    }
    if(ebx) {
        const auto stage=u32(c.memory,ebx+0x48u);
        compare_flags(c.abi,stage,3u);
        store(c.memory,c.observe,0x394f7bu,ebx+0x3f4u,0x39954bu);
        if(stage!=3u) {
            eax=u16(c.memory,ebp+0x18u);c.push(0x394f8fu,edi);
            c.push(0x394f90u,u32(c.memory,ebp+0xcu));
            edi=u32(c.memory,ebp+0x1cu);c.push(0x394f96u,eax);eax=edi<<3u;
            c.push(0x394f9cu,eax);c.push(0x394f9du,u32(c.memory,ebp+0x14u));
            c.push(0x394fa0u,0x394fa5u);c.owner(0x394fa0u,0x395166u,16u);
            c.push(0x394fa5u,u32(c.memory,ebp+0x28u));c.push(0x394fa8u,u32(c.memory,ebp+0x24u));
            c.push(0x394fabu,u32(c.memory,ebp+0x20u));c.push(0x394faeu,edi);
            c.push(0x394fafu,u32(c.memory,ebp+0x18u));c.push(0x394fb2u,u32(c.memory,ebp+0x14u));
            c.push(0x394fb5u,eax);c.push(0x394fb6u,u32(c.memory,ebp+0xcu));c.push(0x394fb9u,ebx);
            c.push(0x394fbau,0x394fbfu);c.owner(0x394fbau,0x396bd0u,36u);
            logic_flags(c.abi,eax,4u);
            store(c.memory,c.observe,0x394fc1u,ebp-4u,eax);
            if(std::bit_cast<std::int32_t>(eax)>=0) {
                c.push(0x394fcau,ebx);c.push(0x394fcbu,0x394fd0u);c.owner(0x394fcbu,0x3943b3u,4u);
                const bool mono=u16(c.memory,ebp+0x18u)==1u;
                store(c.memory,c.observe,mono?0x394fd7u:0x394fefu,codec+0x19cu,mono?0x39a1f8u:0x39a218u);
                c.push(0x394ff9u,u32(c.memory,ebx+0x64u));edi=codec+0x30u;
                c.push(0x394fffu,edi);c.push(0x395000u,0x395005u);c.owner(0x395000u,0x396efau,8u);
                eax=u32(c.memory,ebp+0x2cu);
                store(c.memory,c.observe,0x39500au,codec+0x38u,codec);
                if(eax)ecx=u32(c.memory,ebp+0x30u);
                else {eax=0x394f0au;ecx=codec;}
                store(c.memory,c.observe,0x39501bu,edi,eax);
                store(c.memory,c.observe,0x39501du,codec+0x34u,ecx);
                const bool packetized=u32(c.memory,ebx+0x64u)!=0;
                store(c.memory,c.observe,packetized?0x395026u:0x395032u,codec+0x164u,
                    packetized?0x3971bau:0x397139u);
                if(install_entropy_tables(c,ebx))publish_ready_codec(c,codec);
                else store(c.memory,c.observe,0x395155u,ebp-4u,0x80070057u);
            }
            edi=c.pop();
        }
    }
    eax=u32(c.memory,ebp-4u);
    esi=c.pop();ebx=c.pop();esp=ebp;ebp=c.pop();pop_return(c.memory,c.abi,48u);
}
} // namespace halo2::native_tu15_sound::pcm_codec

namespace halo2::native_tu15_sound {
inline std::span<const Kernel> pcm_codec_kernels() {
    using namespace pcm_codec;
    using source_eligibility::run;
    static constexpr Kernel entries[]{
        {0x3943b3u,run<initialize_channels>,{0xf9u,0u,0u},false},
        {0x394f57u,run<initialize_codec>,{0xf9u,0u,0u},true},
        {0x395166u,run<samples_per_frame>,{0xf9u,0u,0u},false},
        {0x39527fu,run<allocate_workspace>,{0xf9u,0u,0u},true},
        {0x396efau,run<initialize_packet_reader>,{0xf9u,0u,0u},false},
    };
    return entries;
}
} // namespace halo2::native_tu15_sound
