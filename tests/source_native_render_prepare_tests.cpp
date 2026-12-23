#include "halo2/native_tu15_render_prepare.hpp"
#include "halo2/physics_live_world_tu15.hpp"
#include "halo2/original_data.hpp"
#include "halo2/source_physics_entry_observation.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include "../src/rendering/world/native_tu15_empty_attachments.hpp"
#include <algorithm>
#include <bit>
#include <cstdlib>
#include <iostream>
using namespace halo2;
namespace {
void check(bool v,const char* s){if(!v)throw FormatError(s);}
void equal(const SourceRuntimeMemory::Checkpoint& a,const SourceRuntimeMemory::Checkpoint& b) {
    check(a.regions.size()==b.regions.size(),"Native render prepare changed World topology");
    for(std::size_t i=0;i<a.regions.size();++i) {
        if(a.regions[i].address==0x60000000u)continue;
        if(a.regions[i]!=b.regions[i]) {
            for(std::size_t n=0;n<a.regions[i].bytes.size();++n)if(a.regions[i].bytes[n]!=b.regions[i].bytes[n])
                throw FormatError("Native render prepare differs at "+std::to_string(a.regions[i].address+n)+" in "+a.regions[i].owner);
        }
    }
}
void restore_bytes(PhysicsLiveWorldTu15& world,const SourceRuntimeMemory::Checkpoint& saved) {
    // Keep every actual native allocation/lease in place. Replacing World
    // topology with a bare memory checkpoint would retire those owners.
    const auto current=world.memory().checkpoint();check(saved.regions.size()==current.regions.size(),"Preparation services changed fixture topology");
    for(std::size_t i=0;i<saved.regions.size();++i) {
        const auto& a=saved.regions[i];const auto& b=current.regions[i];
        check(a.address==b.address&&a.owner==b.owner&&a.access==b.access&&a.page_bytes==b.page_bytes&&a.committed==b.committed&&a.bytes.size()==b.bytes.size(),
            "Preparation services replaced a native fixture lease");
        if(a.bytes==b.bytes)continue;
        check(a.access==SourceRuntimeMemory::Access::ReadWrite,"Preparation services changed a readonly fixture bank");
        for(std::size_t n=0;n<a.bytes.size();) {
            if(a.bytes[n]==b.bytes[n]){++n;continue;}
            const auto first=n;while(n<a.bytes.size()&&a.bytes[n]!=b.bytes[n])++n;
            world.write_source_call_input(a.address+std::uint32_t(first),std::span(a.bytes).subspan(first,n-first));
        }
    }
}
}
int main(int argc,char** argv)try {
    check(argc==3,"Supply TU15_XBE OPENING_MAP");
    if(!std::filesystem::is_regular_file(argv[1])||!std::filesystem::is_regular_file(argv[2]))return 77;
    const auto* scratch=std::getenv("HALO2_TEST_SCRATCH");check(scratch,"Preparation tests require owned scratch");
    Cache cache(argv[2],std::filesystem::path(argv[2]).parent_path(),OriginalData::load_xbe(argv[1]));
    PhysicsLiveWorldTu15 world(cache,argv[1],std::filesystem::path(scratch)/"saves");auto& m=world.memory();
    constexpr auto data=0x1000000u,pool=data,rows=data+0x1000u,tags=data+0x2000u,model=data+0x3000u,
        sections=data+0x4000u,bsp=data+0x5000u,clusters=data+0x6000u,definitions=data+0x7000u,
        instances=data+0x8000u,body=data+0x9000u,queue=data+0xa000u,ctx=data+0xb000u,
        frame=data+0xc000u,meta=data+0xd000u,stamps=data+0xe000u,units=0x4c6958u;
    check(m.find_unowned_range(data,data+0x20000u,0x20000u,4096)==data,"Preparation fixture overlaps another owner");
    m.mount(data,std::vector<std::byte>(0x20000),SourceRuntimeMemory::Access::ReadWrite,"native-render-prepare-inputs");
    const auto initial=m.checkpoint();
    struct Restore {PhysicsLiveWorldTu15& world;const SourceRuntimeMemory::Checkpoint& initial;
        ~Restore(){restore_bytes(world,initial);world.memory().release(data);}} restore{world,initial};
    const auto put=[&](std::uint32_t at,std::uint32_t value,unsigned size=4) {
        std::array<std::byte,4> bytes{};for(unsigned i=0;i<4;++i)bytes[i]=std::byte(value>>(8*i));
        world.write_source_call_input(at,std::span(bytes).first(size));
    };
    const auto arithmetic=[](const auto& abi){return NativeTu15PhysicsFrameFp{abi.floating_point->x87_control_word,abi.x87_status,abi.floating_point->mxcsr};};
    const auto same_fp=[&](const auto& expected,const auto& actual){const auto gold=arithmetic(expected);
        check(gold.control_word==actual.control_word&&gold.status==actual.status&&gold.mxcsr==actual.mxcsr,"Preparation changed final World FP");};
    put(0x4ecbd0,pool);put(pool+0x44,rows);put(0x4f0414,tags);put(tags+8,model);put(model+0x28,sections);
    put(0x4ecc18,bsp);put(bsp+0xa0,clusters);put(bsp+0x13c,definitions);put(bsp+0x144,instances);
    put(0x4f2d6c,frame);put(frame+0x64,meta);put(frame+0x38,0xabcd1234);put(meta+0x44,stamps);
    unsigned geometry_cases{},prepare_cases{};
    for(unsigned kind:{0u,1u,2u})for(unsigned request:{0u,1u})for(bool resident:{false,true}) {
        put(units+4,kind==0?0u:0xffffffffu);put(units+12,0);put(instances+0x34,0,2);
        const auto section=kind==0?sections:kind==1?clusters:definitions;
        const auto header=section+(kind==0?0x38u:0x28u),geometry=section+(kind==0?0x34u:0x50u);
        put(geometry,0x56781234);put(header+0x1e,resident?1:0,1);put(header+0x20,0xbeef0001);put(header+8,0);
        const auto before=m.checkpoint();auto original=world.prepare_source_call(std::array{kind==2?1u:0u});
        original.gp[0]=0;original.gp[2]=request;world.run_actual(0x449d0,original);const auto expected=m.checkpoint();
        check(original.gp[0]==((request&&!resident)?0u:0x56781234u),"Genuine449D0 did not exercise its declared request path");
        if(request&&resident)check(Bytes(m.view(stamps+24+0x14,4)).u32(0)==0xabcd1234,"Genuine resident resource did not publish its stamp");
        restore_bytes(world,before);const auto base=world.prepare_source_call();auto fp=arithmetic(base);
        const auto actual=source_native_render_geometry_tu15(world,0,std::uint8_t(request),kind==2?1:0,fp);
        check(actual==original.gp[0],"Native449D0 changed geometry result");equal(expected,m.checkpoint());same_fp(original,fp);++geometry_cases;
    }
    for(unsigned kind:{0u,1u,2u})for(unsigned path:{0u,1u,2u}) {
        put(units+4,kind==0?0u:0xffffffffu);put(units+12,0);put(instances+0x34,0,2);
        const auto section=kind==0?sections:kind==1?clusters:definitions;
        const auto header=section+(kind==0?0x38u:0x28u),geometry=section+(kind==0?0x34u:0x50u);
        put(geometry,0);put(header+8,16);put(header+0xc,path==0?0xffffffffu:0u);put(header+0x10,0);
        put(header+0x18,0,2);put(header+0x1c,kind==0?0xfff8u:0x24u,2);put(header+0x1e,0,1);put(header+0x20,0xabcd0001);
        put(tags,kind==0?0x65646f6du:0x73627370u);put(0x4751ac,path==2?1:0,1);put(0x4f2d70,0);put(0x4f2d78,7);
        constexpr auto flight=data+0xf000u,flight_rows=flight+0x100u,allocation=data+0x18000u;
        put(0x4f2d5c,flight);put(flight+0x44,flight_rows);put(flight_rows+12+2,path==1?1:0,1);put(flight_rows+12+3,7,1);
        put(0x4f2d64,allocation);put(frame+0x34,0);put(stamps+24+8,0);
        const auto before=m.checkpoint();auto original=world.prepare_source_call(std::array{kind==2?1u:0u});
        original.gp[0]=0;original.gp[2]=1;world.run_actual(0x449d0,original);const auto expected=m.checkpoint();
        check(original.gp[0]==(path==1?allocation+8u:0u),"Genuine449D0 failed its publication/refusal fixture");
        if(path==1)check(Bytes(m.view(geometry,4)).u32(0)==allocation+8u,"Genuine request did not publish geometry during the call");
        if(path==2&&kind!=0)check(Bytes(m.view(0x4f2d78,4)).u32(0)==8,"Genuine in-flight refusal missed its sbsp counter");
        restore_bytes(world,before);auto fp=arithmetic(world.prepare_source_call());
        const auto actual=source_native_render_geometry_tu15(world,0,1,kind==2?1:0,fp);
        check(actual==original.gp[0],"Native449D0 changed publication/refusal result");equal(expected,m.checkpoint());same_fp(original,fp);++geometry_cases;
    }
    for(unsigned i=0;i<7;++i) {
        put(rows+12*i+8,body+0x100*i);put(body+0x100*i+0xc,0xffffffffu);put(body+0x100*i+0x10,0xffffffffu);
        put(body+0x100*i+0xdc,0xffffffffu); // genuine D7230 has no active attachment
    }
    // Compare the *two public calls* used by the native walk. Whole 41C70
    // places its locals elsewhere, so its non-stack comparison below cannot
    // catch a missing push, stack probe, saved register or argument.
    const auto sp=world.prepare_source_call().gp[4];
    const auto snapshot=[&] {
        const auto view=m.view(0x60000000u,0x100000u);
        return std::vector<std::byte>(view.begin(),view.end());
    };
    const auto pristine=snapshot();
    const std::vector<std::byte> poison(0x2000u+16u,std::byte{0xa5});
    std::uint32_t cursor{};
    using Pair=detail::EmptyRenderAttachments;
    SourceRuntimeWriteSerial serial(m,SourceRuntimeWriteSerial::Visibility::CallBoundary);
    const Pair empty{m,nullptr,sp,cursor,&serial},scalar{m,nullptr,sp,cursor};
    const auto* ref=std::getenv("HALO2_REFERENCE_INACTIVE_RENDER_ATTACHMENTS");
    const bool reference=ref && *ref;
    constexpr auto object=0xbabe0003u,flags=0xffff8001u,list=data+0x12000u;
    // Non-marker groups with live tags, then each marker group with NONE.
    constexpr std::array groups{0x6c736e64u,0x65666665u,0x6c696768u,0x6c656e73u,0x4d475332u,0x7464746cu};
    for(unsigned i=0;i<32;++i) {
        put(list+i*24u,groups[i%groups.size()]);
        put(list+i*24u+4u,i%groups.size()<3?0x12340001u:0xffffffffu);
    }
    put(model+0x98u,list);
    put(body+0x300u,0xdead0000u);
    unsigned pairs{};
    using Writes=std::vector<std::pair<std::uint32_t,std::size_t>>;
    const auto compare_pair=[&](const Pair& pair,unsigned mode,unsigned count,bool expect_window,Writes* writes=nullptr) {
        put(model+0x94u,count);
        world.write_source_call_input(sp-0x2000u,poison);
        if(writes)writes->clear();
        const auto start=serial.load();
        auto update=world.prepare_source_call(std::array{flags});
        update.gp[0]=object;update.gp[3]=mode;
        const auto fp=arithmetic(update);
        world.run_actual(0xd7230u,update);same_fp(update,fp);
        auto schedule=world.prepare_source_call(std::array{mode,object});
        world.run_actual(0x41970u,schedule);same_fp(schedule,fp);
        const auto stores=serial.load()-start;
        const auto expected_writes=writes?*writes:Writes{};
        const auto expected=snapshot();
        world.write_source_call_input(sp-0x2000u,poison);
        if(writes)writes->clear();
        cursor=0;
        const auto before=serial.load();
        const auto inactive=(mode&0xffffu) || std::bit_cast<std::int32_t>(count)<=0?0u:count;
        Pair::Work work;
        if(reference && inactive) {
            const auto original=snapshot();
            check(!pair.submit(object,mode,flags,&work) && !cursor && serial.load()==before && original==snapshot(),
                "Reference mode consumed a nonempty attachment list");
            return;
        }
        check(pair.submit(object,mode,flags,&work),"Call-free attachment pair was declined");
        check(work.inactive_rows==inactive && work.window==(!reference && expect_window),"Unexpected attachment submission path");
        check(serial.load()-before==stores,"Attachment pair changed the original logical store count");
        if(writes)check(!writes->empty() && *writes==expected_writes,"Attachment pair changed receipt callback order or widths");
        check(cursor==0x41c02u && expected==snapshot(),"Attachment pair changed stack or return cursor");
        ++pairs;
    };
    for(unsigned mode:{0u,1u,0x10000u,0xffff8000u})for(unsigned count:{0u,0xffffffffu,1u,3u,6u,32u})
        compare_pair(empty,mode,count,true);
    compare_pair(scalar,0,6,false);
    if(!reference) {
        // Alternate calls with and without 41970's inactive-list walk.
        // A nonempty D7230 head must end the shared window before fallback.
        constexpr auto other=0xbabe0007u;
        put(rows+12u*7u+8u,body+0x700u);
        put(body+0x7dcu,0u);
        put(model+0x94u,6);
        const auto replay=[&](auto& calls,bool shared) {
            world.write_source_call_input(sp-0x2000u,poison);
            const auto before=serial.load();
            for(unsigned i=0;i<4;++i) {
                Pair::Work entry;
                if(i==3)check(!calls.submit(other,1u,flags),"Active attachment pair was consumed");
                check(calls.submit(object,i&1u,flags+i,&entry) && entry.window &&
                      entry.reused==(shared && i>0 && i<3),"Incorrect attachment window lifetime");
            }
            return before;
        };
        const auto start=replay(empty,false);
        const auto stores=serial.load()-start;
        const auto expected=snapshot();
        std::uint64_t before{};
        {
            detail::EmptyRenderAttachmentBatch batch(empty);
            before=replay(batch,true);
        }
        check(cursor==0x41c02u && expected==snapshot() && serial.load()-before==stores,
              "Batched pairs changed stack, return cursor or store count");
        put(rows+12u*7u+8u,0u);
    }
    {
        // A camera receipt anchored on the stack is allowed to observe the
        // pair but receives no batched serial. Check each store in order.
        Writes writes;
        const Pair observed{m,&writes,sp,cursor};
        source_runtime_register_write_observer(m,&writes,[&](auto at,auto bytes){writes.emplace_back(at,bytes);});
        try{compare_pair(observed,0,0,false,&writes);compare_pair(observed,0,6,false,&writes);}
        catch(...){source_runtime_unregister_write_observer(m,&writes);throw;}
        source_runtime_unregister_write_observer(m,&writes);
    }
    {
        SourceRuntimeWriteSerial every_store(m);
        compare_pair(empty,0,6,false);
        compare_pair(empty,1,0,false);
    }
    world.write_source_call_input(sp-0x2000u,poison);
    put(sp,0xffffffffu);
    const auto untouched=snapshot();
    const auto decline=[&](unsigned mode) {
        cursor=0;
        const auto before=serial.load();
        check(!empty.submit(object,mode,flags) && !cursor && before==serial.load() && untouched==snapshot(),
            "Attachment preflight consumed a live or observed call");
    };
    put(model+0x94u,6);
    for(auto group:{0x6c656e73u,0x4d475332u,0x7464746cu}) {
        put(list+5u*24u,group);put(list+5u*24u+4u,0x12340001u);
        decline(0x10000u); // Live marker at the last row, even with an empty marker name.
    }
    put(list+5u*24u+4u,0xffffffffu);
    put(model+0x94u,33);decline(0);
    put(model+0x94u,1);
    put(model+0x98u,sp-Pair::below_sp);decline(0); // Extra EBP save aliases the first group.
    put(model+0x98u,0xffffffffu);decline(0);
    check(empty.submit(object,1u,flags),"Busy mode consulted the attachment count");
    world.write_source_call_input(sp-0x2000u,poison);
    put(sp,0xffffffffu);
    put(model+0x94u,0);put(body+0x3dcu,0u);decline(1u);put(body+0x3dcu,0xffffffffu);
    put(rows+12u*3u+8u,sp-0xdcu);decline(1);put(rows+12u*3u+8u,body+0x300u);
    {
        SourcePhysicsEntryObserverBinding observer(m,[](bool,auto,const auto&){});
        decline(0);
    }
    unsigned stores{};
    source_runtime_register_write_observer(m,&stores,[&](auto,auto){++stores;});
    try{decline(0);}catch(...){source_runtime_unregister_write_observer(m,&stores);throw;}
    source_runtime_unregister_write_observer(m,&stores);
    source_runtime_register_write_guard(m,&stores,[&](auto,auto){++stores;});
    try{decline(0);}catch(...){source_runtime_unregister_write_guard(m,&stores);throw;}
    source_runtime_unregister_write_guard(m,&stores);
    {SourceRuntimePolicyHold held(m);decline(0);}
    {SourceRuntimePolicyChange changing(m);decline(0);}
    check(!stores,"Declining attachment pair delivered writes");
    // Entry observation forces the general dispatcher. Compare it to the
    // ordinary live call with identical caller bytes and FP controls.
    unsigned root_cases{};
    const auto compare_root=[&](unsigned entry,auto setup,bool read_only=false) {
        const auto init=[&] {
            world.write_source_call_input(sp-0x2000u,poison);
            auto a=world.prepare_source_call(std::array{object});
            a.gp[1]=0xe134569au;a.gp[3]=0xdeadbeefu;a.gp[6]=0xcdef1234u;
            a.gp[7]=0x89abcdefu;a.eflags=0x8d7u;a.xmm[3][2]=0xcafebabeu;
            setup(a);return a;
        };
        const auto outputs=[&] {
            auto bytes=snapshot();
            for(const auto& [address,size]:std::array<std::pair<unsigned,unsigned>,3>{{
                    {0x473644u,4u},{0x4c683cu,20u},{0x492348u,28u}}}) {
                const auto view=m.view(address,size);
                bytes.insert(bytes.end(),view.begin(),view.end());
            }
            if(entry==0x22830u) {
                const auto slots=m.view(0x4c51d0u,24*0x68);
                bytes.insert(bytes.end(),slots.begin(),slots.end());
            }
            if(entry==0x1373f0u) {
                for(const auto view:{m.view(0x556e18u,0xa60u),m.view(queue,64u)})
                    bytes.insert(bytes.end(),view.begin(),view.end());
            }
            return bytes;
        };
        auto expected=init();
        const auto before=serial.load();
        unsigned entries{};
        {
            SourcePhysicsEntryObserverBinding observer(m,[&](bool start,auto pc,const auto&){
                if(start && pc==entry)++entries;
            });
            world.run_actual(entry,expected);
        }
        check(entries,"Render root did not take the observed route");
        const auto count=serial.load()-before;
        if(entry==0x22830u)check(count==552+4,"Model view reset lost logical stores");
        const auto expected_bytes=outputs();
        auto actual=init();
        const auto start=serial.load();
        world.run_actual(entry,actual);
        check(count==serial.load()-start && (read_only?count==0:count>0),"Render root changed logical store count");
        check(expected_bytes==outputs(),"Render root changed caller or view outputs");
        check(actual.gp==expected.gp && actual.eflags==expected.eflags &&
              actual.fs_base==expected.fs_base && actual.xmm==expected.xmm &&
              actual.x87_depth==expected.x87_depth && !actual.active_mmx,
              "Render root changed returned registers");
        same_fp(expected,arithmetic(actual));++root_cases;
    };
    put(0x4ecc14u,0);
    // No active BSP. Three pushes, the full reset and a single 22878 write.
    compare_root(0x22830u,[&](auto&) {
        world.write_source_call_input(0x4c51d0u,std::span(poison).first(24*0x68));
    });
    for(unsigned count:{0u,17u,512u})compare_root(0x1373f0u,[&](auto& a) {
        constexpr auto view=0x556e18u;
        a.gp[2]=view;
        world.write_source_call_input(view,std::span(poison).first(0xa60u));
        world.write_source_call_input(queue,std::span(poison).first(64u));
        for(unsigned i=0;i<4;++i)put(view+12+i*4,queue+i*16);
        put(view+0xa5cu,count,2);
    });
    for(unsigned view=0;view<4;++view)
        compare_root(0x172200u,[&](auto& a){a.gp[1]=view;},true);
    for(unsigned views:{1u,2u,3u,4u})compare_root(0x2c470u,[&](auto& a) {
        a.gp[0]=views;
        put(0x473644u,0xababababu);
        for(unsigned offset=0;offset<20;offset+=4)put(0x4c683cu+offset,0xa5a5a5a5u);
    });
    put(0x4c65f0u,13,2);put(0x4c65f4u,973,2);
    put(0x4ecc14u,definitions);put(definitions+0x84u,instances);put(instances+0x1cu,0xabcd1234u);
    for(unsigned present:{0u,1u}) {
        put(definitions+0x80u,present);put(instances+4u,3);put(bsp+8u,3);
        compare_root(0x226b0u,[](auto&){},true);
        put(0x51df50u,present?frame:0u);put(frame+5u,1,1);put(0x515ef5u,0,1);
        compare_root(0x335b0u,[](auto&){},true);
        compare_root(0x1be90u,[&](auto&) {
            for(unsigned offset=0;offset<28;offset+=4)put(0x492348u+offset,0xa5a5a5a5u);
        });
    }
    put(0x4cd3a0u,0x5598f8u);put(0x5598f8u+20u,queue);put(queue+4u,0,2);
    for(unsigned ebx:{0u,0x5598f8u})for(unsigned append:{0u,1u})
        compare_root(0x136230u,[&](auto& a) {
            a.gp[0]=0x5598f8u;a.gp[3]=ebx;a.x87_status=0x20u;put(sp+4u,append);
        });
    compare_root(0xd7230u,[&](auto& a){a.gp[0]=object;a.gp[3]=0;put(sp+4u,flags);});
    compare_root(0x41970u,[&](auto&){put(sp+4u,0);put(sp+8u,object);});
    for(unsigned type:{0u,1u,0x8001u,0xffffu}) {
        put(0x48c5bcu,type,2);
        for(unsigned i=0;i<7;++i)put(0x48c5d0u+4u*i,0xa4590000u+i);
        compare_root(0xc3960u,[&](auto& a){a.gp[0]=0x48c5b8u;a.gp[2]=sp-0x100u;});
    }
    constexpr auto caster=body+0x300u;
    put(body+0x14u,0xffffffffu);put(rows+8u,body);
    for(unsigned path=0;path<6;++path) {
        put(0x4ce3f0u,path==1?0xffffffffu:object);
        put(rows+38u,path==2?0x10u:0u,1);
        put(caster+4u,path==3?1u:0u,1);
        put(caster+0x14u,path>=4?0xaaaa0000u:0xffffffffu);
        put(body+4u,path==5?1u:0u,1);
        compare_root(0x3d7b0u,[&](auto& a){a.gp[6]=object;a.gp[7]=sp-0xf8u;});
    }
    put(caster+0x14u,0xffffffffu);put(caster+0xccu,0xaaaa0001u);
    put(0x4eabc4u,meta);put(0x515f14u,queue);put(queue+0x44u,stamps);
    put(stamps+0x104u,object);
    for(unsigned path:{0u,1u,2u}) {
        put(caster+7u,path==2,1);put(stamps+0x103u,path,1);
        compare_root(0x3dc80u,[](auto&){});
    }
    world.write_source_call_input(sp-0x2000u,std::span(pristine).subspan(sp-0x60002000u,poison.size()));
    put(body+0x300u,0);put(model+0x98u,0);
    put(ctx+0x14,queue);put(queue+8,queue+0x100);put(queue+12,queue+0x200);
    put(queue+0x100,0x8001,2);put(queue+0x102,0xffff,2);put(queue+0x200,0xabcd0000);put(queue+0x204,0xbeef0006);
    for(unsigned mode:{0u,1u,2u,0x10000u})for(unsigned shape:{0u,1u,2u}) {
        put(queue+4,2,2);put(body+0x10,shape?0xaaaa0001u:0xffffffffu);put(body+0xc,shape?0xbbbb0002u:0xffffffffu);
        put(body+0x100+0x10,shape==2?0xcccc0003u:0xffffffffu);put(body+0x100+0xc,shape==2?0xdddd0004u:0xffffffffu);
        const auto before=m.checkpoint();auto original=world.prepare_source_call();original.gp[7]=ctx;original.gp[3]=mode;
        world.run_actual(0x41c70,original);const auto expected=m.checkpoint();restore_bytes(world,before);
        auto fp=arithmetic(world.prepare_source_call());source_native_render_prepare_tu15(world,ctx,mode,fp);
        equal(expected,m.checkpoint());same_fp(original,fp);++prepare_cases;
    }
    std::cout<<"PASS "<<root_cases<<" render root comparisons, "<<pairs<<" full-stack attachment pairs and store counts, fallback controls, "<<geometry_cases<<" complete449D0 World comparisons with genuine resident/unavailable130980 and "<<prepare_cases<<
        " complete41C70/41C10 World hierarchy comparisons with genuineD7230/41970, all non-stack bytes and FP\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
