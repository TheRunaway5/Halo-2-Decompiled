#pragma once

#include "physics/runtime/native_tu15_page_retire_abi.hpp"

namespace halo2::native_campaign_map_retirement_tu15 {

template<class State> class MapGeometryRetirement {
    using Word=std::uint32_t;
    enum Register : unsigned {eax,ecx,edx,ebx,esp,ebp,esi,edi};
    static constexpr Word none=0xffffffffu,render_pool=0x4f7220u,render_links=0x4f721cu;
    State &s;
    decltype(State::gp) &g;
    decltype(State::flags) &flags;

    Word read(Word address,unsigned width=4) {return physics_step_detail::r(s.memory,address,width);}
    void store(Word pc,Word address,Word value,unsigned width=4) {
        s.instruction_literal(pc);
        physics_step_detail::w(s.memory,s.observe,pc,address,width,value);
    }
    void push(Word pc,Word value) {s.instruction_literal(pc);s.push(pc,value);}
    void byte(unsigned reg,Word value) {g[reg]=(g[reg]&0xffffff00u)|value;}
    void ret(unsigned args=0) {s.pop();g[esp]+=args;}
    Word render_offset(Word datum) {return flags.shift(flags.logic(datum&0xffff,4),6u,4);}

    // The two original loops share the same occupied-slot scan. Each RET
    // preserves the last comparison and the volatile registers of that scan.
    bool occupied() {
        g[esi]=read(g[ebp]+0x38u);
        flags.minus(g[eax],g[esi],4);
        if(flags.sf==flags.of)return false;
        g[edx]=read(g[ebp]+0x48u);
        do {
            g[ecx]=flags.logic(g[eax]&31u,4);
            g[ebx]=flags.shift(1u,g[ecx],4);
            g[ecx]=flags.right(g[eax],5u,4,true);
            flags.logic(read(g[edx]+g[ecx]*4u)&g[ebx],4);
            if(!flags.zf)return true;
            g[eax]=flags.increment(g[eax],4,false);
            flags.minus(g[eax],g[esi],4);
        } while(flags.sf!=flags.of);
        return false;
    }

    // 180480 clears the per-record use bits and the two owning counters.
    void clear_render_flags() {
        push(0x180480u,g[ebp]);
        g[ebp]=read(render_pool);
        byte(eax,read(g[ebp]+0x29u,1));
        if(flags.logic(g[eax]&0xffu,1)) {
            push(0x18048eu,g[edi]);g[edi]=read(render_links);
            push(0x180495u,g[ebx]);g[eax]=none;push(0x18049bu,g[esi]);
            for(;;) {
                g[eax]=flags.increment(g[eax],4,false);
                if(flags.sf || !occupied())break;
                flags.minus(g[eax],none,4);
                g[ecx]=flags.product(read(g[ebp]+0x24u),g[eax]);g[edx]=read(g[ebp]+0x44u);
                g[ecx]=flags.plus(g[ecx],g[edx],4);
                if(!g[ecx])break;
                byte(edx,read(g[ecx]+2u,1));
                if(flags.logic(g[edx]&1u,1)) {
                    byte(edx,flags.logic(g[edx]&0xfeu,1));
                    store(0x1804efu,g[ecx]+2u,g[edx]&0xffu,1);
                    const auto count=g[edi]+0x3804u;
                    store(0x1804f2u,count,flags.increment(read(count),4,true));
                }
                byte(edx,read(g[esp]+0x14u,1));
                if(!flags.logic(g[edx]&0xffu,1))continue;
                byte(edx,read(g[ecx]+2u,1));
                if(flags.logic(g[edx]&2u,1)) {
                    byte(edx,flags.logic(g[edx]&0xfdu,1));
                    store(0x18050bu,g[ecx]+2u,g[edx]&0xffu,1);
                    const auto count=g[edi]+0x3808u;
                    store(0x18050eu,count,flags.increment(read(count),4,true));
                }
            }
            g[esi]=s.pop();g[ebx]=s.pop();g[edi]=s.pop();
        }
        g[ebp]=s.pop();ret(4);
    }

    // 1806F0 unlinks a cache row from the active render list and tail-calls
    // the same native datum release used by the owning geometry page pool.
    void retire_render_row() {
        g[edx]=read(render_pool);push(0x1806f6u,g[esi]);
        g[ecx]=flags.logic(g[eax]&0xffffu,4);
        push(0x1806ffu,g[edi]);g[edi]=read(g[edx]+0x44u);
        g[ecx]=flags.shift(g[ecx],6u,4);g[esi]=read(g[ecx]+g[edi]+0x34u);
        g[ecx]=flags.plus(g[ecx],g[edi],4);
        if(flags.minus(g[esi],none,4)) {
            push(0x180711u,g[ebx]);g[ebx]=read(g[ecx]+0x30u);
            g[esi]=render_offset(g[esi]);
            store(0x18071eu,g[esi]+g[edi]+0x30u,g[ebx]);g[ebx]=s.pop();
        }
        g[esi]=read(g[ecx]+0x30u);
        if(flags.minus(g[esi],none,4)) {
            g[edi]=read(g[edx]+0x44u);g[ecx]=read(g[ecx]+0x34u);
            g[esi]=render_offset(g[esi]);
            store(0x18073au,g[esi]+g[edi]+0x34u,g[ecx]);g[edi]=s.pop();
        } else {
            const auto slot=std::bit_cast<std::int16_t>(std::uint16_t(read(g[ecx]+0xau,2)));
            flags.minus(std::uint16_t(slot),0xffffu,2);
            if(slot==-1) {
                g[esi]=read(render_links);g[ecx]=read(g[ecx]+0x34u);
                g[edi]=s.pop();store(0x180759u,g[esi]+0x3800u,g[ecx]);
            } else {
                const auto kind=std::bit_cast<std::int8_t>(std::uint8_t(read(g[ecx]+3u,1)));
                g[edi]=flags.shift(Word(std::int32_t(kind)),9u,4);g[ecx]=read(g[ecx]+0x34u);
                g[edi]=flags.plus(g[edi],Word(std::int32_t(slot)),4);g[esi]=read(render_links);
                store(0x18077au,g[esi]+g[edi]*4u,g[ecx]);g[edi]=s.pop();
            }
        }
        g[esi]=s.pop();native_datum_delete_detail::run_source_abi(s);
    }

    // The mapping owns the primary render row and its saved dependent chain.
    void retire_render_mapping() {
        push(0x1806a0u,g[esi]);g[ecx]=g[eax];push(0x1806a3u,g[edi]);
        g[edi]=read(render_pool);g[edx]=read(g[edi]+0x44u);
        g[ecx]=render_offset(g[ecx]);g[esi]=read(g[ecx]+g[edx]+0x3cu);
        push(0x1806bau,0x1806bfu);retire_render_row();
        while(flags.minus(g[esi],none,4)) {
            g[ecx]=read(g[edi]+0x44u);g[eax]=g[esi];g[esi]=render_offset(g[esi]);
            g[esi]=read(g[esi]+g[ecx]+0x3cu);
            push(0x1806d6u,0x1806dbu);retire_render_row();
        }
        g[edi]=s.pop();g[esi]=s.pop();ret();
    }

    // 43960 installs 43810 as the cache's real page-removal callback.
    void unlink_page_mapping() {
        push(0x43810u,g[esi]);g[esi]=flags.logic(read(g[esp]+8u)&0xffffu,4);
        g[esi]=0x4d4fb8u+g[esi]*4u;g[eax]=read(g[esi]);
        if(flags.minus(g[eax],none,4)) {
            push(0x4382eu,0x43833u);retire_render_mapping();
            store(0x43833u,g[esi],none);
        }
        g[esi]=s.pop();ret(4);
    }

    void retire_page() {
        const auto site=[](State &state,Word pc) {state.instruction_literal(pc);};
        using Access=native_page_retire_detail::Access<State,decltype(site)>;
        Access access{s,site};
        struct Services {
            MapGeometryRetirement &owner;
            NativeTu15PageRetireResume callback(Word,Word,const NativeTu15PageRetirement &) {
                auto &g=owner.g;
                owner.push(0x14032bu,g[ebx]);owner.push(0x14032cu,0x14032eu);
                owner.unlink_page_mapping();
                return {g[edi],g[ebx],g[esi]};
            }
            void erase(Word,Word,const NativeTu15PageRetirement &) {
                native_datum_delete_detail::run_source_abi(owner.s);
            }
        } services{*this};
        NativeTu15PageRetirement page;
        page.owner=g[edi];page.datum=g[ebx];
        native_tu15_retire_page(access,page,services);
    }

    // 13FD90 walks the bitmap afresh after every native 140310 retirement.
    void drain_pages() {
        push(0x13fd90u,g[ebx]);push(0x13fd91u,g[ebp]);push(0x13fd92u,g[esi]);push(0x13fd93u,g[edi]);
        g[edi]=g[eax];g[ebp]=read(g[edi]+0x64u);g[esi]=flags.logic(none,4);
        for(;;) {
            g[eax]=g[esi]+1u;
            flags.logic(g[eax],4);
            if(flags.sf || !occupied())break;
            flags.minus(g[eax],none,4);
            g[ecx]=flags.product(read(g[ebp]+0x24u),g[eax]);g[esi]=read(g[ebp]+0x44u);
            const auto salt=std::bit_cast<std::int16_t>(std::uint16_t(read(g[ecx]+g[esi],2)));
            g[ecx]=flags.plus(g[ecx],g[esi],4);
            g[ebx]=flags.logic(flags.shift(Word(std::int32_t(salt)),16u,4)|g[eax],4);g[esi]=g[eax];
            push(0x13fdecu,0x13fdf1u);retire_page();
        }
        g[edi]=s.pop();g[esi]=s.pop();g[ebp]=s.pop();g[ebx]=s.pop();ret();
    }

public:
    explicit MapGeometryRetirement(State &state):s(state),g(state.gp),flags(state.flags) {}
    bool run() {
        const auto container=read(0x515f28u);
        if(!container || !read(container+0x64u) || !read(render_pool))return false;
        const auto callback=read(container+0x20u);
        if(callback && callback!=0x43810u)return false;
        push(0x1801c0u,1u);push(0x1801c2u,0x1801c7u);clear_render_flags();
        g[eax]=read(0x515f28u);
        push(0x1801ccu,0x1801d1u);drain_pages();
        g[eax]=read(render_pool);store(0x1801d6u,g[eax]+0x29u,0u,1);ret();
        return true;
    }
};

} // namespace halo2::native_campaign_map_retirement_tu15
