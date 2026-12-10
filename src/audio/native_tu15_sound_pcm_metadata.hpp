#pragma once

#include "audio/native_tu15_sound_pcm_decoder.hpp"
#include "audio/native_tu15_sound_pcm_parser.hpp"

#include <algorithm>

namespace halo2::native_tu15_sound::pcm_parser {

constexpr std::uint32_t metadata_header_bytes=6u;
constexpr std::uint32_t metadata_row_bytes=14u;
constexpr std::uint32_t metadata_read_window=128u;

inline std::uint32_t allocate_metadata(Call &c,std::uint32_t bytes,std::uint32_t argument_site,
    std::uint32_t call_site) {
    c.push(argument_site,bytes);
    c.push(call_site,call_site+5u);
    c.owner(call_site,pcm_decoder::heap_allocate,0u);
    c.abi.gp[1]=c.pop();
    const auto result=c.abi.gp[0];
    logic_flags(c.abi,result,4u);
    return result;
}

inline void read_metadata(Call &c,std::uint32_t decoder,std::uint32_t position,std::uint32_t count,
    const std::array<std::uint32_t,6> &sites) {
    c.push(sites[0],c.abi.gp[5]-4u);
    c.push(sites[1],count);
    c.push(sites[2],position);
    c.push(sites[3],u32(c.memory,decoder+0xc0u));
    c.push(sites[4],decoder);
    c.push(sites[5],sites[5]+5u);
    c.owner(sites[5],0x391dcau,20u);
    compare_flags(c.abi,c.abi.gp[0],count);
}

inline void copy_metadata(Call &c,std::uint32_t count,std::uint32_t word_site,std::uint32_t byte_site) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    for(;count>=4u;count-=4u,esi+=4u,edi+=4u)
        store(c.memory,c.observe,word_site,edi,u32(c.memory,esi));
    for(;count;--count,++esi,++edi)
        store8(c.memory,c.observe,byte_site,edi,u8(c.memory,esi));
    ecx=0;
}

// For the short name, the borrowed window holds the name and the two words
// that follow it. Across windows, keep those four bytes outside the name
// allocation so its backing covers exactly the declared name length.
inline bool read_metadata_name(Call &c,std::uint32_t decoder,std::uint32_t table,std::uint32_t row,
    std::uint32_t &consumed,std::array<std::uint16_t,2> &trailer) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    const auto length=u16(c.memory,row);
    const auto output=u32(c.memory,row+2u);
    const auto total=length+4u;
    if(total<=metadata_read_window) {
        ecx=ebp-4u;
        eax=u32(c.memory,decoder)+consumed;
        read_metadata(c,decoder,eax,total,{0x3936b2u,0x3936b3u,0x3936b9u,0x3936bau,0x3936c0u,0x3936c1u});
        if(eax!=total)return false;
        consumed+=eax;
        esi=u32(c.memory,ebp-4u);
        edi=output;
        eax=length;
        copy_metadata(c,length,0x3936e5u,0x3936ecu);
        trailer={std::uint16_t(u16(c.memory,esi)),std::uint16_t(u16(c.memory,esi+2u))};
        return true;
    }
    for(std::uint32_t offset=0;offset<total;) {
        esi=decoder;edi=table;ecx=metadata_read_window;
        const auto count=std::min(metadata_read_window,total-offset);
        eax=u32(c.memory,decoder)+consumed;
        read_metadata(c,decoder,eax,count,{0x39365fu,0x393660u,0x393668u,0x393669u,0x39366fu,0x393670u});
        if(eax!=count)return false;
        consumed+=count;
        esi=u32(c.memory,ebp-4u);
        edi=output+offset;
        const auto name_bytes=std::min(count,offset<length?length-offset:0u);
        copy_metadata(c,name_bytes,0x39369eu,0x3936a9u);
        for(auto i=name_bytes;i<count;++i) {
            const auto trailer_byte=offset+i-length;
            trailer[trailer_byte/2u]|=std::uint16_t(u8(c.memory,esi+i-name_bytes)<<(8u*(trailer_byte%2u)));
        }
        offset+=count;
        edx=count;
    }
    return true;
}

inline bool read_metadata_value(Call &c,std::uint32_t decoder,std::uint32_t table,std::uint32_t row,
    std::uint32_t &consumed) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    const auto length=u16(c.memory,row+8u);
    const auto output=u32(c.memory,row+10u);
    esi=length;
    if(length<=metadata_read_window) {
        eax=decoder;ecx=u32(c.memory,decoder)+consumed;
        read_metadata(c,decoder,ecx,length,{0x3937e5u,0x3937eeu,0x3937efu,0x3937f0u,0x3937f6u,0x3937f7u});
        if(eax!=length)return false;
        consumed+=eax;
        esi=u32(c.memory,ebp-4u);edi=output;eax=length;
        copy_metadata(c,length,0x393817u,0x39381eu);
        return true;
    }
    for(std::uint32_t offset=0;offset<length;) {
        esi=length-offset;edi=table;
        const auto count=std::min(metadata_read_window,esi);
        eax=decoder;ecx=u32(c.memory,decoder)+consumed;
        read_metadata(c,decoder,ecx,count,{0x393790u,0x393794u,0x39379cu,0x39379du,0x3937a3u,0x3937a4u});
        if(eax!=count)return false;
        consumed+=eax;
        esi=u32(c.memory,ebp-4u);edi=output+offset;edx=count;
        copy_metadata(c,count,0x3937d1u,0x3937dcu);
        offset+=count;
    }
    return true;
}

inline std::uint32_t read_metadata_rows(Call &c,std::uint32_t decoder,std::uint32_t available) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    const auto table=allocate_metadata(c,metadata_header_bytes,0x39352eu,0x393530u);
    edi=table;
    store(c.memory,c.observe,0x39353du,decoder+0xa8u,table);
    if(!table)return 5u;

    // Decoder destruction already owns this table, including on a short read
    // or allocation failure. A reused CRT block can contain old pointers.
    if(u16(c.memory,table))store16(c.memory,c.observe,0x39353du,table,0u);
    if(u32(c.memory,table+2u))store(c.memory,c.observe,0x39353du,table+2u,0u);
    if(available<2u) {compare_flags(c.abi,available,2u);return 3u;}

    eax=ebp-4u;ebx=2u;
    read_metadata(c,decoder,u32(c.memory,decoder),2u,{0x39354bu,0x39354fu,0x393550u,0x393552u,0x393558u,0x393559u});
    if(eax!=2u)return 3u;
    eax=u32(c.memory,ebp-4u);
    low16(eax,u16(c.memory,eax));
    ebx=eax&0xffffu;
    if(ebx>0x7fffu) {compare_flags(c.abi,ebx,0x7fffu);return 3u;}
    const auto count=ebx;
    store16(c.memory,c.observe,0x39357eu,table,count);
    eax=count*metadata_row_bytes;
    const auto rows=allocate_metadata(c,eax,0x393586u,0x39358au);
    store(c.memory,c.observe,0x393592u,table+2u,rows);
    if(!rows) {
        if(count)store16(c.memory,c.observe,0x393592u,table,0u);
        return 5u;
    }
    for(std::uint32_t index=0;index<count;++index) {
        const auto row=rows+index*metadata_row_bytes;
        if(u32(c.memory,row+2u))store(c.memory,c.observe,0x393592u,row+2u,0u);
        if(u32(c.memory,row+10u))store(c.memory,c.observe,0x393592u,row+10u,0u);
    }

    std::uint32_t consumed=2u;
    for(std::uint32_t index=0;index<count;++index) {
        if(available-consumed<2u) {compare_flags(c.abi,available-consumed,2u);return 3u;}
        edi=table;
        eax=u32(c.memory,decoder)+consumed;
        read_metadata(c,decoder,eax,2u,{0x3935b3u,0x3935b9u,0x3935bbu,0x3935bcu,0x3935c2u,0x3935c3u});
        if(eax!=2u)return 3u;
        ebx=index*metadata_row_bytes;
        const auto row=rows+ebx;
        consumed+=2u;
        const auto name_size=u16(c.memory,u32(c.memory,ebp-4u));
        store16(c.memory,c.observe,0x3935e8u,row,name_size);
        eax=row;ecx=name_size+4u;
        compare_flags(c.abi,available-consumed,ecx);
        if(name_size>0x7fffu || available-consumed<ecx)return 3u;
        store(c.memory,c.observe,0x393604u,row+2u,0u);
        eax=name_size;
        const auto name=allocate_metadata(c,eax,0x39360fu,0x393610u);
        ecx=rows;
        store(c.memory,c.observe,0x393619u,row+2u,name);
        eax=row;
        if(!name)return 5u;

        eax=name_size+4u;ecx=metadata_read_window;
        std::array<std::uint16_t,2> trailer{};
        if(!read_metadata_name(c,decoder,table,row,consumed,trailer))return 3u;
        edi=table;
        eax=row;
        store16(c.memory,c.observe,0x393710u,row+6u,trailer[0]);
        store16(c.memory,c.observe,0x393721u,row+8u,trailer[1]);
        ecx=trailer[1];
        compare_flags(c.abi,available-consumed,ecx);
        if(ecx>0x7fffu || available-consumed<ecx)return 3u;
        store(c.memory,c.observe,0x39373cu,row+10u,0u);
        eax=trailer[1];
        const auto value=allocate_metadata(c,eax,0x393748u,0x393749u);
        ecx=rows;
        store(c.memory,c.observe,0x393752u,row+10u,value);
        eax=row;
        if(!value)return 5u;

        if(!read_metadata_value(c,decoder,table,row,consumed))return 3u;
        ecx=trailer[1];
        eax=index+1u;esi=decoder;
    }
    return 0u;
}

inline void extended_content_description(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x393507u,ebp);ebp=esp;esp-=0x24u;
    c.push(0x39350du,esi);esi=u32(c.memory,ebp+8u);
    logic_flags(c.abi,esi,4u);
    if(!esi) {c.push(0x393515u,2u);eax=c.pop();}
    else {
        const auto declared=u32(c.memory,ebp+0xcu);
        const auto available=declared-24u;
        store(c.memory,c.observe,0x39351du,ebp+0xcu,available);
        c.push(0x393521u,ebx);ebx=esi+0xa8u;
        const auto existing=u32(c.memory,ebx);
        compare_flags(c.abi,existing,0u);
        c.push(0x39352bu,edi);
        std::uint32_t status=3u;
        if(declared>=24u)status=existing?0u:read_metadata_rows(c,esi,available);
        if(status) {c.push(status==5u?0x393541u:0x393851u,status);eax=c.pop();}
        else {
            store(c.memory,c.observe,0x3935a2u,esi,u32(c.memory,esi)+available);
            eax=0;logic_flags(c.abi,eax,4u);
        }
        edi=c.pop();ebx=c.pop();
    }
    esi=c.pop();esp=ebp;ebp=c.pop();pop_return(c.memory,c.abi,8u);
}

} // namespace halo2::native_tu15_sound::pcm_parser

namespace halo2::native_tu15_sound {
inline std::span<const Kernel> pcm_metadata_kernels() {
    static constexpr Kernel entries[]{
        {0x393507u,source_eligibility::run<pcm_parser::extended_content_description>,{0xf9u,0u,0u},true},
    };
    return entries;
}
} // namespace halo2::native_tu15_sound
