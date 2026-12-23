#pragma once
#include "halo2/detail/source_runtime_render_fields.hpp"
#include "halo2/source_model_node_bank.hpp"
#include "halo2/source_runtime_host_physical_memory.hpp"
#include <algorithm>
#include <cstring>
#include <optional>
#include <stdexcept>
#include <xmmintrin.h>

namespace halo2::tests {
// Feed the real 137800 owner a resident mapped section, one compound and
// the physical placement prepared by the node-chain differential. Its
// control arm installs and restores the WORLD input through the bank.
struct FramePaletteFixture {
    using Bank=SourceRuntimeMemory;
    using Host=SourceRuntimeHostPhysicalMemory;
    using Fields=detail::SourceRuntimeRenderFields;
    using Word=std::uint32_t;
    enum class Route {
        direct,light,throws,two_visits,reader,late_lease,untyped,
        missing,pending,refused,observer,observer_only,guard,partial_ages,short_pose,
        bind_alias,output_alias,end
    };
    Route route;
    bool compact;
    static constexpr Word origin=0x100000u,owner=0x10001u,tag=2u;
    static constexpr Word selected=origin+0xc00u,ages=origin+0x7000u,age=ages+3*24+20u;
    Word nodes{},output{},outbytes{};
    std::vector<Transform> shown;

    bool hidden(bool reference) const {
        return !reference && (route==Route::direct || route==Route::light ||
            route==Route::throws || route==Route::two_visits);
    }
    void mount(Bank& bank,Bank& control,Word at,Word count,unsigned seed) {
        nodes=at;
        output=route==Route::output_alias?nodes:origin+0x3000;
        outbytes=68u+48u*(compact?3:count+3);
        std::vector<std::byte> data(0xa000);
        const auto set=[&](Word offset,const auto& v){std::memcpy(data.data()+offset,&v,sizeof(v));};
        set(0x128,origin+0x600u);set(0x244,origin+0x300u);set(0x314,origin+0x400u);
        set(0x604,compact?4u:0u);set(0x61c,1u);set(0x628,origin+0x900u);set(0x638,origin+0x800u);
        set(0x648,count);set(0x64c,route==Route::bind_alias?nodes-0x28u:origin+0x1000u);
        shown.resize(count);
        for(Word i=0;i<count;++i) {
            Transform bind{};
            bind.position={float(i)/256.0f,float(i*3)/32.0f,float(i+7)/64.0f};
            set(0x1028+96*i,bind);
            shown[i].position={float(i)/3.0f,103.0f+float(seed),float(i+seed)*1.125f};
            shown[i].scale=1.0f+float(i%5)/8.0f;
        }
        set(0x804,1u);set(0x808,origin+0x840u);
        set(0x840,0xffff0100u);set(0x844,.25f);set(0x848,.75f);
        set(0x934,origin+0xa00u);set(0x956,std::uint8_t(route!=Route::pending));set(0x958,3u);
        set(0xa64,2u);set(0xa68,origin+0xb00u);set(0xb00,0x0102u);
        set(0x2064,origin+0x2100u);set(0x2120,512u);set(0x2124,24u);set(0x2144,ages);
        constexpr Word resource=origin+0x2000;
        for(auto* b:{&bank,&control}) {
            b->mount(origin,data,Bank::Access::ReadWrite,"resident model source");
            b->mount(0x4f2d6cu,std::as_bytes(std::span(&resource,1)),Bank::Access::ReadWrite,"geometry globals");
        }
    }

    std::uint64_t compare(Bank& bank,Bank& control,Host& host,Fields& fields,
            SourceRuntimeWriteSerial& serial,const SourceRuntimeWriteSerial& original,
            const detail::SourceRenderNodeOwner::Service& typed,bool reference) const {
        const auto require=[](bool ok,const char* why){if(!ok)throw std::runtime_error(why);};
        fields.claim(output,outbytes);
        if(route==Route::partial_ages)fields.claim(age,4);
        else fields.claim(ages,512u*24u);
        const Word first=nodes+sizeof(Transform);
        const auto input=std::as_bytes(std::span(shown));
        const auto bytes=input.size();
        const auto prior=control.view(first,bytes-sizeof(Transform));
        const bool direct=route<=Route::untyped;
        const auto control_start=original.load();
        std::optional<Host::RetainedRange> retained;
        const auto exercise=[&](bool candidate) {
            auto& memory=candidate?bank:control;
            unsigned deferred=0,requests=0,written=0,backups=0,restored=0,visits=0,mutations=0,observed=0,throws=0;
            SourceModelNodeWorld world;
            auto& w=world.memory;
            world.resource_cache_present=true;
            w.direct_memory=&memory;
            w.banks.tag_table=origin+0x100;w.banks.objects=origin+0x200;
            w.banks.read=[&](auto at,auto size){return memory.view(at,size);};
            w.write=[&](auto at,auto size){++written;return memory.mutable_view(at,size);};
            world.deferred_nodes=[&](auto object,auto chosen,auto old) {
                require(object==owner && chosen==selected && old==nodes,"Wrong deferred owner");
                ++deferred;
                return nodes;
            };
            world.presented_world_nodes=[&](auto object,auto model,auto at,unsigned n) {
                require(object==owner && model==tag && at==nodes && n==shown.size(),"Wrong physical callback");
                ++backups;
                auto actual=memory.mutable_view(nodes,bytes);
                std::vector<std::byte> backup(actual.begin(),actual.end());
                std::memcpy(actual.data(),input.data(),bytes);
                return std::shared_ptr<void>(&memory,[&,backup=std::move(backup)](void*) {
                    ++restored;
                    memory.write(nodes,backup);
                });
            };
            if(candidate) {
                if(route!=Route::untyped)world.retained_render_extent=typed;
                world.render_world_nodes=[&](auto object,auto model,unsigned n)->PresentedModelNodeRead {
                    require(object==owner && model==tag && n==shown.size() && deferred,"Wrong render callback");
                    if(route==Route::missing)return {};
                    return std::span(shown).first(n-unsigned(route==Route::short_pose));
                };
                world.with_render_nodes=[&](const auto& source,auto ranges,const auto& render) {
                    require(&source==&bank && ranges.size()==3 && ranges[0].address==nodes &&
                        ranges[0].bytes==bytes && ranges[1].address==output && ranges[1].bytes==outbytes &&
                        ranges[2].address==ages,"Wrong direct model extents");
                    if(route==Route::refused)return false;
                    const auto lease=SourceRuntimeNativeWriteLease::for_guarded_stores(bank,ranges,serial);
                    if(!lease)return false;
                    ++visits;
                    require(bool(bank.direct_page(first,4))==(reference || route==Route::untyped),
                        "Premature palette during direct admission");
                    Fields::with_node_input(bank,ranges[0],lease,render);
                    return true;
                };
                if(route!=Route::observer_only)world.observed_render_nodes=[&](auto object,const auto& read) {
                    require(object==owner && read.nodes().data()==shown.data(),"Wrong render observer input");
                    ++observed;
                    if(route==Route::reader)
                        require(std::ranges::equal(bank.view(first,prior.size()),prior),"Real reader missed placement");
                    if(route==Route::late_lease)retained.emplace(host.retain_range(nodes,Word(bytes)));
                };
            }
            if(route!=Route::light)world.observed_world_nodes=[&](auto object,auto at,int n) {
                require(object==owner && at==nodes && Word(n)==shown.size() &&
                    std::ranges::equal(memory.view(nodes,bytes),input),"Stale physical observer input");
                ++observed;
            };
            w.banks.request=[&](auto flags,auto at) {
                require(!flags && at==origin+0x938u,"Wrong geometry request");
                ++requests;
                if(route==Route::throws)throw 46u;
                const Word now=17u;
                memory.write(age,std::as_bytes(std::span(&now,1)));
                return true;
            };
            const auto notify=[&](auto,auto){++mutations;};
            if(route==Route::observer)source_runtime_register_write_observer(memory,&mutations,notify);
            if(route==Route::guard)source_runtime_register_write_guard(memory,&mutations,notify,0x80000000ull);
            const auto repeats=route==Route::two_visits?2u:1u;
            for(unsigned i=0;i<repeats;++i) {
                try {source_model_geometry_node_bank(owner,tag,nodes,selected,0,0,output,world,w,outbytes);}
                catch(unsigned value){require(value==46u,"Wrong palette exception");++throws;}
            }
            if(route==Route::observer)source_runtime_unregister_write_observer(memory,&mutations);
            if(route==Route::guard)source_runtime_unregister_write_guard(memory,&mutations);
            require(deferred==repeats && requests==repeats && written && observed==(route==Route::light?0u:repeats) &&
                visits==unsigned(candidate && direct)*repeats && backups+visits==repeats && backups==restored &&
                throws==unsigned(route==Route::throws),"Palette callbacks changed");
            return std::array{deferred,requests,written,mutations,observed,throws};
        };
        const auto mode=_mm_getcsr();
        const auto expected=exercise(false);
        const auto expected_mode=_mm_getcsr();
        _mm_setcsr(mode);
        const auto actual=exercise(true);
        require(_mm_getcsr()==expected_mode && expected==actual,"Palette changed FP or observers");
        _mm_setcsr(mode);
        require(std::ranges::equal(bank.view(output,outbytes),control.view(output,outbytes)) &&
            std::ranges::equal(bank.view(age,4),control.view(age,4)),"Palette rows or resource age changed");
        require(bool(bank.direct_page(first,4))!=hidden(reference),"Wrong hidden palette after a draw");
        return original.load()-control_start;
    }
};
} // namespace halo2::tests
