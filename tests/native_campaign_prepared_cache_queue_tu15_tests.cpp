#include "halo2/native_campaign_prepared_cache_queue_tu15.hpp"
#include "halo2/native_tu15_arena_data.hpp"
#include "halo2/source_runtime_prepared_cache_tag_file.hpp"
#include "campaign/native_campaign_cache_blocking_read_tu15.hpp"
#include "campaign/native_campaign_cache_read_submission_tu15.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>

namespace {
using namespace halo2;
using physics_world_runtime_detail::WorldState;
using Word=std::uint32_t;
constexpr Word stack=0x0100f000u, registry=0x566ad8u, selected=0x569af0u, slot=3u,
    handle=0xf6800001u, storage=0x4ecc24u, reservation=0x90000000u;
constexpr SourcePhysicsFactoryFloatingPoint fp{0x27fu,0x1f80u};

void check(bool condition,const char *failure) {
    if(!condition)throw std::runtime_error(failure);
}

Word word(SourceRuntimeMemory &bank,Word address,unsigned width=4) {
    return physics_step_detail::r(bank,address,width);
}

void put(SourceRuntimeMemory &bank,Word address,Word value) {
    physics_step_detail::w(bank,{},0,address,4,value);
}

SourceRuntimeCacheTagImage stock_sections(const char *file) {
    std::ifstream source(file,std::ios::binary);
    std::array<std::byte,0x800> header{};
    source.read(reinterpret_cast<char*>(header.data()),header.size());
    const Bytes fields(header);
    check(source.good() && fields.u32(0)==0x68656164u && fields.u32(4)==8u,
        "Worker fixture requires the authenticated original cache");
    const auto index=fields.u32(0x14), metadata=fields.u32(0x18), bytes=fields.u32(0x1c);
    SourceRuntimeCacheTagImage image;
    image.index=reservation;
    image.reservation_bytes=bytes;
    image.regions={{reservation,std::vector<std::byte>(index)},
        {reservation+bytes-metadata,std::vector<std::byte>(metadata)}};
    source.seekg(fields.u32(0x10));
    for(auto &region:image.regions)
        source.read(reinterpret_cast<char*>(region.bytes.data()),region.bytes.size());
    check(source.good(),"Worker fixture cannot read both original sections");
    return image;
}

void verify(const SourceRuntimeCacheTagImage &image,bool wrong_selection,bool use_drain=false) {
    SourceRuntimeMemory bank;
    mount_native_tu15_arena_data(bank);
    bank.mount(0x48c920u,std::array<std::byte,4>{},SourceRuntimeMemory::Access::ReadWrite,"worker TLS index");
    bank.mount(0x01000000u,std::vector<std::byte>(0x10000u),SourceRuntimeMemory::Access::ReadWrite,"blocking caller stack");
    bank.mount(registry,std::vector<std::byte>(6u*0x804u+4u),SourceRuntimeMemory::Access::ReadWrite,"cache registry");
    bank.mount(reservation,std::vector<std::byte>(image.reservation_bytes),SourceRuntimeMemory::Access::ReadWrite,
        "prepared sector backing");
    put(bank,storage,0xf5000001u);
    put(bank,0x4ecc30u,0xf3000003u);
    put(bank,0x4ef1b8u,0x4ecc38u);
    put(bank,0x4ef1c0u,11u);
    put(bank,0x51db10u,0x4ecc38u);
    const auto before=std::vector(bank.view(storage,16u).begin(),bank.view(storage,16u).end());
    const auto rows=std::vector(bank.view(0x4ecc38u,0x2588u).begin(),bank.view(0x4ecc38u,0x2588u).end());
    const SourceRuntimePreparedCacheTagStream stream(image);
    const auto header=stream.registry_header("d:\\maps\\00a_introduction.map","00a_introduction",
        "scenarios\\solo\\00a_introduction\\00a_introduction",0);
    put(bank,registry+slot*0x804u,handle);
    bank.write(registry+slot*0x804u+4u,header);
    put(bank,selected,wrong_selection?slot-1u:slot);
    SourceRuntimePreparedCacheTagFile file(stream,header);

    SourcePhysicsWorldRuntimeAbi abi{};
    abi.gp[4]=stack;abi.eflags=2;abi.floating_point=fp;
    put(bank,stack,0x06000000u);
    unsigned waits{};
    bool rejected{};
    try {
        NativeCampaignPreparedCacheQueueTu15 queue(bank,file,handle,slot,abi,fp);
        SourcePhysicsWorldRuntimeServices services;
        SourcePhysicsContactRecordObserver observer;
        auto dispatch=[&](WorldState &state,Word target,Word site) {
            if(target==0x1a3b70u && site==0x125888u) {
                auto submit=[&](auto &child,Word owner,Word call) {
                    check(owner==0x1aab20u && call==0x1a3bf1u,"Blocking read lost the selected-file frame");
                    auto request=child.save();
                    queue.submit(request);
                    child.load(request);
                };
                return native_campaign_cache_read_submission_tu15::submit_read(state,submit);
            }
            check(target==0x2dbf74u && site==0x1258a0u,"Blocking read lost the native yield frame");
            auto waiting=state.save();
            ++waits;
            if(use_drain)queue.drain(waiting);
            else queue.wait_for_pass(waiting);
            state.load(waiting);
        };
        physics_step_detail::FpScope control(fp);
        for(const auto &section:stream.sections()) {
            auto read=abi;
            read.gp[4]=stack;read.gp[2]=section.address;read.gp[6]=section.transfer_bytes;
            put(bank,stack,0x06000000u);
            put(bank,stack+4u,0xffffffffu);
            put(bank,stack+8u,section.offset);
            WorldState caller{bank,observer,services,SourcePhysicsContactImage::TitleUpdate15};
            caller.load(read);
            native_campaign_cache_blocking_read_tu15::read_blocking(caller,dispatch);
            const auto complete=caller.save();
            check((complete.gp[0]&255u)==1u && complete.gp[4]==stack+12u,
                "Threaded blocking transfer did not complete");
        }
        queue.finish(2);
    } catch(const FormatError &failure) {
        check(wrong_selection && std::string_view(failure.what()).find("selected registry")!=std::string_view::npos,
            failure.what());
        rejected=true;
    }
    check(rejected==wrong_selection && waits>0,"Threaded worker never handled the original blocking wait");
    check(std::ranges::equal(bank.view(storage,16u),before) &&
        std::ranges::equal(bank.view(0x4ecc38u,0x2588u),rows) && word(bank,0x51db10u)==0x4ecc38u,
        "Threaded queue did not restore the preceding arena bindings after join");
    check(word(bank,0x4ef1c0u)==11u+(wrong_selection?1u:2u),"Original submission count was not retained");
    if(rejected)check(word(bank,stack+8u,1)==0,"A failed worker signaled source read completion");
    if(!rejected)for(const auto &region:image.regions)
        check(std::ranges::equal(bank.view(region.address,region.bytes.size()),region.bytes),
            "Threaded transfer changed the admitted original bytes");
    std::cout<<(rejected?"wrong selected file refused":use_drain?"two stock-backed transfers drained":"two stock-backed transfers completed")
        <<", "<<waits<<" blocking waits\n";
}
}

int main(int argc,char **argv) try {
    if(argc!=3)return 2;
    const auto introductory=stock_sections(argv[1]);
    const auto multiplayer=stock_sections(argv[2]);
    check(multiplayer.regions[1].bytes.size()>0x40000u,"Worker fixture needs a multi-chunk metadata section");
    verify(introductory,false);
    verify(introductory,true);
    verify(multiplayer,false);
    verify(multiplayer,false,true);
} catch(const std::exception &failure) {
    std::cerr<<failure.what()<<'\n';
    return 1;
}
