#pragma once

#include "audio/native_tu15_sound_pcm_parser.hpp"

namespace halo2::native_tu15_sound::pcm_asf_packets {
using source_eligibility::Call;
using source_eligibility::compare_flags;
using source_eligibility::logic_flags;
using source_eligibility::low8;
using source_eligibility::low16;

constexpr std::uint32_t short_read=3u;
using ReadSites=std::array<std::uint32_t,6>;

// Packet data uses the decoder's second media slot, which can be backed by
// the cache callback or the existing file/buffer reader.
inline bool packet_read(Call &c,std::uint32_t decoder,std::uint32_t output,std::uint32_t position,
    unsigned bytes,const ReadSites &sites) {
    c.push(sites[0],output);c.push(sites[1],bytes);c.push(sites[2],position);
    c.push(sites[3],u32(c.memory,decoder+0xc4u));c.push(sites[4],decoder);
    c.push(sites[5],sites[5]+5u);c.owner(sites[5],0x391dcau,20u);
    compare_flags(c.abi,c.abi.gp[0],bytes);
    return c.abi.gp[0]==bytes;
}

inline std::uint32_t field_value(const M &memory,std::uint32_t address,unsigned bytes) {
    if(bytes==1u)return u8(memory,address);
    if(bytes==2u)return u16(memory,address);
    return u32(memory,address);
}

struct HeaderField {
    std::uint32_t marker,marker_site,value,value_site;
    std::array<ReadSites,3> reads;
    std::array<std::uint32_t,3> increment;
};

inline bool read_header_field(Call &c,unsigned kind,const HeaderField &field) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    ecx=kind?0u:0xfffffffdu;
    eax=u32(c.memory,esi+0xe0u);
    store(c.memory,c.observe,field.marker_site,esi+field.marker,eax);
    if(!kind)return true;
    const auto bytes=1u<<(kind-1u);
    const auto offset=eax;
    ecx=u32(c.memory,esi)+offset;
    if(!packet_read(c,esi,ebp+8u,ecx,bytes,field.reads[kind-1u]))return false;
    eax=field_value(c.memory,u32(c.memory,ebp+8u),bytes);
    store(c.memory,c.observe,field.increment[kind-1u],esi+0xe0u,offset+bytes);
    store(c.memory,c.observe,field.value_site,esi+field.value,eax);
    return true;
}

inline std::uint32_t read_packet_time(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    const auto offset=u32(c.memory,esi+0xe0u);
    eax=u32(c.memory,esi)+offset;
    if(!packet_read(c,esi,ebp+8u,eax,6u,{0x393dccu,0x393dd5u,0x393dd7u,0x393dd8u,0x393ddeu,0x393ddfu}))
        return short_read;
    eax=u32(c.memory,ebp+8u);
    ecx=u32(c.memory,eax);
    store(c.memory,c.observe,0x393df2u,esi+0xe0u,offset+4u);
    store(c.memory,c.observe,0x393df9u,esi+0x114u,ecx);
    low16(eax,u16(c.memory,eax+4u));
    ecx=offset+4u;
    store(c.memory,c.observe,0x393e09u,esi+0x11cu,0u);
    const auto multiple=u32(c.memory,esi+0xf4u);
    compare_flags(c.abi,multiple,0u);
    store16(c.memory,c.observe,0x393e17u,esi+0x118u,eax);
    eax=ecx+2u;
    store(c.memory,c.observe,0x393e21u,esi+0xe0u,eax);
    store8(c.memory,c.observe,0x393e27u,esi+0x11au,0u);
    store8(c.memory,c.observe,0x393e2eu,esi+0x11bu,0u);
    store(c.memory,c.observe,0x393e35u,esi+0x120u,1u);
    if(!multiple)return 0u;

    ecx=u32(c.memory,esi)+eax;
    if(!packet_read(c,esi,ebp+8u,ecx,1u,{0x393e40u,0x393e43u,0x393e46u,0x393e47u,0x393e4du,0x393e4eu}))
        return short_read;
    eax=u32(c.memory,ebp+8u);
    const auto descriptor=u8(c.memory,eax);
    ecx=u32(c.memory,esi+0xe0u);
    store8(c.memory,c.observe,0x393e66u,ebp+8u,descriptor);
    const auto width=descriptor>>6u;
    compare_flags(c.abi,width,2u,1u);
    store(c.memory,c.observe,0x393e6eu,esi+0x11cu,ecx);
    store8(c.memory,c.observe,0x393e74u,esi+0x11au,width);
    if(width!=2u) {
        compare_flags(c.abi,width,1u,1u);
        if(width!=1u)return 1u;
    }
    store8(c.memory,c.observe,0x393e84u,esi+0x11bu,width);
    eax=descriptor&0x3fu;logic_flags(c.abi,eax,4u);
    store(c.memory,c.observe,0x393e90u,esi+0x120u,eax);
    if(!eax)return 1u;
    ++ecx;store(c.memory,c.observe,0x393e9du,esi+0xe0u,ecx);
    return 0u;
}

inline std::uint32_t packet_fields(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    eax=u32(c.memory,ebp+8u);low8(eax,u8(c.memory,eax));
    edx=u32(c.memory,esi+0xe0u);
    const auto length_kind=(eax>>5u)&3u;
    low8(ecx,length_kind);logic_flags(c.abi,length_kind);
    store(c.memory,c.observe,0x393b60u,esi+0xecu,edx);
    store8(c.memory,c.observe,0x393b66u,esi+0xe9u,length_kind);
    if(length_kind) {
        compare_flags(c.abi,length_kind,2u,1u);
        if(length_kind!=2u)return 1u;
    }
    const auto sequence_kind=(eax>>3u)&3u;
    low8(ecx,sequence_kind);compare_flags(c.abi,sequence_kind,3u,1u);
    store8(c.memory,c.observe,0x393b7eu,esi+0xf0u,sequence_kind);
    if(sequence_kind==3u)return 1u;
    const auto padding_kind=(eax>>1u)&3u;
    low8(ecx,padding_kind);
    store8(c.memory,c.observe,0x393b8du,esi+0xf1u,padding_kind);
    eax&=1u;logic_flags(c.abi,eax,4u);
    store(c.memory,c.observe,0x393b95u,esi+0xf4u,eax);
    eax=edx+1u;
    store(c.memory,c.observe,0x393ba2u,esi+0xe0u,eax);
    ecx=u32(c.memory,esi)+eax;
    if(!packet_read(c,esi,ebp+8u,ecx,1u,{0x393ba1u,0x393baau,0x393badu,0x393baeu,0x393bb4u,0x393bb5u}))
        return short_read;
    eax=u32(c.memory,ebp+8u);low8(eax,u8(c.memory,eax));
    const auto property=eax&0xffu;
    compare_flags(c.abi,property,0x5du,1u);
    store8(c.memory,c.observe,0x393bc1u,esi+0xf8u,4u);
    store8(c.memory,c.observe,0x393bc8u,esi+0xf9u,3u);
    if(property!=0x5du) {
        low8(ecx,property&0xc0u);compare_flags(c.abi,ecx,0x40u,1u);
        if((ecx&0xffu)!=0x40u)return 1u;
        low8(ecx,property&0x30u);compare_flags(c.abi,ecx,0x10u,1u);
        if((ecx&0xffu)!=0x10u)return 1u;
        const auto object_kind=(property>>2u)&3u;
        low8(ecx,object_kind);logic_flags(c.abi,object_kind);
        store8(c.memory,c.observe,0x393bf5u,esi+0xf9u,object_kind);
        if(!object_kind)return 1u;
        if(object_kind<3u)store8(c.memory,c.observe,0x393c06u,esi+0xf8u,object_kind);
        low8(eax,property&3u);compare_flags(c.abi,eax,1u,1u);
        if((eax&0xffu)!=1u)return 1u;
    }

    store(c.memory,c.observe,0x393c1du,esi+0xe0u,u32(c.memory,esi+0xe0u)+1u);
    constexpr HeaderField length{0xfcu,0x393c2au,0x100u,0x393ca5u,{
        ReadSites{0x393c86u,0x393c89u,0x393c8cu,0x393c8du,0x393c93u,0x393c94u},
        ReadSites{0x393c60u,0x393c63u,0x393c67u,0x393c68u,0x393c6eu,0x393c6fu},
        ReadSites{0x393c3bu,0x393c3eu,0x393c42u,0x393c43u,0x393c49u,0x393c4au}},
        {0x393c9fu,0x393c7au,0x393c54u}};
    constexpr HeaderField padding{0x104u,0x393cb9u,0x108u,0x393d34u,{
        ReadSites{0x393d15u,0x393d18u,0x393d1bu,0x393d1cu,0x393d22u,0x393d23u},
        ReadSites{0x393cefu,0x393cf2u,0x393cf6u,0x393cf7u,0x393cfdu,0x393cfeu},
        ReadSites{0x393ccau,0x393ccdu,0x393cd1u,0x393cd2u,0x393cd8u,0x393cd9u}},
        {0x393d2eu,0x393d09u,0x393ce3u}};
    constexpr HeaderField sequence{0x10cu,0x393d48u,0x110u,0x393dc3u,{
        ReadSites{0x393da4u,0x393da7u,0x393daau,0x393dabu,0x393db1u,0x393db2u},
        ReadSites{0x393d7eu,0x393d81u,0x393d85u,0x393d86u,0x393d8cu,0x393d8du},
        ReadSites{0x393d59u,0x393d5cu,0x393d60u,0x393d61u,0x393d67u,0x393d68u}},
        {0x393dbdu,0x393d98u,0x393d72u}};
    if(!read_header_field(c,length_kind,length) || !read_header_field(c,padding_kind,padding) ||
        !read_header_field(c,sequence_kind,sequence))return short_read;
    return read_packet_time(c);
}

// 393AA3 parses an ASF packet header, including the original parity skip
// and the packet's original variable-width fields.
inline std::uint32_t read_header(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    eax=ebp+8u;ebx=1u;
    if(!packet_read(c,esi,eax,u32(c.memory,esi),1u,{0x393abau,0x393abeu,0x393abfu,0x393ac1u,0x393ac7u,0x393ac8u}))
        return short_read;
    store(c.memory,c.observe,0x393ad9u,esi+0xdcu,0u);
    store(c.memory,c.observe,0x393ae0u,esi+0xe0u,0u);
    eax=u32(c.memory,ebp+8u);low8(eax,u8(c.memory,eax));
    const auto flags=eax&0xffu;
    const bool corrected=flags&0x80u;
    store8(c.memory,c.observe,0x393af6u,esi+0xe8u,0u);
    ecx=unsigned(corrected);logic_flags(c.abi,ecx,4u);
    store(c.memory,c.observe,0x393b00u,esi+0xe4u,ecx);
    if(corrected) {
        logic_flags(c.abi,flags&0x10u);
        if(flags&0x10u) {
            store(c.memory,c.observe,0x393b0cu,esi+0xdcu,1u);
            return 0u;
        }
        logic_flags(c.abi,flags&0x60u);
        if(flags&0x60u)return 1u;
        const auto correction=flags&15u;
        compare_flags(c.abi,correction,2u,1u);
        store8(c.memory,c.observe,0x393b26u,esi+0xe8u,correction);
        if(correction!=2u)return 1u;
        c.push(0x393b2eu,3u);eax=c.pop();
        store(c.memory,c.observe,0x393b35u,esi+0xe0u,eax);
        ecx=u32(c.memory,esi)+eax;
        if(!packet_read(c,esi,ebp+8u,ecx,1u,{0x393b34u,0x393b3du,0x393b40u,0x393b41u,0x393b47u,0x393b48u}))
            return short_read;
    }
    return packet_fields(c);
}

inline void header(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x393aa3u,ebp);ebp=esp;c.push(0x393aa6u,esi);esi=u32(c.memory,ebp+8u);
    logic_flags(c.abi,esi,4u);
    if(!esi) {c.push(0x393aaeu,2u);eax=c.pop();}
    else {
        c.push(0x393ab6u,ebx);
        eax=read_header(c);
        if(!eax)logic_flags(c.abi,eax,4u);
        else if(eax==short_read) {c.push(0x393ad1u,short_read);eax=c.pop();}
        ebx=c.pop();
    }
    esi=c.pop();ebp=c.pop();pop_return(c.memory,c.abi,4u);
}

inline bool payload_object_offset(Call &c,unsigned kind) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    if(!kind)return true;
    constexpr std::array routes{
        ReadSites{0x393f70u,0x393f77u,0x393f7du,0x393f7eu,0x393f84u,0x393f85u},
        ReadSites{0x393f49u,0x393f50u,0x393f56u,0x393f57u,0x393f5du,0x393f5eu},
        ReadSites{0x393f23u,0x393f2au,0x393f30u,0x393f31u,0x393f37u,0x393f38u}};
    ecx=u32(c.memory,esi);eax=ecx+u32(c.memory,esi+0xe0u)+2u;
    const auto bytes=1u<<(kind-1u);
    if(!packet_read(c,esi,ebp+8u,eax,bytes,routes[kind-1u]))return false;
    eax=field_value(c.memory,u32(c.memory,ebp+8u),bytes);
    store(c.memory,c.observe,0x393f90u,esi+0x12cu,eax);
    return true;
}

inline bool payload_replication(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    edi=u8(c.memory,esi+0xf8u)+2u;
    const auto position=u32(c.memory,esi)+u32(c.memory,esi+0xe0u)+edi;
    eax=position;
    if(!packet_read(c,esi,ebp+8u,eax,1u,{0x393fa1u,0x393fabu,0x393fb0u,0x393fb1u,0x393fb7u,0x393fb8u}))
        return false;
    eax=u32(c.memory,ebp+8u);
    const auto replication=u8(c.memory,eax);low8(eax,replication);
    store(c.memory,c.observe,0x393fc2u,esi+0x134u,0xffffffffu);
    compare_flags(c.abi,replication,1u,1u);
    store8(c.memory,c.observe,0x393fcbu,esi+0x138u,replication);
    if(replication==1u) {
        store(c.memory,c.observe,0x393fd3u,esi+0x130u,0u);
        ecx=u32(c.memory,esi+0x12cu);
        store(c.memory,c.observe,0x393fe2u,esi+0x12cu,0u);
        store(c.memory,c.observe,0x393fe5u,esi+0x134u,ecx);
        store8(c.memory,c.observe,0x393febu,esi+0x141u,1u);
        eax=position+1u;
        if(!packet_read(c,esi,ebp+8u,eax,3u,{0x393ff5u,0x393ffeu,0x394004u,0x394005u,0x39400bu,0x39400cu}))
            return false;
        eax=u32(c.memory,ebp+8u);
        if(u8(c.memory,eax)) {
            if(u32(c.memory,esi+0xf4u)) {
                low16(eax,u16(c.memory,eax+1u));
                store16(c.memory,c.observe,0x394026u,ebp-4u,eax);
            } else store(c.memory,c.observe,0x39402cu,ebp-4u,0u);
        }
    } else if(replication>=8u) {
        eax=position+1u;
        if(!packet_read(c,esi,ebp+8u,eax,8u,{0x394039u,0x394042u,0x394048u,0x394049u,0x39404fu,0x394050u}))
            return false;
        eax=u32(c.memory,ebp+8u);ecx=u32(c.memory,eax);
        store(c.memory,c.observe,0x39405au,esi+0x130u,ecx);
        eax=u32(c.memory,eax+4u);
        store(c.memory,c.observe,0x394063u,esi+0x134u,eax);
        store8(c.memory,c.observe,0x394069u,esi+0x141u,0u);
    }
    return true;
}

inline std::uint32_t payload_length(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    const auto offset=u32(c.memory,esi+0xe0u);
    if(u32(c.memory,esi+0xf4u)) {
        const auto kind=u8(c.memory,esi+0x11au);
        if(kind==0u || kind>3u)return short_read;
        constexpr std::array routes{
            ReadSites{0x3940fbu,0x394105u,0x394109u,0x39410au,0x394110u,0x394111u},
            ReadSites{0x3940d5u,0x3940dfu,0x3940e3u,0x3940e4u,0x3940eau,0x3940ebu},
            ReadSites{0x3940b0u,0x3940bau,0x3940beu,0x3940bfu,0x3940c5u,0x3940c6u}};
        const auto bytes=1u<<(kind-1u);
        eax=u32(c.memory,esi)+offset+(ecx&0xffffu);
        if(!packet_read(c,esi,ebp+8u,eax,bytes,routes[kind-1u]))return short_read;
        eax=field_value(c.memory,u32(c.memory,ebp+8u),bytes);
    } else {
        eax=u32(c.memory,esi+0x100u);
        if(!eax)eax=u32(c.memory,esi+0xcu);
        ecx&=0xffffu;
        eax-=u32(c.memory,esi+0x110u)+ecx+offset;
    }
    if(!u16(c.memory,ebp-4u))store(c.memory,c.observe,0x394148u,ebp-4u,eax);
    store16(c.memory,c.observe,0x39414bu,esi+0x13au,eax);
    low16(ecx,u8(c.memory,esi+0x11bu));ecx+=eax;
    const auto extent=(u16(c.memory,esi+0x126u)+ecx)&0xffffu;
    store16(c.memory,c.observe,0x39415cu,esi+0x126u,extent);
    low16(eax,u16(c.memory,ebp-4u));
    store16(c.memory,c.observe,0x394167u,esi+0x13eu,eax);
    store(c.memory,c.observe,0x394175u,esi+0xe0u,offset+extent);
    eax=u32(c.memory,esi+0xe0u);ecx=u32(c.memory,esi+0xcu);
    compare_flags(c.abi,eax,ecx);
    if(eax>ecx)return 6u;
    if(eax==ecx) {
        eax=u32(c.memory,esi+0x120u)-1u;
        const auto index=u32(c.memory,esi+0x148u);
        compare_flags(c.abi,index,eax);
        if(index<eax)return 6u;
    }
    return 0u;
}

// 393EAB publishes one payload and advances the packet-local cursor after
// the original variable-width object and replication fields are known.
inline void payload(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x393eabu,ebp);ebp=esp;c.push(0x393eaeu,ecx);
    store(c.memory,c.observe,0x393eafu,ebp-4u,0u);
    c.push(0x393eb3u,esi);esi=u32(c.memory,ebp+8u);logic_flags(c.abi,esi,4u);
    std::uint32_t status=2u;
    if(esi) {
        const auto offset=u32(c.memory,esi+0xe0u);
        eax=u32(c.memory,esi)+offset;
        status=short_read;
        if(packet_read(c,esi,ebp+8u,eax,2u,{0x393ec5u,0x393eceu,0x393ed0u,0x393ed1u,0x393ed7u,0x393ed8u})) {
            store16(c.memory,c.observe,0x393ef0u,esi+0x124u,offset);
            eax=u32(c.memory,ebp+8u);
            low8(ecx,u8(c.memory,eax)&3u);
            store8(c.memory,c.observe,0x393effu,esi+0x128u,ecx);
            low8(eax,u8(c.memory,eax+1u));
            store8(c.memory,c.observe,0x393f08u,esi+0x129u,eax);
            const auto object_kind=u8(c.memory,esi+0xf9u);
            if(object_kind<=3u && payload_object_offset(c,object_kind)) {
                c.push(0x393f96u,edi);
                const bool replicated=payload_replication(c);
                if(replicated) {
                    low16(ecx,u8(c.memory,esi+0xf8u));
                    low16(eax,u8(c.memory,esi+0x138u));
                    ecx+=eax+3u;
                }
                edi=c.pop();
                if(replicated) {
                    store16(c.memory,c.observe,0x394085u,esi+0x126u,ecx);
                    status=payload_length(c);
                }
            }
        }
    }
    if(status) {c.push(status==2u?0x393ebbu:status==6u?0x39419du:0x393ee2u,status);eax=c.pop();}
    else {eax=0;logic_flags(c.abi,eax,4u);}
    esi=c.pop();esp=ebp;ebp=c.pop();pop_return(c.memory,c.abi,4u);
}
} // namespace halo2::native_tu15_sound::pcm_asf_packets

namespace halo2::native_tu15_sound {
inline std::span<const Kernel> pcm_asf_packet_kernels() {
    using namespace pcm_asf_packets;
    using source_eligibility::run;
    static constexpr Kernel entries[]{
        {0x393aa3u,run<header>,{0xf9u,0u,0xffu},true},
        {0x393eabu,run<payload>,{0xf9u,0u,0xffu},true},
    };
    return entries;
}
} // namespace halo2::native_tu15_sound
