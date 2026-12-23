#include "halo2/native_tu15_command_walk.hpp"
#include "halo2/physics_live_world_tu15.hpp"
#include "halo2/original_data.hpp"
#include "halo2/source_live_transparent_groups_tu15.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include "halo2/detail/source_runtime_render_fields.hpp"
#include "halo2/source_runtime_undo_journal.hpp"
#include "halo2/source_execution_inputs.hpp"
#include "../src/rendering/world/native_tu15_command_publication.hpp"
#include <algorithm>
#include <bit>
#include <cstdlib>
#include <iostream>
#include <openssl/sha.h>
#include <string_view>
using namespace halo2;
namespace {
void check(bool v,const char* s){if(!v)throw FormatError(s);}
void publication_controls() {
    SourceRuntimeMemory bank;
    constexpr auto base=0x10000u,packet=base,header=base+64u,record=base+128u;
    bank.mount(base,std::vector<std::byte>(4096,std::byte{0x55}),SourceRuntimeMemory::Access::ReadWrite,"command fixture");
    NativeTu15PartPacket45cd0 part;
    part.accepted=true;part.bytes.fill(std::byte{0xaa});part.bytes[20]=std::byte{};
    std::vector<std::pair<unsigned,std::size_t>> touched;
    source_runtime_register_write_observer(bank,&touched,[&](auto at,auto size){touched.emplace_back(at,size);});
    struct Observer {
        SourceRuntimeMemory& bank;const void* identity;
        ~Observer(){source_runtime_unregister_write_observer(bank,identity);}
    } observer{bank,&touched};
    detail::CommandPublication blocked(&bank,&bank,packet);
    check(!blocked.packet(part,record) && !blocked.prepared_parts() && touched.empty(),
        "Command publication skipped an unknown observer");
    detail::CommandPublication publication(&bank,&touched,packet);
    if(const auto* ref=std::getenv("HALO2_REFERENCE_WRITE_DISPATCH");(ref&&*ref)||!bank.try_write_extent(packet,44)) {
        check(!publication.packet(part) && touched.empty(),"Reference memory unexpectedly accepted a block");
        return;
    }
    check(publication.packet(part,record) && publication.prepared_parts()==record,
        "Ordinary packet was not admitted");
    publication.release();
    check(!publication.prepared_parts(),"Released packet retained geometry");
    for(unsigned i=0;i<44;++i)
        check(bank.view(packet+i,1)[0]==(i<21||i>=40?part.bytes[i]:std::byte{0x55}),"Packet padding or absent plane changed");
    part.bytes[20]=std::byte{1};
    check(publication.packet(part,record) && bank.view(packet+23,1)[0]==std::byte{0x55} &&
        std::ranges::equal(bank.view(packet+24,20),std::span(part.bytes).last<20>()),"Packet plane publication differs");
    std::array<NativeTu15CommandEmitStore,18> rows{};
    for(unsigned i=0;i<2;++i) {
        const auto h=header+i*24u,r=record+i*24u;
        const std::array<NativeTu15CommandEmitStore,9> one{{
            {0x3ba38,h,3,4},{0x3ba47,r,0x4cbe0,4},{0x3ba4d,r+4,0x4d0a0,4},
            {0x3ba54,r+12,12+i,4},{0x3ba5b,r+8,8+i,4},{0x3ba62,r+20,0,1},
            {0x3ba6b,r+21,i,1},{0x3ba70,r+16,16+i,4},{0x3ba73,h+4,32+i,4}}};
        std::copy(one.begin(),one.end(),rows.begin()+9*i);
    }
    auto broken=rows;broken[10].address=base+4090;
    const auto before=touched.size();
    check(!publication.banks(broken) && !publication.prepared_parts() && touched.size()==before,
        "Rejected second append published the first or retained its part address");
    broken=rows;broken[17].address+=4;
    check(!publication.banks(broken)&&touched.size()==before,"Disjoint layer mask partially published");
    broken=rows;broken[14].width=4;
    check(!publication.banks(broken)&&touched.size()==before,"Changed record layout partially published");
    check(publication.banks(rows) && touched.size()==before+6,"Expected two consolidated bank appends");
    for(const auto& row:rows)
        check(std::ranges::equal(bank.view(row.address,row.width),std::as_bytes(std::span(&row.value,1)).first(row.width)),
            "Consolidated append differs from its ordered stores");
    for(const auto at:{record+22u,record+46u})
        check(bank.view(at,2)[0]==std::byte{0x55}&&bank.view(at,2)[1]==std::byte{0x55},"Bank append changed record padding");
    publication.release();
}
void transparent_lease_controls() {
    SourceRuntimeMemory bank;
    constexpr auto rw=SourceRuntimeMemory::Access::ReadWrite;
    constexpr auto packet=0x10000u,record=packet+128u,count=0x4c2aa0u;
    bank.mount(packet,std::vector<std::byte>(8192,std::byte{0x44}),rw,"transparent rows");
    bank.mount(count&~4095u,std::vector<std::byte>(4096,std::byte{0x44}),rw,"transparent header");
    unsigned guards{};
    auto backing=std::make_shared<std::vector<std::byte>>(4096);
    bank.mount(0x20000u,std::make_shared<SourceRuntimeMemoryBacking>(backing,*backing,
        [&](auto,auto){++guards;}),rw,"guarded record");
    bank.mount(0x21000u,std::vector<std::byte>(4096),SourceRuntimeMemory::Access::ReadOnly,"protected record");
    const auto append=[&](unsigned at,bool plane) {
        std::vector<NativeTu15CommandEmitStore> rows{
            {0x1e2ce,at,0,4},{0x1e2d0,count,5,4},{0x1e2d6,at+12,0,1},
            {0x413b7,at+36,1,4},{0x413ba,at+40,2,4},{0x413e6,at,3,4},{0x413e8,at+8,0,4},
            {0x413ef,at+32,0x41010,4},{0x41428,at+4,4,4},{0x41433,at+100,5,4},
            {0x41438,at+104,6,4},{0x4143e,at+108,7,4},{0x41446,at+12,unsigned(plane),1}};
        if(plane)rows.insert(rows.end(),{{0x41453,at+16,8,4},{0x41458,at+20,9,4},
            {0x4145e,at+24,10,4},{0x41464,at+28,11,4}});
        return rows;
    };
    std::vector<std::pair<unsigned,std::size_t>> seen;
    source_runtime_register_write_observer(bank,&seen,[&](auto at,auto n){seen.emplace_back(at,n);});
    struct Unwatch {
        SourceRuntimeMemory& bank;const void* owner;
        ~Unwatch(){source_runtime_unregister_write_observer(bank,owner);}
    } unwatch{bank,&seen};
    NativeTu15PartPacket45cd0 part;part.accepted=true;
    // Native 1E0F0 owns just 18 bytes. A neighboring allocation cannot
    // supply its last byte, or the last byte of the 112-byte queue row.
    for(unsigned variant=0;variant<7;++variant) {
        SourceRuntimeMemory small;
        small.mount(packet,std::vector<std::byte>(44),rw,"packet");
        const auto header_bytes=variant==1 || variant==3?17u:18u;
        const auto row_bytes=variant==2 || variant==4?111u:112u;
        auto guarded=std::make_shared<std::vector<std::byte>>(18);
        if(variant==5)
            small.mount(count,std::make_shared<SourceRuntimeMemoryBacking>(guarded,*guarded,
                [&](auto,auto){++guards;}),rw,"guarded transparent header");
        else small.mount(count,std::vector<std::byte>(header_bytes),rw,"partial header");
        small.mount(record,std::vector<std::byte>(row_bytes,std::byte{0x44}),
            variant==6?SourceRuntimeMemory::Access::ReadOnly:rw,"partial transparent slot");
        if(variant==3)small.mount(count+17u,std::array<std::byte,1>{},rw,"neighbor of header");
        if(variant==4)small.mount(record+111u,std::array<std::byte,1>{},rw,"neighbor of row");
        check(!small.direct_page(count,4) && !small.direct_page(record,112),"Partial row acquired a full page");
        std::vector<std::pair<unsigned,std::size_t>> log;
        source_runtime_register_write_observer(small,&log,[&](auto at,auto n){log.emplace_back(at,n);});
        Unwatch watcher{small,&log};
        detail::CommandPublication blocked(&small,&small,packet);
        check(!blocked.packet(part) && !blocked.transparent(append(record,true)) && log.empty(),
            "Partial transparent owner bypassed an unknown observer");
        detail::CommandPublication partial(&small,&log,packet);
        if(!partial.packet(part))continue;
        for(bool plane:{false,true}) {
            const auto writes=append(record,plane);
            std::vector<std::pair<unsigned,std::size_t>> order;
            for(const auto& w:writes)order.emplace_back(w.address,w.width);
            log.clear();
            if(variant || detail::reference_command_fields()) {
                check(!partial.transparent(writes) && log.empty() && !guards,
                    "Short, mixed, guarded or disabled partial owner escaped preflight");
            } else {
                check(partial.transparent(writes) && log==order && small.view(record+108u,1)[0]==std::byte{7} &&
                      small.view(record+111u,1)[0]==std::byte{} && small.view(record+99u,1)[0]==std::byte{0x44},
                    "Native transparent header changed ordered writes, padding or final byte");
            }
        }
    }
    detail::CommandPublication denied(&bank,&bank,packet);
    check(!denied.packet(part) && !denied.transparent(append(record,true)) && seen.empty(),
        "Transparent row bypassed observer refusal");
    detail::CommandPublication owner(&bank,&seen,packet);
    if(!owner.packet(part))return;
    seen.clear();
    for(auto at:{0u,record+3950u,0x20000u,0x21000u,0x25000u,0x80000000u,0xfffffff8u})
        check(!owner.transparent(append(at,true)) && seen.empty() && !guards,
            "Split, guarded, protected, absent or wrapped transparent row was partially written");
    for(unsigned i=0;i<17;++i) {
        auto malformed=append(record,true);malformed[i].address+=1;
        check(!owner.transparent(malformed) && seen.empty(),"Changed transparent address reached publication");
        malformed=append(record,true);malformed[i].instruction+=1;
        check(!owner.transparent(malformed) && seen.empty(),"Changed transparent instruction reached publication");
        malformed=append(record,true);malformed[i].width=2;
        check(!owner.transparent(malformed) && seen.empty(),"Changed transparent width reached publication");
    }
    const auto* header=bank.direct_page(count,4);
    const auto* slot=bank.direct_page(record,112);
    if(detail::reference_command_fields() || !header || !slot || !header->writable || !slot->writable) {
        check(!owner.transparent(append(record,true)) && seen.empty(),"Disabled transparent path stored bytes");
        return;
    }
    for(auto at:{record,count})for(bool plane:{false,true}) {
        const auto stores=append(at,plane);
        std::array<std::byte,112> expected;
        std::memcpy(expected.data(),bank.view(at,112).data(),112);
        std::vector<std::pair<unsigned,std::size_t>> order;
        for(const auto& s:stores) {
            order.emplace_back(s.address,s.width);
            if(s.address>=at && s.address<at+112u)
                std::memcpy(expected.data()+(s.address-at),&s.value,s.width);
        }
        seen.clear();
        check(owner.transparent(stores) && seen==order && std::ranges::equal(expected,bank.view(at,112)),
            "Transparent row changed count alias, padding, plane or ordered writes");
    }
    owner.release();
    check(!owner.transparent(append(record,true)),"Released transparent lease stored bytes");
}
void plane_lease_controls() {
    SourceRuntimeMemory bank;
    constexpr auto rw=SourceRuntimeMemory::Access::ReadWrite;
    constexpr auto packet=0x10000u,bsp=0x12000u,rows=0x13000u,hash=0x14000u;
    constexpr auto planes=0x30000u,indices=0x50000u,allocator=0x486034u;
    bank.mount(packet,std::vector<std::byte>(0x40000),rw,"BSP and command fixture");
    bank.mount(0x470000,std::vector<std::byte>(0xc0000),rw,"BSP fixture globals");
    auto bytes=std::make_shared<std::vector<std::byte>>(0x800);
    bank.mount(indices,std::make_shared<SourceRuntimeMemoryBacking>(bytes,*bytes),rw,"plane indices");
    const auto put=[&](unsigned at,std::uint32_t value) {
        bank.write(at,std::as_bytes(std::span(&value,1)));
    };
    if constexpr(std::endian::native!=std::endian::little)return;
    put(0x4ecc18,bsp);put(bsp+0x158,1);put(bsp+0x15c,rows);
    put(0x4c2aa8,planes);put(0x4c2aac,indices);put(0x52dfd0,hash);put(0x474cb8,allocator);
    constexpr std::array<char,32> name{"transparent planes"};
    bank.write(hash,std::as_bytes(std::span(name)));
    constexpr std::array definition{0x1000u,0x800u,0x10u,0x1e8a0u,0x1e8d0u,allocator};
    bank.write(hash+0x20u,std::as_bytes(std::span(definition)));
    const auto base=bank.native_address(hash,0x1203c);
    const SourceLiveShadowStorageTu15 retained{bsp,rows,1,planes,indices,hash,allocator,
        bank.native_address(bsp,0x160),bank.native_address(rows,20),bank.native_address(planes,0x1c000),
        bank.native_address(indices,0x800),base,base+0x3c,base+0x403c};
    source_live_shadow_storage_validate_tu15(bank,retained);
    detail::CommandPublication publication(&bank,&bank,packet,true);
    check(!publication.planes_current(retained),"Missing packet lease accepted plane storage");
    if(const auto* ref=std::getenv("HALO2_REFERENCE_WRITE_DISPATCH");(ref&&*ref)||!bank.try_write_extent(packet,44))return;
    NativeTu15PartPacket45cd0 part;part.accepted=true;
    check(publication.packet(part) && publication.planes_current(retained),"Valid plane storage lost its lease");
    for(const auto at:{0x4ecc18u,0x4c2aa8u,0x4c2aacu,0x52dfd0u,0x474cb8u,bsp+0x158u,bsp+0x15cu,
            hash,hash+0x1cu,hash+0x20u,hash+0x24u,hash+0x28u,hash+0x2cu,hash+0x30u,hash+0x34u}) {
        const auto saved=Bytes(bank.view(at,4)).u32(0);
        put(at,saved^1u);
        check(!publication.planes_current(retained),"Changed BSP or hash header reused plane storage");
        put(at,saved);
    }
    check(publication.planes_current(retained),"Restored headers failed plane validation");
    publication.release();
    check(!publication.planes_current(retained),"Released packet lease retained plane storage");

    if(detail::SourceRuntimeRenderFields::supported(bank)) {
        detail::SourceRuntimeRenderFields fields(bank);
        fields.claim(bsp-1u,1);
        check(publication.packet(part) && publication.planes_current(retained) && publication.planes_current(retained),
            "Unrelated private field blocked plane admission");
        auto other=retained;other.plane_storage_native.value+=4;
        check(!publication.planes_current(other) && publication.planes_current(retained),
            "Different retained owner reused plane addresses");
        // A cross-page read can extend the presentation buffer while the
        // ordinary permission lease is live. The previous BSP pointer expires.
        const auto before=detail::SourceRuntimeRenderFields::private_page_count(bank);
        (void)bank.view(bsp-1u,2);
        check(detail::SourceRuntimeRenderFields::private_page_count(bank)>before &&
              !publication.planes_current(retained),"Promoted BSP page left a stale plane address");
        publication.release();
    }

    // Remount the same allocation with a backing guard. Its native address
    // still matches, but only full inspection may invoke the guard.
    bank.release(indices);
    unsigned guards{};
    bank.mount(indices,std::make_shared<SourceRuntimeMemoryBacking>(bytes,*bytes,
        [&](auto,auto){++guards;}),rw,"guarded plane indices");
    check(publication.packet(part) && !publication.planes_current(retained) && !guards,
        "Guarded plane indices bypassed their scalar validation");
    publication.release();
    source_live_shadow_storage_validate_tu15(bank,retained);
    check(guards==1,"Full plane validation lost the backing guard");
    bank.release(indices);
    bank.mount(indices,std::vector<std::byte>(0x800),rw,"replaced plane indices");
    check(publication.packet(part) && !publication.planes_current(retained),
        "New backing reused the old native plane identity");
}
void equal(const SourceRuntimeMemory::Checkpoint& a,const SourceRuntimeMemory::Checkpoint& b) {
    check(a.regions.size()==b.regions.size(),"Native command walk changed World topology");
    for(std::size_t i=0;i<a.regions.size();++i) {
        if(a.regions[i].address==0x60000000u)continue;
        if(a.regions[i]!=b.regions[i]) {
            for(std::size_t n=0;n<a.regions[i].bytes.size();++n)if(a.regions[i].bytes[n]!=b.regions[i].bytes[n])
                throw FormatError("Native command walk differs at "+std::to_string(a.regions[i].address+n)+" in "+a.regions[i].owner);
        }
    }
}
void restore_bytes(PhysicsLiveWorldTu15& world,const SourceRuntimeMemory::Checkpoint& saved) {
    // Keep every actual native allocation/lease in place. Replacing World
    // topology with a bare memory checkpoint would retire those owners.
    const auto current=world.memory().checkpoint();check(saved.regions.size()==current.regions.size(),"Command services changed fixture topology");
    for(std::size_t i=0;i<saved.regions.size();++i) {
        const auto& a=saved.regions[i];const auto& b=current.regions[i];
        check(a.address==b.address&&a.owner==b.owner&&a.access==b.access&&a.page_bytes==b.page_bytes&&a.committed==b.committed&&a.bytes.size()==b.bytes.size(),
            "Command services replaced a native fixture lease");
        if(a.bytes==b.bytes)continue;
        check(a.access==SourceRuntimeMemory::Access::ReadWrite,"Command services changed a readonly fixture bank");
        for(std::size_t n=0;n<a.bytes.size();) {
            if(a.bytes[n]==b.bytes[n]){++n;continue;}
            const auto first=n;while(n<a.bytes.size()&&a.bytes[n]!=b.bytes[n])++n;
            world.write_source_call_input(a.address+std::uint32_t(first),std::span(a.bytes).subspan(first,n-first));
        }
    }
}
}
int main(int argc,char** argv)try {
    publication_controls();
    transparent_lease_controls();
    plane_lease_controls();
    check(argc==3,"Supply TU15_XBE OPENING_MAP");
    if(!std::filesystem::is_regular_file(argv[1])||!std::filesystem::is_regular_file(argv[2]))return 77;
    const auto* scratch=std::getenv("HALO2_TEST_SCRATCH");check(scratch,"Command walk requires owned scratch");
    Cache cache(argv[2],std::filesystem::path(argv[2]).parent_path(),OriginalData::load_xbe(argv[1]));
    PhysicsLiveWorldTu15 world(cache,argv[1],std::filesystem::path(scratch)/"saves");auto& m=world.memory();
    constexpr auto data=0x1000000u,ctx=data,pool=data+0x4000u,rows=data+0x4800u,
        tags=data+0x5000u,model=data+0x6000u,sections=data+0x7000u,geom=data+0x8000u,
        parts=data+0x9000u,materials=data+0xa000u,body=data+0xb000u,mask=data+0xc000u,
        shader=data+0xd000u,records=data+0xe000u,queue=data+0x10000u,units=0x4c6958u;
    check(m.find_unowned_range(data,data+0x20000u,0x20000u,4096)==data,"Command fixture overlaps another owner");
    m.mount(data,std::vector<std::byte>(0x20000),SourceRuntimeMemory::Access::ReadWrite,"native-command-declared-inputs");
    const auto initial=m.checkpoint();
    struct Restore {PhysicsLiveWorldTu15& world;const SourceRuntimeMemory::Checkpoint& initial;
        ~Restore(){restore_bytes(world,initial);world.memory().release(data);}} restore{world,initial};
    const auto put=[&](std::uint32_t at,std::uint32_t value,unsigned size=4) {
        std::array<std::byte,4> bytes{};for(unsigned i=0;i<4;++i)bytes[i]=std::byte(value>>(8*i));
        world.write_source_call_input(at,std::span(bytes).first(size));
    };
    const auto prepare_banks=[&]{
        put(0x4cd3a0,ctx);put(ctx+0x14,ctx+0x3000);put(0x4f0414,tags);put(tags+8,model);
        put(0x4ecbd0,pool);put(pool+0x44,rows);put(rows+8,body);put(0x4f3218,model);put(model+8,3);
        put(model+0x28,sections);put(model+0x64,materials);put(sections+0x34,geom);put(sections+0x2c,0xffff,2);
        put(geom,3);put(geom+4,parts);
        put(materials+0xc,1u);put(tags+16u,0x73686164u);put(tags+24u,shader);put(tags+40u,shader+0x100u);
        put(shader+0x24u,shader+0x60u);put(shader+0x3cu,5,2);put(shader+0x60u,2);
        put(shader+0x15cu,shader+0x200u);put(shader+0x200u,1);put(shader+0x204u,shader+0x220u);put(shader+0x222u,4u);
        for(unsigned bank=0;bank<3;++bank) {
            const auto at=0x4ce268u+24u*bank;put(at,16);put(at+0x14u,records+0x200u*bank);
        }
        put(body+0x50,std::bit_cast<std::uint32_t>(1.f));put(body+0x60,std::bit_cast<std::uint32_t>(2.f));
        put(body+0x70,std::bit_cast<std::uint32_t>(3.f));
        for(unsigned i=0;i<3;++i) {
            put(parts+72*i,1,2);
            put(parts+72*i+0xa,i*31,2);put(parts+72*i+0xc,2,2);
            put(parts+72*i+0x2c,std::bit_cast<std::uint32_t>(i?3.f:0.f));
        }
        for(unsigned i=0;i<4;++i) {
            put(units+32*i+4,0);put(units+32*i+8,0);put(units+32*i+12,31u<<4);
            put(units+32*i+0x14,mask);put(units+32*i+0x18,1u<<16);
        }
        put(0x4c2aa8u,queue);put(0x4ce1ccu,1);
        put(0x4cdd4cu,std::bit_cast<std::uint32_t>(1.75f));put(0x4cdd4cu+32u,3);
    };
    const auto prepare_draws=[&](unsigned mode,unsigned visible){
        put(ctx+0x2a78,mode);put(0x4cd39c,mode?1:4);put(0x4cd398,4);
        put(0x515f1c,0);put(0x515f20,0);put(0x4d2f1c,0,2);
        for(unsigned i=0;i<4;++i) {
            put(units+32*i,i==3?0x400u:0x77u);put(0x4cd6f6u+i,255,1);put(0x4cd3a4u+i,13+i*60,1);
        }
        for(unsigned i=0;i<3;++i)put(mask+4*i,visible?0xffffffffu:0u);
    };
    prepare_banks();
    unsigned compared{},positive_bank_frames{},section_frames{};
    for(unsigned mode:{0u,1u})for(unsigned visible:{0u,1u})for(unsigned selector:{0u,1u,2u}) {
        prepare_draws(mode,visible);
        const auto before=m.checkpoint();auto original=world.prepare_source_call();original.gp[0]=selector;
        world.run_actual(0x40e80,original);const auto expected=m.checkpoint();restore_bytes(world,before);
        const auto actual=world.run_native_command_frame_tu15(selector);equal(expected,m.checkpoint());
        check(actual.control_word==original.floating_point->x87_control_word&&actual.status==original.x87_status&&actual.mxcsr==original.floating_point->mxcsr,
            "Native command frame changed complete World FP controls/status");++compared;
        const auto count=[&](unsigned b) {return Bytes(m.view(0x4ce26cu+24u*b,4)).u32(0);};
        if(visible) {
            check(mode?(count(1)||count(2)):count(0)>0,"Whole World command fixture did not exercise a bank append");
            ++positive_bank_frames;
        }
        if(!mode) {
            check(Bytes(m.view(0x4c2aa0u,4)).u32(0)==1u&&Bytes(m.view(queue+0x20u,4)).u32(0)==0x423b0u,
                "Whole World command fixture did not exercise a kind-3 pool append");
            ++section_frames;
        }
    }
    std::cout<<"PASS "<<compared<<" whole40E80 non-stack World-bank and FP comparisons; "<<positive_bank_frames<<
        " positive command bank frames and "<<section_frames<<" positive transparent section frames\n";
    // Kind-1 seeds 0 and 2 overlap. The intervening kind-3 row touches
    // their edge and joins the first camouflage group, then queues itself.
    put(ctx+0x2a78u,0);put(0x4cd39cu,4);put(0x4cd398u,4);put(0x4ce1ccu,3);
    for(unsigned section=0;section<3;++section) {
        const auto address=0x4cdd4cu+36u*section;
        const std::array values{4.f-float(section),float(section),-float(section),1.f,
            section==1?1.f:0.f,section==1?2.f:1.f,0.f,1.f};
        for(unsigned i=0;i<values.size();++i)put(address+4u*i,std::bit_cast<std::uint32_t>(values[i]));
        put(address+32u,section==1?3u:1u);
    }
    {
        const auto before=m.checkpoint();auto original=world.prepare_source_call();original.gp[0]=0;
        world.run_actual(0x40e80u,original);const auto expected=m.checkpoint();restore_bytes(world,before);
        const auto actual=world.run_native_command_frame_tu15();equal(expected,m.checkpoint());
        check(actual.control_word==original.floating_point->x87_control_word&&actual.status==original.x87_status&&
            actual.mxcsr==original.floating_point->mxcsr,"Native42090 changed whole World FP controls/status");
        const auto word=[&](std::uint32_t at){return Bytes(m.view(at,4)).u32(0);};
        check(word(0x4c2aa0u)==3u&&word(queue+0x20u)==0x41cb0u&&word(queue+0x90u)==0x41cb0u&&
            word(queue+0x100u)==0x423b0u&&(word(queue+0x24u)&0xffffffu)==0x010002u&&
            (word(queue+0x94u)&0xffffu)==0x0201u,"Whole World camouflage fixture lost its two groups and section append");
    }
    std::cout<<"PASS two camouflage groups and one section append through the whole World command frame\n";
    // The actual 423B0 group consumer owns bank0 and the retained prefix.
    // Layer 10 emits records without invoking an unrelated descriptor sort.
    put(0x4c2aa0u,1);put(0x4c2aa8u,queue);put(queue+0x20u,0x423b0u);put(queue+0x28u,0);
    put(0x4ce1ccu,2);put(0x4cdd4cu+32u,3);put(0x4cdd4cu+36u+32u,3);
    put(0x4cd39cu,4);put(0x4cd398u,4);put(ctx+0x2a78u,0);put(ctx+0xa5cu,1,2);
    put(shader+0x222u,0x400u);
    for(unsigned i=0;i<4;++i) {
        const auto unit=units+32u*i,object_context=data+0x11000u+0x80u*i;
        put(unit,0x77u);put(unit+0xcu,i<2?0u:31u<<4);put(unit+0x10u,object_context);
        put(object_context+0x76u,i==1?255u:128u,1);
    }
    for(unsigned section:{0u,1u}) {
        put(queue+0x24u,section);put(0x4ce26cu,0);put(0x4ce270u,0x80u);put(0x4ce274u,0);
        const auto before=m.checkpoint();
        put(0x4ce278u,0x80u);put(0x4ce270u,0);put(0x4ce274u,0);
        auto original=world.prepare_source_call(std::array{0u,0xffffffcfu,section,0xffffffffu,0u,0xffffffffu,0u,1u});
        world.run_actual(0x44c80u,original);
        const auto expected_count=Bytes(m.view(0x4ce26cu,4)).u32(0);
        const auto expected_layers=Bytes(m.view(0x4ce270u,4)).u32(0);
        check(section?expected_count==0:expected_count==6,"Genuine44C80 group fixture lost its positive/negative control");
        put(0x4ce274u,0);put(0x4ce270u,0x80u);
        const auto expected=m.checkpoint();restore_bytes(world,before);
        const auto groups=source_live_transparent_groups_tu15(world);
        check(groups.size()==1&&groups[0].commands.size()==expected_count&&groups[0].layers==expected_layers,
            "Native44C80 normal group consumer lost its actual output range");
        equal(expected,m.checkpoint());
    }
    std::cout<<"PASS positive and empty 44C80 groups through the actual 423B0 collection seam\n";

    // Exercise the original material callback with a declared ordinary shad
    // template, pass and implementation. Layer 5 also admits on unit bit 13.
    constexpr auto definition=shader+0x100u,template_tables=shader+0x300u,pass=shader+0x500u,
        implementation=shader+0x600u,shader_bank=0x4ce268u;
    put(definition+0x5cu,template_tables);
    put(template_tables+4u,shader+0x340u);put(template_tables+0xcu,shader+0x360u);
    put(template_tables+0x14u,shader+0x390u);
    put(shader+0x360u+2u,0x200u,2);put(shader+0x360u+10u,0x200u,2);put(shader+0x390u+4u,3);
    put(tags+56u,pass);put(pass+0x20u,shader+0x5c0u);put(shader+0x5c4u,implementation);
    put(implementation,1u,2);put(implementation+0x100u,4u);
    put(tags+72u,shader+0x800u);put(shader+0x804u,16u);put(shader+0x808u,shader+0x840u);
    for(unsigned i=0;i<16;++i)put(shader+0x84cu+28u*i,0x10u);
    put(shader+0x24u,shader+0x60u);put(shader+0x60u,2);
    for(unsigned i=0;i<4;++i) {
        put(units+32u*i,0x77u|(i%2?0x2000u:0u));put(units+32u*i+0xcu,0);
        put(units+32u*i+0x10u,0);
    }
    put(shader_bank+4u,8);put(shader_bank+12u,1);
    for(unsigned i=0;i<8;++i) {
        const auto record=records+24u*i;
        put(record,0x4cbe0u);put(record+8u,1u);put(record+12u,(i%4)<<8);
        put(record+16u,i==4?0u:0x22u);put(record+20u,0u);
    }
    for(unsigned layer:{1u,5u,6u}) {
        auto caller=world.prepare_source_call();
        const auto stack=caller.gp[4]-0xf01cu,output=stack+0x1cu;
        put(stack,Bytes(m.view(caller.gp[4],4)).u32(0));
        put(stack+4u,shader_bank);put(stack+8u,0);put(stack+12u,layer);put(stack+16u,output);
        caller.gp[4]=stack;caller.gp[0]=output;caller.gp[3]=layer;caller.gp[5]=0;caller.gp[7]=shader_bank;
        for(unsigned i=0;i<42;++i)put(output+i*4u,0xc77e0000u+i);
        const auto before=m.checkpoint();
        if(layer==5u) {
            const auto initial=caller;
            world.run_command_selection_tu15(caller);
            check(caller.gp[0]==4u&&caller.gp[4]==stack+20u&&caller.xmm==initial.xmm&&
                caller.x87_status==initial.x87_status&&caller.floating_point->mxcsr==initial.floating_point->mxcsr&&
                caller.floating_point->x87_control_word==initial.floating_point->x87_control_word,
                "Native3BAA0 layer-5 result lost its physical count, stack or FP");
            const auto rows=m.view(output,168u);
            std::array<unsigned char,SHA256_DIGEST_LENGTH> digest{};
            SHA256(reinterpret_cast<const unsigned char*>(rows.data()),rows.size(),digest.data());
            // Unchanged XBE 3BAA0 with genuine 4CBE0 and 3BBC0, 2185 instructions.
            constexpr std::array<unsigned char,32> physical{
                0xd4,0xc6,0x85,0x2d,0xe2,0x1e,0x5a,0xaf,0xfb,0x6b,0x18,0xd5,0x88,0xed,0x85,0x8a,
                0x66,0x8f,0x50,0x36,0x50,0x1a,0xa0,0x46,0x94,0x8a,0xd8,0x76,0x45,0xf3,0xda,0x1e};
            check(digest==physical,"Native3BAA0 layer-5 descriptors differ from the physical XBE");
            equal(before,m.checkpoint());
            continue;
        }
        auto original=caller;
        world.run_actual(0x3baa0u,original);
        check(original.gp[0]==(layer==1?6u:0u),"3BAA0 original fixture lost accepted or masked commands");
        const auto expected=m.checkpoint();
        const auto descriptors=m.view(output,168u);
        const std::vector<std::byte> expected_rows(descriptors.begin(),descriptors.end());
        // The sort caller's four argument/return words and selector locals
        // must survive the native stack block writes byte for byte.
        std::array<std::byte,0x24> expected_frame;
        m.read(stack-0x24u,expected_frame);
        constexpr std::array material_order{2u,3u,5u,6u,7u,1u};
        for(unsigned i=0;i<original.gp[0];++i)
            check(Bytes(descriptors).u16(24u*i)==material_order[i],
                "Original3BAA0 diverged from the pinned physical tie order");
        restore_bytes(world,before);
        world.run_command_selection_tu15(caller);
        check(caller.gp[0]==original.gp[0]&&caller.gp[4]==original.gp[4]&&caller.xmm==original.xmm&&
            caller.x87_status==original.x87_status&&caller.floating_point->mxcsr==original.floating_point->mxcsr&&
            caller.floating_point->x87_control_word==original.floating_point->x87_control_word,
            "Native3BAA0 changed count, stack or FP at the caller boundary");
        check(std::equal(expected_rows.begin(),expected_rows.end(),m.view(output,168u).begin()),
            "Native3BAA0 changed accepted descriptors or rejected slot residue");
        check(std::ranges::equal(expected_frame,m.view(stack-0x24u,expected_frame.size())),
            "Native3BAA0 changed selector locals or the sort call frame");
        equal(expected,m.checkpoint());
    }
    std::cout<<"PASS material and layer-5 order plus masked commands through the original selector\n";

    // The shadow site must retain all packet and command bytes from the
    // original secondary walk, including the empty-visibility case.
    for(unsigned visible:{0u,1u}) {
        restore_bytes(world,initial);prepare_banks();prepare_draws(1,visible);
        constexpr auto secondary=0x5598f8u;
        put(0x4cd3a0u,secondary);
        world.write_source_call_input(secondary,m.view(ctx,0x2a80u));
        const auto before=m.checkpoint();
        auto original=world.prepare_source_call();original.gp[0]=0;
        world.run_actual(0x40e80u,original);
        const auto expected=m.checkpoint();restore_bytes(world,before);
        auto actual=world.prepare_source_call();actual.gp[0]=0;
        source_command_frame_site_tu15(world,actual,SourceCommandFrameSiteTu15::shadow);
        equal(expected,m.checkpoint());
        check(actual.x87_status==original.x87_status && actual.floating_point->mxcsr==original.floating_point->mxcsr &&
            actual.floating_point->x87_control_word==original.floating_point->x87_control_word,
            "Secondary native shadow walk changed FP control/status");
    }
    // Put the same ordinary command fixture in the actual main-camera slot.
    // With no observer the World uses individual calls. Installing an observer
    // admits the main store path, but this component fixture has no prepared
    // multiplayer frame and must still reject publication of a camera receipt.
    restore_bytes(world,initial);prepare_banks();prepare_draws(0,1);
    constexpr auto main_context=0x556e18u;
    put(0x4cd3a0u,main_context);
    world.write_source_call_input(main_context,m.view(ctx,0x2a80u));
    using Trace=std::vector<std::pair<std::uint32_t,std::size_t>>;
    struct Watch {
        SourceRuntimeMemory& bank;
        Watch(SourceRuntimeMemory& m,SourceRuntimeWriteGuard fn):bank(m) {
            source_runtime_register_write_observer(bank,this,std::move(fn));
        }
        ~Watch(){source_runtime_unregister_write_observer(bank,this);}
    };
    unsigned callbacks{};
    const auto walk=[&](bool observing) {
        SourceRuntimeUndoJournal undo(m,SourceRuntimeUndoJournal::Storage::packed,
            [](auto,auto){throw FormatError("Command frame changed World topology");});
        Trace writes;
        Watch trace(m,[&](auto at,auto width){writes.emplace_back(at,width);});
        bool missing_frame=false;
        try{world.run_native_command_frame_tu15();}
        catch(const FormatError& e) {
            if(std::string_view(e.what())!="Completed main camera observation lacks an actual prepared World frame")throw;
            missing_frame=true;
        }
        check(missing_frame==observing && !callbacks,"Command walk changed completed main-camera publication");
        check(Bytes(m.view(shader_bank+4u,4)).u32(0)>0,"Main-camera test did not append command records");
        world.require_presentation_boundary();
        return std::pair{std::move(writes),m.checkpoint()};
    };
    const auto reference=walk(false);
    auto observer=world.scoped_completed_main_camera_observer([&](const auto&,const auto&){++callbacks;});
    const auto compare_main=[&] {
        const auto actual=walk(true);
        check(actual.first==reference.first,"Main camera changed the order or extent of observed stores");
        check(actual.second.regions==reference.second.regions,"Main camera changed command, packet or stack bytes");
    };
    compare_main();
    SourceExecutionInputs capture;
    {SourceExecutionInputBinding binding(m,capture);compare_main();}
    SourceExecutionInputs replay(capture.finish());
    {SourceExecutionInputBinding binding(m,replay);compare_main();}
    replay.finish();

    // A journal or trace would deliberately keep this on the scalar path.
    // Check every byte of the unobserved walk against the observed one,
    // including the caller packet and untouched record tails.
    {
        const auto before=m.checkpoint();
        bool refused=false;
        try {world.run_native_command_frame_tu15();}
        catch(const FormatError& e) {
            if(std::string_view(e.what())!="Completed main camera observation lacks an actual prepared World frame")throw;
            refused=true;
        }
        check(refused && !callbacks && m.checkpoint().regions==reference.second.regions,
            "Unobserved command publication changed bytes or camera receipt behavior");
        world.require_presentation_boundary();
        restore_bytes(world,before);
    }

    // Reject a command write after one observed record store. The failed
    // mutation must still fault this World, unlike the late receipt rejection.
    bool started=false,blocked=false;
    Watch first_record(m,[&](auto at,auto){
        if(at>=records && at<records+16u*24u)started=true;
    });
    source_runtime_register_write_guard(m,&blocked,[&](auto at,auto){
        if(started && at>=records && at<records+16u*24u)throw FormatError("Blocked command store");
    });
    {
        struct Guard {
            SourceRuntimeMemory& bank;const void* key;
            ~Guard(){source_runtime_unregister_write_guard(bank,key);}
        } guard{m,&blocked};
        try{world.run_native_command_frame_tu15();}
        catch(const FormatError& e){blocked=std::string_view(e.what())=="Blocked command store";}
    }
    check(started && blocked && !callbacks,"Partial main-camera command writes escaped the guard");
    bool faulted=false;
    try{world.require_presentation_boundary();}catch(const FormatError&){faulted=true;}
    check(faulted,"Interrupted main-camera command writes did not fault the World");
    std::cout<<"PASS ordered main-camera stores, execution inputs, receipt refusal and partial-write fault\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
