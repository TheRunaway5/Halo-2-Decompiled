#pragma once

#include "audio/native_tu15_sound_sdk_stop.hpp"

namespace halo2::native_tu15_sound::sdk_packet_dma {
using source_eligibility::Call;
using source_eligibility::compare_flags;
using source_eligibility::logic_flags;
using source_eligibility::low8;

inline void save_flags(Call &c,const Flags &flags) {
    c.abi.eflags=(c.abi.eflags&~0x8d5u)|flags.bits();
}

// An entry keeps the same identity as it moves between the active,
// hardware-buffer, completion and free lists.
inline void move_to_tail(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    eax=argument(c.memory,c.abi,1);
    ecx=u32(c.memory,eax);edx=u32(c.memory,eax+4u);
    store(c.memory,c.observe,0x3886fbu,ecx+4u,edx);
    ecx=u32(c.memory,eax+4u);edx=u32(c.memory,eax);
    store(c.memory,c.observe,0x388703u,ecx,edx);
    ecx=argument(c.memory,c.abi,0);
    store(c.memory,c.observe,0x388709u,eax,ecx);
    edx=u32(c.memory,ecx+4u);
    store(c.memory,c.observe,0x38870eu,eax+4u,edx);
    store(c.memory,c.observe,0x388711u,ecx+4u,eax);
    ecx=u32(c.memory,eax+4u);
    store(c.memory,c.observe,0x388717u,ecx,eax);
    pop_return(c.memory,c.abi,8u);
}

inline void move_first_to_tail(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    eax=argument(c.memory,c.abi,1);
    c.push(0x3894d0u,esi);esi=u32(c.memory,eax);
    compare_flags(c.abi,esi,eax);
    if(esi!=eax) {
        c.push(0x3894d7u,esi);
        c.push(0x3894d8u,u32(c.memory,esp+0xcu));
        c.push(0x3894dcu,0x3894e1u);move_to_tail(c);
    }
    eax=esi;esi=c.pop();
    pop_return(c.memory,c.abi,8u);
}

inline void publish_completion(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x389488u,ebp);ebp=esp;
    eax=u32(c.memory,ebp+8u);ecx=u32(c.memory,eax+8u);
    logic_flags(c.abi,ecx,4u);
    if(ecx) {
        edx=u32(c.memory,ebp+0xcu);
        store(c.memory,c.observe,0x389498u,ecx,edx);
    }
    ecx=u32(c.memory,eax+0xcu);edx=u32(c.memory,ebp+0x18u);
    logic_flags(c.abi,ecx,4u);
    if(ecx)store(c.memory,c.observe,0x3894a4u,ecx,edx);
    const auto callback=u32(c.memory,ebp+0x10u);
    compare_flags(c.abi,callback,0u);
    if(callback) {
        c.push(0x3894acu,edx);c.push(0x3894adu,u32(c.memory,eax+0x10u));
        c.push(0x3894b0u,u32(c.memory,ebp+0x14u));
        c.push(0x3894b3u,0x3894b6u);c.owner(0x3894b3u,callback,12u);
    } else {
        eax=u32(c.memory,eax+0x10u);
        logic_flags(c.abi,eax,4u);
        if(eax) {
            c.push(0x3894bfu,0u);c.push(0x3894c1u,eax);
            c.push(0x3894c2u,0x3894c8u);c.owner(0x3894c2u,u32(c.memory,0x41b724u),8u);
        }
    }
    ebp=c.pop();pop_return(c.memory,c.abi,20u);
}

inline void retire_packet(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x389930u,ebx);c.push(0x389931u,esi);
    esi=u32(c.memory,esp+0xcu);eax=u32(c.memory,esi+0x24u);
    compare_flags(c.abi,eax,0x8000000au);
    c.push(0x38993eu,edi);ebx=ecx;
    if(eax!=0x8000000au)store(c.memory,c.observe,0x389943u,esp+0x14u,eax);
    c.push(0x389947u,1u);c.push(0x389949u,u32(c.memory,esi+0xcu));
    edi=esi+8u;c.push(0x38994fu,u32(c.memory,edi));
    c.push(0x389951u,0x389957u);c.owner(0x389951u,u32(c.memory,0x41b7c0u),12u);
    c.push(0x389957u,u32(c.memory,esp+0x14u));eax=u32(c.memory,ebx+0x80u);
    c.push(0x389961u,u32(c.memory,eax+0xc4u));c.push(0x389967u,u32(c.memory,eax+0xc0u));
    c.push(0x38996du,u32(c.memory,esi+0xcu));c.push(0x389970u,edi);
    c.push(0x389971u,0x389976u);publish_completion(c);
    edi=c.pop();esi=c.pop();ebx=c.pop();
    pop_return(c.memory,c.abi,8u);
}

// Hardware completion first moves entries to the completion list. Its
// dispatcher returns each entry to the free list before unpin/notification.
inline void complete_list(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x389b50u,ebp);ebp=esp;
    c.push(0x389b53u,ecx);c.push(0x389b54u,ecx);
    const auto scope=ebp-8u;
    store(c.memory,c.observe,0x389b55u,scope+4u,0u);
    logic_flags(c.abi,0u,4u);
    c.push(0x389b59u,ebx);c.push(0x389b5au,esi);
    esi=u32(c.memory,ebp+8u);c.push(0x389b5eu,edi);edi=ecx;
    ecx=scope;ebx=edi+0xb8u;
    c.push(0x389b6au,0x389b6fu);sdk_stop::enter_device_scope(c);
    compare_flags(c.abi,ebx,esi);
    c.push(0x389b71u,esi);
    if(ebx==esi) {
        do {
            eax=edi+0xb0u;c.push(0x389b90u,eax);
            c.push(0x389b91u,0x389b96u);move_first_to_tail(c);
            ecx=scope;ebx=eax;
            c.push(0x389b9bu,0x389ba0u);sdk_stop::leave_device_scope(c);
            compare_flags(c.abi,ebx,esi);
            if(ebx==esi)break;
            c.push(0x389b76u,u32(c.memory,ebp+0xcu));ecx=edi;c.push(0x389b7bu,ebx);
            c.push(0x389b7cu,0x389b81u);retire_packet(c);
            ecx=scope;c.push(0x389b84u,0x389b89u);sdk_stop::enter_device_scope(c);
            c.push(0x389b89u,esi);
        }while(true);
    } else {
        do {
            c.push(0x389badu,ebx);c.push(0x389baeu,0x389bb3u);move_first_to_tail(c);
            compare_flags(c.abi,eax,esi);
            if(eax==esi)break;
            ecx=u32(c.memory,ebp+0xcu);
            store(c.memory,c.observe,0x389ba9u,eax+0x24u,ecx);c.push(0x389bacu,esi);
        }while(true);
        ecx=scope;c.push(0x389bbau,0x389bbfu);sdk_stop::leave_device_scope(c);
    }
    edi=c.pop();esi=c.pop();ebx=c.pop();esp=ebp;ebp=c.pop();
    pop_return(c.memory,c.abi,8u);
}

inline void notify_stream(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x389bc6u,esi);esi=ecx;
    const auto state=u8(c.memory,esi+0x12u)&3u;
    low8(eax,state);compare_flags(c.abi,state,3u,1u);
    if(state!=3u) {
        eax=u32(c.memory,esi);c.push(0x389bd4u,2u);
        c.push(0x389bd6u,0x389bd9u);c.owner(0x389bd6u,u32(c.memory,eax+0x20u),4u);
    }
    c.push(0x389bd9u,0x8000000au);
    eax=esi+0xb8u;c.push(0x389be4u,eax);ecx=esi;
    c.push(0x389be7u,0x389becu);complete_list(c);
    esi=c.pop();pop_return(c.memory,c.abi);
}

// 389C1B clears only the selected hardware buffer, publishes its completed
// entries, and rotates the notifier index. Notification follows separately.
inline void complete_buffer(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x389c1bu,ebp);ebp=esp;
    c.push(0x389c1eu,ecx);c.push(0x389c1fu,ecx);
    const auto scope=ebp-8u;
    store(c.memory,c.observe,0x389c20u,scope+4u,0u);
    logic_flags(c.abi,0u,4u);
    c.push(0x389c24u,ebx);c.push(0x389c25u,esi);esi=ecx;
    ecx=scope;c.push(0x389c2bu,0x389c30u);sdk_stop::enter_device_scope(c);
    eax=u32(c.memory,ebp+8u);ecx=(eax+9u)<<4u;ebx=ecx+esi;
    const auto segments=u32(c.memory,ebx);
    compare_flags(c.abi,segments,0u);
    if(segments) {
        ecx=u8(c.memory,esi+0x64u);edx=ecx*2u;
        c.push(0x389c4cu,edi);
        do {
            edi=u32(c.memory,0xfe820010u)>>2u;
            compare_flags(c.abi,edi,edx);
        }while(edi<edx);
        const auto counter=ebp+8u;
        store(c.memory,c.observe,0x389c5au,counter,0u);
        logic_flags(c.abi,ecx,4u);
        if(ecx) {
            edi=esi+0xcu;
            do {
                ecx=u16(c.memory,edi);edx=((eax+ecx*2u)<<12u)&0xffff00u;
                logic_flags(c.abi,eax,4u);
                store(c.memory,c.observe,0x389c76u,0xfe8202f8u,ecx);
                store(c.memory,c.observe,eax?0x389c86u:0x389c7eu,eax?0xfe82035cu:0xfe820320u,edx);
                const auto count=u32(c.memory,counter)+1u;
                store(c.memory,c.observe,0x389c8cu,counter,count);
                ecx=u8(c.memory,esi+0x64u);edi+=2u;
                compare_flags(c.abi,count,ecx);
                if(count>=ecx)break;
            }while(true);
        }
        c.push(0x389c9au,u32(c.memory,ebp+0xcu));
        Flags flags;flags.load(c.abi.eflags);eax=flags.shift(eax,4u,4u);save_flags(c,flags);
        edi=eax+esi;eax=edi+0x88u;
        c.push(0x389ca9u,eax);ecx=esi;
        c.push(0x389cacu,0x389cb1u);complete_list(c);
        store(c.memory,c.observe,0x389cb1u,edi+0x94u,0u);
        store(c.memory,c.observe,0x389cb8u,ebx,0u);
        store(c.memory,c.observe,0x389cbbu,esi+0x194u,u32(c.memory,esi+0x194u)-1u);
        eax=esi+0x190u;ecx=(u32(c.memory,eax)-1u)&1u;logic_flags(c.abi,ecx,4u);
        store(c.memory,c.observe,0x389ccdu,eax,ecx);
        edi=c.pop();
    }
    ecx=scope;c.push(0x389cd3u,0x389cd8u);sdk_stop::leave_device_scope(c);
    esi=c.pop();ebx=c.pop();esp=ebp;ebp=c.pop();pop_return(c.memory,c.abi,8u);
}

inline void bytes_to_samples(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.visit(0x389505u);ecx=u32(c.memory,ecx+0x70u);
    c.visit(0x389508u);eax=argument(c.memory,c.abi,0);
    c.visit(0x38950cu);edx=0u;logic_flags(c.abi,edx,4u);
    c.visit(0x38950eu);
    const auto align=u32(c.memory,ecx+0x14u);
    if(!align)throw FormatError("DirectSound packet format has zero block alignment");
    edx=eax%align;eax/=align;
    c.visit(0x389511u);const auto format=u16(c.memory,ecx+0xcu);
    compare_flags(c.abi,format,0x69u,2u);
    c.visit(0x389516u);
    if(format==0x69u) {
        c.visit(0x389518u);
        Flags flags;flags.load(c.abi.eflags);eax=flags.shift(eax,6u,4u);save_flags(c,flags);
    }
    c.visit(0x38951bu);pop_return(c.memory,c.abi,4u);
}

inline void samples_to_bytes(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.visit(0x38951eu);ecx=u32(c.memory,ecx+0x70u);
    c.visit(0x389521u);const auto format=u16(c.memory,ecx+0xcu);compare_flags(c.abi,format,0x69u,2u);
    c.visit(0x389526u);
    std::int64_t wide;
    if(format==0x69u) {
        c.visit(0x389528u);eax=argument(c.memory,c.abi,0u);
        c.visit(0x38952cu);eax>>=6u;
        c.visit(0x38952fu);wide=std::int64_t(std::bit_cast<std::int32_t>(eax))*
            std::bit_cast<std::int32_t>(u32(c.memory,ecx+0x14u));
    } else {
        c.visit(0x389535u);eax=u32(c.memory,ecx+0x14u);
        c.visit(0x389538u);wide=std::int64_t(std::bit_cast<std::int32_t>(eax))*
            std::bit_cast<std::int32_t>(argument(c.memory,c.abi,0u));
    }
    eax=std::uint32_t(wide);
    logic_flags(c.abi,eax,4u);
    if(wide!=std::bit_cast<std::int32_t>(eax))c.abi.eflags|=0x801u;
    if(format==0x69u)c.visit(0x389533u);
    c.visit(0x38953du);pop_return(c.memory,c.abi,4u);
}

// Map exactly the physically contiguous prefix. The kernel's page lookup
// owns translation. The source routine detects where contiguity ends.
inline void map_packet_range(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x38e668u,ebp);ebp=esp;
    c.push(0x38e66bu,ecx);
    const auto result=ebp-4u,source=ebp+8u,bytes=ebp+0xcu,extent=ebp+0x14u;
    const auto import=0x41b7bcu;
    c.push(0x38e66cu,u32(c.memory,source));c.push(0x38e66fu,0x38e675u);
    c.owner(0x38e66fu,u32(c.memory,import),4u);
    ecx=u32(c.memory,ebp+0x10u);edx=eax;
    eax=u32(c.memory,source)&0xfffu;
    logic_flags(c.abi,ecx,4u);
    store(c.memory,c.observe,0x38e684u,result,edx);
    if(ecx)store(c.memory,c.observe,0x38e689u,ecx,eax);
    const auto output=u32(c.memory,extent);
    compare_flags(c.abi,output,0u);
    if(output) {
        c.push(0x38e691u,esi);c.push(0x38e692u,edi);edi=0x1000u;esi=edi-eax;
        compare_flags(c.abi,esi,u32(c.memory,bytes));
        if(esi<u32(c.memory,bytes)) {
            Flags flags;eax=flags.minus(u32(c.memory,source),edx,4u);save_flags(c,flags);
            c.push(0x38e6a6u,ebx);ebx=esi+edx;
            store(c.memory,c.observe,0x38e6aau,source,eax);
            do {
                eax=flags.plus(eax,ebx,4u);save_flags(c,flags);
                c.push(0x38e6b4u,eax);c.push(0x38e6b5u,0x38e6bbu);
                c.owner(0x38e6b5u,u32(c.memory,import),4u);
                compare_flags(c.abi,ebx,eax);
                if(ebx!=eax)break;
                esi+=edi;ebx+=edi;
                compare_flags(c.abi,esi,u32(c.memory,bytes));
                if(esi>=u32(c.memory,bytes))break;
                eax=u32(c.memory,source);
            }while(true);
            compare_flags(c.abi,esi,u32(c.memory,bytes));ebx=c.pop();
        }
        if(esi>=u32(c.memory,bytes))esi=u32(c.memory,bytes);
        eax=u32(c.memory,extent);edi=c.pop();
        store(c.memory,c.observe,0x38e6d5u,eax,esi);esi=c.pop();
    }
    eax=u32(c.memory,result);esp=ebp;ebp=c.pop();pop_return(c.memory,c.abi,16u);
}

// Program one scatter/gather entry for each hardware voice sharing this
// stream. Byte-to-sample conversion rounds down to complete format blocks.
inline void build_buffer_segments(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x3896f8u,ebp);ebp=esp;esp-=0x24u;
    const auto length=ebp-4u,used=ebp-8u,start=ebp-0xcu,physical=ebp-0x10u,count=ebp-0x14u;
    const auto size=ebp-0x18u,limit=ebp-0x1cu,samples=ebp-0x20u,stride=ebp-0x24u;
    eax=u32(c.memory,ebp+8u);store(c.memory,c.observe,0x389701u,used,0u);
    c.push(0x389705u,ebx);c.push(0x389706u,esi);esi=u32(c.memory,ebp+0xcu);
    eax<<=4u;c.push(0x38970du,edi);edi=ecx;ebx=eax+edi+0x88u;
    eax=u32(c.memory,esi+8u);store(c.memory,c.observe,0x38971au,start,eax);
    eax=u32(c.memory,esi+0xcu);store(c.memory,c.observe,0x389720u,length,eax);
    eax=u32(c.memory,esi+0x20u);logic_flags(c.abi,eax,4u);
    if(eax) {
        store(c.memory,c.observe,0x38972au,start,u32(c.memory,start)+eax);
        store(c.memory,c.observe,0x38972du,length,u32(c.memory,length)-eax);
    }
    c.push(0x389730u,0xffffu);ecx=edi;
    c.push(0x389737u,0x38973cu);samples_to_bytes(c);
    compare_flags(c.abi,u32(c.memory,length),0u);
    store(c.memory,c.observe,0x389740u,limit,eax);
    if(u32(c.memory,length)) {
        do {
            const auto segments=u32(c.memory,ebx+8u);
            compare_flags(c.abi,segments,0x10u);
            if(segments>=0x10u)break;
            Flags flags;eax=u32(c.memory,used);
            ecx=u32(c.memory,length)-eax;compare_flags(c.abi,ecx,u32(c.memory,limit));
            if(ecx>=u32(c.memory,limit))ecx=u32(c.memory,limit);
            edx=size;c.push(0x389766u,edx);c.push(0x389767u,0u);c.push(0x389769u,ecx);
            ecx=flags.plus(u32(c.memory,start),eax,4u);save_flags(c,flags);
            c.push(0x38976fu,ecx);c.push(0x389770u,0x389775u);map_packet_range(c);
            c.push(0x389775u,u32(c.memory,size));ecx=edi;
            store(c.memory,c.observe,0x38977au,physical,eax);
            c.push(0x38977du,0x389782u);bytes_to_samples(c);
            c.push(0x389782u,eax);ecx=edi;
            store(c.memory,c.observe,0x389785u,samples,eax);
            c.push(0x389788u,0x38978du);samples_to_bytes(c);
            const auto sample_count=u32(c.memory,samples);compare_flags(c.abi,sample_count,0u);
            store(c.memory,c.observe,0x389791u,size,eax);
            if(!sample_count)break;
            eax=u32(c.memory,edi+0x80u);
            eax=std::uint32_t(u8(c.memory,eax+0xfu))/4u;edx=0;ecx=8u;
            c.push(0x3897a7u,8u);ecx=c.pop();
            store(c.memory,c.observe,0x3897acu,stride,eax);
            ecx=std::uint32_t(u8(c.memory,edi+0x64u))*3u;
            do {
                edx=u32(c.memory,0xfe820010u)>>2u;
                compare_flags(c.abi,edx,ecx);
            }while(edx<ecx);
            store(c.memory,c.observe,0x3897c3u,count,0u);
            logic_flags(c.abi,eax,4u);
            if(eax) {
                eax=edi+0xcu;
                do {
                    const auto voice=u16(c.memory,eax),slot=u32(c.memory,ebp+8u);
                    esi=(u32(c.memory,edi+0x84u)&0xffff0000u)|u32(c.memory,samples);
                    const auto segment=((slot+voice*2u)<<4u)+u32(c.memory,ebx+8u);
                    edx=segment;ecx=segment&0x3fffc0u;
                    store(c.memory,c.observe,0x3897f4u,0xfe820190u,ecx);
                    ecx=u32(c.memory,physical);edx&=0x3fu;
                    store(c.memory,c.observe,0x389800u,0xfe820600u+edx*8u,ecx);
                    ecx=u32(c.memory,stride);
                    store(c.memory,c.observe,0x38980au,physical,u32(c.memory,physical)+ecx);
                    const auto channels=u32(c.memory,count)+1u;
                    store(c.memory,c.observe,0x38980du,count,channels);
                    store(c.memory,c.observe,0x389810u,0xfe820604u+edx*8u,esi);
                    ecx=u8(c.memory,edi+0x64u);eax+=2u;
                    compare_flags(c.abi,channels,ecx);
                    if(channels>=ecx)break;
                }while(true);
                esi=u32(c.memory,ebp+0xcu);
            }
            eax=u32(c.memory,size);
            store(c.memory,c.observe,0x389828u,used,u32(c.memory,used)+eax);
            store(c.memory,c.observe,0x38982bu,ebx+0xcu,u32(c.memory,ebx+0xcu)+eax);
            eax=u32(c.memory,used);
            store(c.memory,c.observe,0x389831u,ebx+8u,u32(c.memory,ebx+8u)+1u);
            compare_flags(c.abi,eax,u32(c.memory,length));
            if(eax>=u32(c.memory,length))break;
        }while(true);
        eax=u32(c.memory,used);compare_flags(c.abi,eax,u32(c.memory,length));
    }
    if(eax>=u32(c.memory,length) || !u32(c.memory,length)) {
        c.push(0x389845u,esi);c.push(0x389846u,ebx);c.push(0x389847u,0x38984cu);move_to_tail(c);
        eax=u32(c.memory,used);
    } else {
        Flags flags;const auto new_cursor=flags.plus(u32(c.memory,esi+0x20u),eax,4u);save_flags(c,flags);
        store(c.memory,c.observe,0x389851u,esi+0x20u,new_cursor);
    }
    edi=c.pop();esi=c.pop();ebx=c.pop();esp=ebp;ebp=c.pop();pop_return(c.memory,c.abi,8u);
}

inline void submit_buffer(Call &c) {
    auto &[eax,ecx,edx,ebx,esp,ebp,esi,edi]=c.abi.gp;
    c.push(0x38985bu,ebp);ebp=esp;c.push(0x38985eu,ecx);c.push(0x38985fu,esi);esi=ecx;
    eax=u8(c.memory,esi+0x64u);ecx=eax*2u;
    do {
        edx=u32(c.memory,0xfe820010u)>>2u;
        compare_flags(c.abi,edx,ecx);
    }while(edx<ecx);
    const auto count=ebp-4u;
    store(c.memory,c.observe,0x389876u,count,0u);
    logic_flags(c.abi,eax,4u);edx=u32(c.memory,ebp+8u);c.push(0x38987fu,edi);
    if(eax) {
        eax=esi+((edx+9u)<<4u);
        store(c.memory,c.observe,0x38988au,ebp+8u,eax);
        edi=esi+0xcu;c.push(0x389890u,ebx);
        do {
            eax=u16(c.memory,edi);ebx=u32(c.memory,u32(c.memory,ebp+8u))&0xffu;
            ecx=(((edx+eax*2u)<<12u)&0xffff00u)|ebx;
            logic_flags(c.abi,edx,4u);
            store(c.memory,c.observe,0x3898afu,0xfe8202f8u,eax);
            store(c.memory,c.observe,edx?0x3898beu:0x3898b6u,edx?0xfe82035cu:0xfe820320u,ecx);
            const auto index=u32(c.memory,count)+1u;
            store(c.memory,c.observe,0x3898c4u,count,index);
            eax=u8(c.memory,esi+0x64u);edi+=2u;compare_flags(c.abi,index,eax);
            if(index>=eax)break;
        }while(true);
        ebx=c.pop();
    }
    ecx=u32(c.memory,esi+0x68u);eax=edx<<4u;
    store8(c.memory,c.observe,0x3898dbu,ecx+eax+0xfu,0x80u);
    eax=esi+0x194u;ecx=u32(c.memory,eax);logic_flags(c.abi,ecx,4u);
    edi=ecx+1u;store(c.memory,c.observe,0x3898edu,eax,edi);edi=c.pop();
    if(!ecx)store(c.memory,c.observe,0x3898f2u,esi+0x190u,edx);
    eax=u32(c.memory,esi+0x80u);
    const auto notify=u8(c.memory,eax+0xbu)&0x40u;logic_flags(c.abi,notify);
    if(!notify) {
        eax=u32(c.memory,esi);
        c.push(0x389906u,0u);c.push(0x389908u,0u);c.push(0x38990au,0u);c.push(0x38990cu,2u);
        ecx=esi;c.push(0x389910u,0x389913u);c.owner(0x389910u,u32(c.memory,eax+0x1cu),16u);
    }
    ecx=esi;c.push(0x389915u,0x38991au);c.owner(0x389915u,0x38c3e3u,0u);
    eax=u16(c.memory,esi+0x12u)&0xfffffbffu;logic_flags(c.abi,eax,4u);
    c.push(0x389923u,eax);ecx=esi;
    c.push(0x389926u,0x38992bu);c.owner(0x389926u,0x38b2dau,4u);
    esi=c.pop();esp=ebp;ebp=c.pop();pop_return(c.memory,c.abi,4u);
}
} // namespace halo2::native_tu15_sound::sdk_packet_dma

namespace halo2::native_tu15_sound {
inline std::span<const Kernel> sdk_packet_dma_kernels() {
    using source_eligibility::run;
    static constexpr Kernel entries[]{
        {0x389488u,run<sdk_packet_dma::publish_completion>,{0xffu,0u,0xffu},true},
        {0x3894ccu,run<sdk_packet_dma::move_first_to_tail>,{0xffu,0u,0xffu}},
        {0x389505u,run<sdk_packet_dma::bytes_to_samples>,{0xffu,0u,0xffu}},
        {0x38951eu,run<sdk_packet_dma::samples_to_bytes>,{0xffu,0u,0xffu}},
        {0x3896f8u,run<sdk_packet_dma::build_buffer_segments>,{0xffu,0u,0xffu},true},
        {0x38985bu,run<sdk_packet_dma::submit_buffer>,{0xffu,0u,0xffu},true},
        {0x389930u,run<sdk_packet_dma::retire_packet>,{0xffu,0u,0xffu},true},
        {0x389b50u,run<sdk_packet_dma::complete_list>,{0xffu,0u,0xffu},true},
        {0x389bc6u,run<sdk_packet_dma::notify_stream>,{0xffu,0u,0xffu},true},
        {0x389c1bu,run<sdk_packet_dma::complete_buffer>,{0xffu,0u,0xffu},true},
        {0x38e668u,run<sdk_packet_dma::map_packet_range>,{0xffu,0u,0xffu},true},
    };
    return entries;
}
} // namespace halo2::native_tu15_sound
