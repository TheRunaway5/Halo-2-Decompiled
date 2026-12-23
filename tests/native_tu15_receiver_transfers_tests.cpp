#include "rendering/native_tu15_view_reset.hpp"
#include "rendering/native_tu15_view_setup.hpp"
#include "rendering/native_tu15_cluster_contents.hpp"
#include "rendering/native_tu15_object_admission.hpp"
#include "rendering/native_tu15_model_draw_submission.hpp"
#include "rendering/native_tu15_model_hierarchy.hpp"
#include "rendering/native_tu15_object_submit.hpp"
#include "rendering/models/native_tu15_model_section_writes.hpp"
#include "rendering/models/model_page_reads.hpp"
#include "rendering/models/live_object_rows_tu15.hpp"
#include "pstencil/native_tu15_light_view.hpp"
#include "halo2/detail/source_runtime_dirty_pages.hpp"
#include "halo2/source_execution_inputs.hpp"
#include <iostream>
#include <stdexcept>

namespace halo2 {
class PhysicsLiveWorldTu15 {
public:
    static void seal(SourcePhysicsContactRuntimeServices& services) {
        services.immutable_instruction_cursor.services_=&services;
    }
};
}

namespace {
using namespace halo2;
using namespace native_receiver_transfers;
using State=physics_world_runtime_detail::WorldState;
constexpr std::uint32_t root=0x600ed000u,camera=root+0x1000u;
constexpr std::uint32_t view_bank=0x558000u,camera_buffer=0x55c000u;
constexpr std::uint32_t reset_entry=root-0x14u,setup_entry=root-0x38u;
constexpr std::uint32_t origin=root+0x800u;
constexpr std::array service_sites{0x38846eu,0x21f590u,0x33b595u};

void need(bool condition,const char *message) {
    if(!condition)throw std::runtime_error(message);
}

void put(SourceRuntimeMemory &bank,std::uint32_t address,std::uint32_t value,unsigned width=4) {
    bank.write(address,std::as_bytes(std::span(&value,1)).first(width));
}

enum class Policy { Ordinary,GuardFault,MemoryObserver,StoreObserver,Tape,WrongFrame,Overlap,Backward };

struct Fault {};
void render_object_rows() {
    using Rows=detail::LiveObjectRowsTu15;
    using Access=SourceRuntimeMemory::Access;
    constexpr std::uint32_t global=0x4ecbd0u,pool=0x100000u,headers=0x101000u,body=0x104000u;
    SourceRuntimeMemory bank;
    const std::vector<std::byte> page(4096);
    bank.mount(global,std::vector<std::byte>(4),Access::ReadWrite,"objects");
    bank.mount(pool,page,Access::ReadWrite,"pool");
    bank.mount(headers,page,Access::ReadWrite,"headers");
    bank.mount(body,page,Access::ReadOnly,"body");
    put(bank,global,pool);
    put(bank,pool+0x24,12);
    put(bank,pool+0x38,3);
    put(bank,pool+0x44,headers);
    for(unsigned i=0;i<3;++i) {
        put(bank,headers+12*i,0x8130u+i,2);
        put(bank,headers+12*i+8,body+16*i);
    }
    const std::array<SourceBspAdmissionRecord,4> queue{{
        {.id=0x81310001u},{.id=0x81300000u},{.id=0x81320002u},{.id=0x81310001u}}};
    constexpr auto second=0x81310001u;
    const auto prefix=[&]{return Rows::checked_prefix(bank,queue);};
    const auto direct=[&]{return Rows::body(bank,second);};
    if(std::getenv("HALO2_REFERENCE_RENDER_OBJECT_ROWS") || std::getenv("HALO2_REFERENCE_WORLD_DATUM_LOOKUP") ||
       std::getenv("HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS") || std::getenv("HALO2_REFERENCE_SCALAR_VECTOR_READS") ||
       std::endian::native!=std::endian::little) {
        need(!prefix() && !direct(),"Render object reference control ignored");
        return;
    }
    need(prefix()==4 && direct()==body+16,"Missing typed render object row");
    need(!Rows::body(bank,0xffffffffu) && !Rows::body(bank,0x81330003u),"Invalid render object");
    put(bank,headers,0,2);
    need(prefix()==1 && !Rows::body(bank,0),"Missing salt admitted");
    put(bank,headers,0x8130u,2);
    put(bank,headers+24,0x9132u,2);
    need(prefix()==2 && !Rows::body(bank,queue[2].id),"Stale object reused");
    put(bank,headers+24,0x8132u,2);
    put(bank,pool+0x38,0x80000004u);
    need(!prefix() && !direct(),"Negative pool limit admitted");
    put(bank,pool+0x38,3);
    put(bank,pool+0x24,16);
    need(!prefix() && !direct(),"Dynamic and fixed strides confused");
    put(bank,pool+0x24,12);
    put(bank,headers+20,0);
    need(!prefix() && !direct(),"Null object body admitted");
    put(bank,headers+20,body+4093);
    need(!prefix() && !direct(),"Truncated body admitted");
    put(bank,headers+20,body+32);
    need(direct()==body+32,"Body replacement ignored");
    bank.release(body);
    bank.reserve(body,4096,4096,"replacement");
    need(!prefix() && !direct(),"Uncommitted body admitted");
    bank.commit(body,page);
    need(prefix()==4 && direct()==body+32,"Committed replacement ignored");
    bank.release(headers);
    bank.mount(headers,std::vector<std::byte>(18),Access::ReadWrite,"salt");
    bank.mount(headers+18,std::vector<std::byte>(18),Access::ReadWrite,"separate owner");
    put(bank,headers+12,0x8131u,2);
    put(bank,headers+20,body+16);
    need(!prefix() && !direct(),"Fragmented row admitted");
    put(bank,pool+0x44,headers+0x1000);
    bank.mount(headers+0x1000,page,Access::ReadWrite,"other rows");
    put(bank,headers+0x1000+12,0x8131u,2);
    put(bank,headers+0x1000+20,body+64);
    need(direct()==body+64 && prefix()==1,"Header table replacement ignored");
}

void model_scalar_stores() {
    using Writes=model_page_reads::ScalarStores;
    using Access=SourceRuntimeMemory::Access;
    constexpr std::uint32_t base=0x200000u;
    const auto* control=std::getenv("HALO2_REFERENCE_MODEL_SCALAR_STORES");
    const bool reference=control && *control && *control!='0';
    struct Result {
        SourceRuntimeMemory::Checkpoint memory;
        std::vector<std::array<std::uint32_t,3>> events;
        std::vector<std::uint32_t> dirty;
        std::uint64_t serial{};
        unsigned faults{},replaced{};
        bool operator==(const Result&) const=default;
    };
    const auto run=[&](bool selected) {
        SourceRuntimeMemory bank,other;
        const std::vector<std::byte> page(4096,std::byte{0x93});
        bank.mount(base,std::vector<std::byte>(8192,std::byte{0xa1}),Access::ReadWrite,"output");
        bank.mount(base+8192,page,Access::ReadWrite,"separate");
        bank.mount(base+12288,page,Access::ReadOnly,"immutable");
        bank.reserve(base+16384,4096,4096,"uncommitted");
        other.mount(base,page,Access::ReadWrite,"other");
        SourceRuntimeWriteSerial serial(bank);
        detail::SourceRuntimeDirtyPages pages(bank);
        Result result;
        SourceModelResourceWorld w;
        w.direct_memory=&bank;
        w.write=[&](auto p,auto n){return bank.mutable_view(p,n);};
        if(selected)Writes::bind(w,bank);
        const auto write=[&](const SourceModelResourceWorld& world,std::uint32_t at,auto value,bool expected=false) {
            const auto before=serial.load();
            const bool kept=selected && Writes::store(world,at,value);
            need(kept==(selected && !reference && expected),"Model scalar write admission differs");
            if(!kept) {
                need(before==serial.load(),"Declined scalar write incremented the serial");
                auto bytes=world.write(at,sizeof(value));
                std::memcpy(bytes.data(),&value,sizeof(value));
            }
            need(serial.load()==before+1,"Scalar model store lost its live serial");
        };
        write(w,base+3u,0x44444444u); // No builder. Also warm the real bank dispatcher.
        {
            Writes live(w,bank,true);
            write(w,base+1u,0x7fc12345u,true);
            write(w,base+4u,std::uint16_t{0xabcd},true);
            write(w,base+3u,std::uint8_t{0x5a},true);
            write(w,base+3u,std::uint8_t{0x5a},true);
            write(w,base+32u,std::uint64_t{0x77ccddaa55aa44eeull});
            write(w,base+4095u,0x12345678u); // One owner, split page.
            auto copy=w;
            write(copy,base+31u,std::uint8_t{0x5b});
            w.direct_memory=&other;
            write(w,base+11u,0x99999999u);
            w.direct_memory=&bank;
            const auto writer=w.write;
            w.write=[&](auto p,auto n){++result.replaced;return bank.mutable_view(p,n);};
            write(w,base+17u,0xbad0d00du);
            w.write=writer;
            {
                Writes child(w,bank,false);
                write(w,base+19u,0xdead1234u);
            }
            write(w,base+19u,0x1234deadu,true);
            // A watch or failing policy installed by a model service must
            // own the next store, even after an earlier direct hit.
            source_runtime_register_write_observer(bank,&result,[&](auto at,auto n) {
                result.events.push_back({at,std::uint32_t(n),std::to_integer<unsigned>(bank.view(at,1)[0])});
            });
            write(w,base+8u,std::uint8_t{0x13});
            write(w,base+8u,std::uint16_t{0x3456});
            source_runtime_unregister_write_observer(bank,&result);
            source_runtime_register_write_guard(bank,&result,[](auto,auto){throw Fault{};});
            try{write(w,base+8u,0x7425u);}catch(const Fault&){++result.faults;}
            source_runtime_unregister_write_guard(bank,&result);
            for(const auto at:{base+8190u,base+12288u,base+16384u}) {
                need(!Writes::store(w,at,0x77777777u),"Scalar write claimed invalid bank extent");
                try{(void)w.write(at,4);}catch(const std::exception&){++result.faults;}
            }
            bank.commit(base+16384,page);
            put(bank,base+40u,0x400u); // The watch was removed since the last warm store.
            write(w,base+16384u,0x10203040u,true);
            bank.release(base+16384);
            need(!Writes::store(w,base+16384u,0x11111111u),"Scalar write retained a released page");
            bank.mount(base+16384,page,Access::ReadWrite,"replacement");
            put(bank,base+40u,0x408u);
            write(w,base+16388u,0x40302010u,true);
        }
        write(w,base+32u,0x11223344u);
        need(result.replaced==1 && result.faults==4 && result.events.size()==2 &&
             result.events[1][2]==0x13u,"Model scalar callback or fault prefix differs");
        result.memory=bank.checkpoint();
        result.serial=serial.load();
        pages.drain([&](auto p){result.dirty.push_back(p);});
        return result;
    };
    need(run(false)==run(true),"Model scalar output, serial, observed bytes or dirty pages differ");
    std::cout<<"Model scalar write ownership and lifetime comparisons passed\n";
}

void resident_model_sections() {
    using R=SourceRuntimeNativeWriteRange;
    using Access=SourceRuntimeMemory::Access;
    using Visibility=SourceRuntimeWriteSerial::Visibility;
    enum Mode { Ordinary,Empty,Duplicate,Full,Split,Observed,Exact,ReadOnly,Guard,WrongBank,BadAge,BadExtent };
    constexpr std::uint32_t age=0x10000u,selected=0x20fffu,cached=0x30fffu;
    const auto* control=std::getenv("HALO2_REFERENCE_MODEL_SECTION_STORES");
    const bool reference=control && *control && *control!='0';
    struct Result {
        SourceRuntimeMemory::Checkpoint bytes;
        std::vector<std::uint32_t> pages;
        std::vector<std::array<std::uint32_t,3>> events;
        std::uint64_t calls{},serial{};
        std::uint32_t pc=0x4c2b0u;
        bool fault{};
        bool operator==(const Result&) const=default;
    };
    const auto run=[&](Mode mode,unsigned fault,bool direct) {
        SourceRuntimeMemory bank;
        const auto mount=[&](auto base,unsigned size,Access access=Access::ReadWrite) {
            bank.mount(base,std::vector<std::byte>(size,std::byte{0x5a}),access,"resident section owner");
        };
        mount(age,512*24);
        mount(selected-4095u,8192);
        if(mode==Split) {mount(cached-4095u,4096);mount(cached+1u,4096);}
        else mount(cached-4095u,8192,mode==ReadOnly?Access::ReadOnly:Access::ReadWrite);
        SourceModelResourceWorld world;world.direct_memory=mode==WrongBank?nullptr:&bank;
        const auto count=mode==Full?16u:4u;
        std::array ranges{R{age,512u*24u},R{selected,count},R{cached,count}};
        std::array<SourceModelResidentRequest,16> requests;
        std::array<std::uint8_t,16> choices,active;
        unsigned n{};
        for(unsigned i=0;i<count;++i) {
            const bool skip=mode==Empty || (mode!=Full && i==0);
            choices[i]=skip?255:std::uint8_t(i+3);
            active[i]=skip?255:std::uint8_t(i&1);
            if(!skip) {
                const auto slot=mode==Duplicate || i&1?0u:511u;
                requests[n++]={0x40000u+slot*0x5cu,3u,age+slot*24+20};
            }
        }
        SourceModelResidentSelection output{world,selected,cached,std::span(choices).first(count),std::span(active).first(count)};
        Result out;
        if(mode==Observed)source_runtime_register_write_observer(bank,&out,[&](auto p,auto bytes) {
            out.events.push_back({out.pc,p,std::uint32_t(bytes)});
        });
        if(mode==Guard)source_runtime_register_write_guard(bank,&out,[&](auto p,auto bytes) {
            out.events.push_back({out.pc,p,std::uint32_t(bytes)});
            if(out.events.size()==fault)throw Fault{};
        });
        SourceRuntimeWriteSerial serial(bank,Visibility::CallBoundary);
        SourceRuntimeWriteSerial other(bank,mode==Exact?Visibility::EveryStore:Visibility::CallBoundary);
        detail::SourceRuntimeDirtyPages dirty(bank);
        const auto clock=0x7261b901u;
        bool grouped=false;
        if(direct) {
            const auto before=bank.checkpoint();
            if(mode==BadAge)++requests[n-1].age;
            if(mode==BadExtent)--ranges[2].bytes;
            grouped=native_model_sections::Binding::store(bank,ranges,std::span(requests).first(n),
                clock,output,serial,{},out.calls,out.pc);
            if(mode==BadAge)--requests[n-1].age;
            need(grouped==(!reference && mode<=Full),"resident section window admission differs");
            if(grouped)need(output.window_stores==count+2*n,"resident logical writes differ");
            else {
                dirty.drain([&](auto){need(false,"refused selection dirtied a page");});
                need(!output.window_stores && !out.calls && !serial.load() && out.pc==0x4c2b0u &&
                    out.events.empty() && bank.checkpoint()==before,"refused selection produced effects");
            }
        }
        if(!grouped)try {
            for(unsigned i=0;i<n;++i) {
                ++out.calls;out.pc=0x1309a8u;put(bank,requests[i].age,clock);
            }
            for(unsigned i=0;i<count;++i) {
                bank.mutable_view(selected+i,1)[0]=std::byte(choices[i]);
                if(active[i]!=255)bank.mutable_view(cached+i,1)[0]=std::byte(active[i]);
            }
        } catch(const Fault&){out.fault=true;}
          catch(const std::runtime_error&){if(mode!=ReadOnly)throw;out.fault=true;}
        need(out.fault==(mode==Guard || mode==ReadOnly),"resident selection failure prefix missing");
        if(mode==Guard)source_runtime_unregister_write_guard(bank,&out);
        if(mode==Observed)source_runtime_unregister_write_observer(bank,&out);
        dirty.drain([&](auto p){out.pages.push_back(p);});
        out.bytes=bank.checkpoint();out.serial=serial.load();
        need(other.load()==out.serial,"resident selection serial subscribers diverged");
        return out;
    };
    for(auto mode:{Ordinary,Empty,Duplicate,Full,Split,Observed,Exact,ReadOnly,WrongBank,BadAge,BadExtent})
        need(run(mode,0,false)==run(mode,0,true),"resident section bytes, counter, serial, PC or dirty pages differ");
    for(unsigned i=1;i<=10;++i)
        need(run(Guard,i,false)==run(Guard,i,true),"resident section guarded prefix differs");
    std::cout<<"21 resident model section store comparisons passed\n";
}
struct Outcome {
    SourcePhysicsWorldRuntimeAbi abi;
    SourceRuntimeMemory::Checkpoint bank;
    std::vector<std::array<std::uint32_t,3>> observed;
    std::uint64_t write_count;
    std::uint32_t pc;
    bool fault;
};

Outcome run(bool setup,unsigned count,Policy policy,bool grouped) {
    SourceRuntimeMemory bank;
    using Access=SourceRuntimeMemory::Access;
    bank.mount(view_bank,std::vector<std::byte>(0x6000,std::byte{0x5a}),Access::ReadWrite,"secondary view and queues");
    bank.mount(0x600ec000u,std::vector<std::byte>(0x4000,std::byte{0x76}),Access::ReadWrite,"original caller stack");
    bank.mount(0x46a0e4u,std::vector<std::byte>(4),Access::ReadWrite,"original float constant");
    bank.mount(0x474c24u,std::vector<std::byte>(2),Access::ReadWrite,"original view tag");
    put(bank,0x46a0e4u,0x3f800000u);
    put(bank,0x474c24u,0x2266u,2);
    for(unsigned n=0;n<6u*111u;++n)put(bank,camera+n*4u,0x3e000000u+n*3u);
    put(bank,origin+0,0x3f800000u);
    put(bank,origin+4,0xbf800000u);
    put(bank,origin+8,0x00000000u);
    for(unsigned n=0;n<4;++n) {
        const auto queue=0x55b000u+n*0x20u;
        put(bank,secondary_view+0xcu+n*4u,queue);
    }
    put(bank,secondary_view+0xa5cu,count,2);
    put(bank,secondary_view,policy==Policy::Overlap?camera:camera_buffer);

    SourcePhysicsContactRuntimeAbi abi{};
    abi.gp={0x44u,0x256u,secondary_view,count,setup?setup_entry:reset_entry,0x77u,0x88u,0x99u};
    abi.eflags=policy==Policy::Backward?0x602u:0x202u;
    abi.floating_point=SourcePhysicsFactoryFloatingPoint{0x37fu,0x1f80u};
    abi.x87[0]=0.75L;
    abi.x87_depth=1;
    if(setup) {
        constexpr std::array args{0x134c3eu,secondary_view,1u,camera,0x33u,0u,origin,0x3f000000u,1u,0x3d000000u};
        for(unsigned i=0;i<args.size();++i)put(bank,setup_entry+4u*i,args[i]);
    } else put(bank,reset_entry,0x134c4du);

    std::uint32_t pc{};
    SourcePhysicsContactRuntimeServices services;
    services.instruction=[](auto){throw std::runtime_error("Unexpected literal service");};
    services.instruction_cursor={&pc,nullptr,nullptr,service_sites,
        std::this_thread::get_id(),&services.instruction.target_type(),true,true};
    std::vector<std::array<std::uint32_t,3>> observed;
    SourcePhysicsContactRecordObserver store_observer;
    if(policy==Policy::StoreObserver)store_observer=[&](const auto &store) {
        observed.push_back({store.instruction,store.address,std::uint32_t(store.written.size())});
    };

    const int owner{};
    const auto fault_address=setup?camera_buffer+12u:secondary_view+0x21cu+8u;
    if(policy==Policy::GuardFault)source_runtime_register_write_guard(bank,&owner,[&](auto at,auto bytes) {
        if(at<=fault_address && fault_address-at<bytes)throw Fault{};
    });
    if(policy==Policy::MemoryObserver)source_runtime_register_write_observer(bank,&owner,[&](auto at,auto bytes) {
        observed.push_back({pc,at,std::uint32_t(bytes)});
    });
    SourceRuntimeWriteSerial serial(bank,SourceRuntimeWriteSerial::Visibility::CallBoundary);
    SourceRuntimeWriteSerial continuation(bank,SourceRuntimeWriteSerial::Visibility::CallBoundary);
    SourceExecutionInputs tape;
    std::optional<SourceExecutionInputBinding> tape_binding;
    if(policy==Policy::Tape)tape_binding.emplace(bank,tape);

    State state{bank,store_observer,services,SourcePhysicsContactImage::TitleUpdate15};
    state.load(abi);
    bool fault=false;
    {
        std::optional<Scope> scope;
        if(grouped && !reference())scope.emplace(bank,serial,services,policy==Policy::WrongFrame?root-4u:root);
        try {
            const auto unexpected_child=[](auto&&...) {throw std::runtime_error("Unexpected view setup child");};
            need(setup?native_view_setup_detail::bridge(state,unexpected_child):native_view_reset_detail::bridge(state),
                 "Native view adapter refused normal test services");
        } catch(const Fault &) {fault=true;}
    }
    need(!Scope::current(bank,services),"Receiver scope survived the source call");
    need(serial.load()==continuation.load(),"Exact serial subscribers diverged");
    tape_binding.reset();
    tape.finish();
    if(policy==Policy::GuardFault)source_runtime_unregister_write_guard(bank,&owner);
    if(policy==Policy::MemoryObserver)source_runtime_unregister_write_observer(bank,&owner);
    return {state.save(),bank.checkpoint(),std::move(observed),serial.load(),pc,fault};
}

void compare(bool setup,unsigned count,Policy policy) {
    const auto expected=run(setup,count,policy,false);
    const auto actual=run(setup,count,policy,true);
    need(actual.fault==expected.fault && actual.fault==(policy==Policy::GuardFault),"Fault prefix differs");
    need(actual.bank==expected.bank,"Complete retained bytes differ");
    need(actual.write_count==expected.write_count && actual.write_count>0,"Logical write count differs");
    need(actual.pc==expected.pc && actual.observed==expected.observed,"Instruction or callback order differs");
    const auto &a=actual.abi,&b=expected.abi;
    // The REP state preserves all flags. AF remains undefined after specific
    // shift/logical instructions in the original setup and reset bodies.
    need(a.gp==b.gp && (a.eflags&~0x10u)==(b.eflags&~0x10u) && a.xmm==b.xmm &&
         a.floating_point->mxcsr==b.floating_point->mxcsr && a.x87_status==b.x87_status &&
         a.floating_point->x87_control_word==b.floating_point->x87_control_word &&
         a.x87_depth==b.x87_depth && a.x87[0]==b.x87[0],"Final or fault ABI differs");
}

void compare_camera_clear(std::uint32_t site,unsigned row,Policy policy,bool eligible=true) {
    constexpr std::uint32_t bank_base=0x600ec000u;
    constexpr std::size_t bank_size=0x4000u;
    SourceRuntimeMemory bank;
    bank.mount(bank_base,std::vector<std::byte>(bank_size,std::byte{0x76}),
        SourceRuntimeMemory::Access::ReadWrite,"original camera caller stack");
    constexpr std::array args{0x60300000u,0x01001230u,root+0x2f00u,camera,root+0x2900u};
    for(unsigned n=0;n<args.size();++n)put(bank,root+n*4u,args[n]);
    need(Scope::owns_camera_root(bank,root),"Original camera caller frame refused");
    put(bank,root+12u,camera+4u);
    need(!Scope::owns_camera_root(bank,root),"Mismatched camera root output admitted");
    put(bank,root+12u,camera);

    auto raw=bank.view(bank_base,bank_size);
    std::array<std::byte,bank_size> expected;
    std::memcpy(expected.data(),raw.data(),raw.size());
    const auto address=camera+row*camera_bytes;
    std::uint32_t cursor=site;
    SourcePhysicsContactRuntimeServices services;
    services.instruction=[&](auto pc){cursor=pc;};
    services.instruction_cursor={&cursor,nullptr,nullptr,service_sites,
        std::this_thread::get_id(),&services.instruction.target_type(),true,true};
    bool observed=false;
    SourcePhysicsContactRecordObserver observer;
    if(policy==Policy::StoreObserver)observer=[&](const auto&){observed=true;};
    const int owner{};
    if(policy==Policy::MemoryObserver)source_runtime_register_write_observer(bank,&owner,[&](auto,auto){observed=true;});
    if(policy==Policy::GuardFault)source_runtime_register_write_guard(bank,&owner,[&](auto,auto){observed=true;throw Fault{};});
    SourceRuntimeWriteSerial serial(bank,SourceRuntimeWriteSerial::Visibility::CallBoundary);
    State state{bank,observer,services,SourcePhysicsContactImage::TitleUpdate15};
    SourcePhysicsContactRuntimeAbi abi{};
    abi.gp={0u,camera_words,0x1234u,0x55u,root-(policy==Policy::WrongFrame?0x14cu:0x148u),0x77u,0x88u,address};
    abi.eflags=policy==Policy::Backward?0xed7u:0xad7u;
    abi.floating_point=SourcePhysicsFactoryFloatingPoint{0x37fu,0x1f80u};
    state.load(abi);
    const auto before=state.save();
    const bool admit=eligible && policy==Policy::Ordinary && !reference();
    {
        std::optional<Scope> scope;
        if(!reference())scope.emplace(bank,serial,services,root,Scope::Root::Camera);
        need(clear_camera(state,site)==admit,"Camera REP admission differs");
    }
    if(policy==Policy::MemoryObserver)source_runtime_unregister_write_observer(bank,&owner);
    if(policy==Policy::GuardFault)source_runtime_unregister_write_guard(bank,&owner);
    need(!Scope::current(bank,services) && !observed && cursor==site,"Camera REP scope or observer differs");
    auto gp=before.gp;
    if(admit) {
        auto *destination=expected.data()+(address-bank_base);
        auto *start=destination;
        std::uint64_t count=camera_words;
        asm volatile("cld; rep stosl":"+D"(destination),"+c"(count):"a"(0u):"memory","cc");
        gp[7]+=std::uint32_t(destination-start);
        gp[1]=std::uint32_t(count);
    }
    const auto after=state.save();
    need(serial.load()==(admit?camera_words:0u),"Camera REP serial differs");
    need(std::memcmp(bank.view(bank_base,bank_size).data(),expected.data(),bank_size)==0,"Camera REP full bank differs");
    need(after.gp==gp && after.eflags==before.eflags && after.xmm==before.xmm &&
         after.x87_status==before.x87_status && after.floating_point->mxcsr==before.floating_point->mxcsr,
         "Camera REP publication differs");
}
// Compare the exact 2/1 private shadow caller through the 135690 return.
namespace setup {
using Word=std::uint32_t;
using Services=SourcePhysicsContactRuntimeServices;
enum class Case { Normal, Crossing, MissingTag, MissingOne, MissingSource, ShortBuffer, Sentinel, ChildThrow,
    Plane, DifferentFlags, Reversed, Overlap, Same, OverlapStack, OverlapView, OverlapOrigin, NonCanonical,
    AnchorStack, AnchorHeader, AnchorState, AnchorCamera, Guard, MemoryObserver, StoreObserver, StoreFault, Mutate,
    FineSerial, Hook, Captured, Tape, WrongRoot, DifferentServices, NoOwner, NoScope, X87, Tracing, Rebound,
    OtherCursor, ServiceSite, Foreign };
struct Result {
    Outcome output;
    std::vector<Word> dirty;
    unsigned dispatched{},children{},callbacks{};
    std::string error;
};
struct TestState : State {
    using physics_world_runtime_detail::WorldState::WorldState;
    Result *seen{};
    Case policy{};
};
void setup_service(TestState &s,Word target,Word site) {
    need(target==0x11e600 && site==0x135784,"wrong view service");
    ++s.seen->children;
    s.gp[0]=0x5192u;
    s.flags.logic(0,4);
    if(s.policy==Case::ChildThrow)throw Fault{};
    s.gp[4]+=4;
}
struct Child {
    void operator()(TestState& s,Word target,Word site)const {
        need(target==0x135690 && site==0x134c39,"wrong view child");
        ++s.seen->dispatched;
        const auto run=[](TestState&v,Word t,Word p,auto&){setup_service(v,t,p);};
        need(native_view_setup_detail::bridge(s,run),"view setup child refused");
    }
};
struct Owner {
    const void* token;
    void operator()(SourcePhysicsContactMemory&,const SourcePhysicsContactRuntimeCall&,
                   SourcePhysicsContactRuntimeAbi&,const SourcePhysicsContactRecordObserver&)const {throw Fault{};}
    static bool matches(const Services::RequiredOwner& f,const void *key)noexcept {
        const auto *owner=f.target<Owner>();
        return owner && owner->token==key;
    }
};
struct StepHook {void operator()(TestState &s,Word)const{++s.seen->callbacks;}};
struct Watch {
    Word at{};
    bool anchors(Word p,std::size_t n)const noexcept {return at>=p && at-p<n;}
};
constexpr Word tag_address=0x474c24u,limit_address=0x46a0e4u;
constexpr Word sp=0x600efce0u;
void contents(SourceRuntimeMemory &bank,Case policy,Word s,Word dest,Word threshold,Word limit,Word cluster) {
    using enum Case;
    const auto f=s+32u;
    put(bank,secondary_view,dest);
    if(policy!=MissingTag)put(bank,tag_address,0xc001u,2);
    if(policy!=MissingOne)put(bank,limit_address,limit);
    const std::array args{0x60300000u,policy==DifferentFlags?0x100u:0u,f,f+448u,
        threshold,0x556e18u,0u,cluster};
    for(unsigned i=0;i<args.size();i++)put(bank,s+i*4u,args[i]);
    for(unsigned i=0;i<115;i++)if(policy!=MissingSource || i!=101)
        put(bank,f+i*4u,0xfaabbaadu+i*0x12345u);
}
Result run(Case c,Word i,bool grouped) {
    using enum Case;
    Result out{};
    SourceRuntimeMemory bank;
    constexpr auto rw=SourceRuntimeMemory::Access::ReadWrite;
    const Word s=c==Crossing?0x600ef018u:sp;
    const Word f=s+32u;
    constexpr Word base=0x600ee000u;
    const auto dest=c==Crossing?0x55dffcu:c==ShortBuffer?0x55dff0u:
        c==Overlap?f:c==Same?f-4u:c==OverlapStack?s-72u:c==OverlapView?secondary_view+4u:
        c==OverlapOrigin?f+448u:0x55d000u;
    bank.mount(view_bank,std::vector<std::byte>(c==ShortBuffer?0x6000:0x8000,std::byte{0x59}),rw,"shadow view");
    if(c==MissingSource) {
        bank.mount(base,std::vector<std::byte>(f+404u-base,std::byte{0x5a}),rw,"camera prefix");
        bank.mount(f+408u,std::vector<std::byte>(0x1000,std::byte{0x5a}),rw,"camera end");
    } else bank.mount(base,std::vector<std::byte>(0x4000,std::byte{0x5a}),rw,"camera");
    if(c!=MissingTag)bank.mount(tag_address,std::vector<std::byte>(2),rw,"tag");
    if(c!=MissingOne)bank.mount(limit_address,std::vector<std::byte>(4),rw,"unit");
    const Word cluster=(c==Sentinel||c==ChildThrow)?0xffffffffu:c==NonCanonical?0x11221234u:
        Word(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(i*32771u+0x7654u))));
    constexpr std::array patterns{0x3f000000u,0x3f800000u,0x40000000u,0x7f800001u,0xffc00123u,1u,0x80000001u,
        0x7f800000u,0xff800000u,0u,0x80000000u,0x3f7fffffu,0x3f800001u};
    const auto threshold=patterns[i%patterns.size()], limit=patterns[(i/13+1)%patterns.size()];
    contents(bank,c,s,dest,threshold,limit,cluster);
    Word pc{};
    bool tracing=c==Tracing;
    auto sites=service_sites;
    Services service;
    service.instruction=[&](Word p){pc=p;};
    service.instruction_cursor={&pc,&tracing,nullptr,sites,std::this_thread::get_id(),
        &service.instruction.target_type(),true,true};
    if(c!=NoOwner){
        service.required_owner=Owner{&bank};
        service.required_owner_policy={&service.required_owner.target_type(),std::this_thread::get_id(),&bank,&Owner::matches};
    }
    SourcePhysicsContactRecordObserver observe;
    if(c==StoreObserver || c==StoreFault || c==Mutate)observe=[&](const auto &e){
        out.output.observed.push_back({e.instruction,e.address,Word(e.written.size())});
        if(c==StoreFault && out.output.observed.size()==i)throw Fault{};
        if(c==Mutate && e.instruction==0x134c02)put(bank,s+28u,0xffffffffu);
    };
    TestState state{bank,observe,service,SourcePhysicsContactImage::TitleUpdate15};
    state.policy=c;
    state.seen=&out;
    if(c==Rebound)service.required_owner=Owner{nullptr};
    if(c==OtherCursor)service.instruction=[&](Word p){pc=p;};
    if(c==ServiceSite)sites[2]=0x135768;
    if(c==Foreign)service.required_owner_policy.executor={};
    SourcePhysicsContactRuntimeAbi a{};
    a.gp={2u,1u,(f&0xffffff00u)|(c==Plane?1u:0u),0x3456789au,s,0x7890u,0xaaffu,0x88332211u};
    a.eflags=(c==Reversed?0x602u:0x202u)|(i&0x8d5u);
    a.floating_point=SourcePhysicsFactoryFloatingPoint{0x37fu,0x1f80u|((i/7)%4)<<13|
        (i&1?0x40u:0u)|(i&2?0x8000u:0u)|((i>>5)&0x3fu)};
    if(c==X87) {a.x87_depth=1;a.x87[0]=3.5L;}
    for(auto &r:a.xmm)r={i,0x7f800001,0x98765432u,0x80320001u};
    state.load(a);
    Watch watch{c==AnchorStack?s-4u:c==AnchorHeader?secondary_view+11u:c==AnchorState?secondary_view+0x2ac8u:
        c==AnchorCamera?dest+447u:0u};
    source_runtime_register_write_observer(bank,&watch,[&](Word p,std::size_t n){
        if(watch.anchors(p,n))out.output.observed.push_back({pc,p,Word(n)});});
    unsigned steps{};
    if(c==Guard)source_runtime_register_write_guard(bank,&steps,[&](Word p,std::size_t n){
        out.output.observed.push_back({pc,p,Word(n)});if(++steps==i)throw Fault{};});
    if(c==MemoryObserver)source_runtime_register_write_observer(bank,&steps,[&](Word p,std::size_t n){
        out.output.observed.push_back({pc,p,Word(n)});});
    SourceRuntimeWriteSerial serial(bank,SourceRuntimeWriteSerial::Visibility::CallBoundary);
    SourceRuntimeWriteSerial second(bank,c==FineSerial?SourceRuntimeWriteSerial::Visibility::EveryStore:
        SourceRuntimeWriteSerial::Visibility::CallBoundary);
    detail::SourceRuntimeDirtyPages dirty(bank);
    SourceExecutionInputs tape;
    std::optional<SourceExecutionInputBinding> binding;
    if(c==Tape)binding.emplace(bank,tape);
    {
        std::optional<Scope> scope;
        const auto clone=service;
        if(grouped && !reference() && c!=NoScope)
            scope.emplace(bank,serial,c==DifferentServices?clone:service,c==WrongRoot?s+4u:s,watch);
        try {
            if(c>=Tracing) {
                need(!native_light_visibility_detail::admitted(state,0x134c00,0x134cf0) &&
                     !Scope::shadow_setup(state),"view accepted a changed service");
            } else {
                Child child;
                if(c==Hook) {
                    StepHook hook;
                    native_light_view_detail::Adapter owner(state,child,hook);
                    owner.prepare_view();
                } else if(c==Captured) {
                    native_light_visibility_detail::Noop hook;
                    auto callback=[&](auto &v,auto target,auto site){++out.callbacks;child(v,target,site);};
                    native_light_view_detail::Adapter owner(state,callback,hook);
                    owner.prepare_view();
                } else {
                    native_light_visibility_detail::Noop hook;
                    native_light_view_detail::Adapter owner(state,child,hook);
                    owner.prepare_view();
                }
            }
        } catch(const Fault &){out.output.fault=true;}
        catch(const std::exception &e){out.output.fault=true;out.error=e.what();}
    }
    need(!Scope::current(bank,service),"view setup leaked its scope");
    out.output.abi=state.save();
    out.output.pc=pc;
    out.output.write_count=serial.load();
    need(second.load()==out.output.write_count,"view subscriber mismatch");
    dirty.drain([&](Word page){out.dirty.push_back(page);});
    binding.reset();tape.finish();
    if(c==Guard)source_runtime_unregister_write_guard(bank,&steps);
    if(c==MemoryObserver)source_runtime_unregister_write_observer(bank,&steps);
    source_runtime_unregister_write_observer(bank,&watch);
    out.output.bank=bank.checkpoint();
    return out;
}
bool equal(const Result&a,const Result&b) {
    const auto &x=a.output,&y=b.output;
    const auto &u=x.abi,&v=y.abi;
    return x.pc==y.pc && x.write_count==y.write_count && x.fault==y.fault && x.bank==y.bank &&
        a.callbacks==b.callbacks &&
        x.observed==y.observed && a.dirty==b.dirty && a.error==b.error && a.children==b.children &&
        u.gp==v.gp && u.eflags==v.eflags && u.xmm==v.xmm && u.x87_depth==v.x87_depth &&
        u.x87_status==v.x87_status && u.x87[0]==v.x87[0] &&
        u.floating_point->mxcsr==v.floating_point->mxcsr &&
        u.floating_point->x87_control_word==v.floating_point->x87_control_word;
}
void compare() {
    using enum Case;
    unsigned total{},direct{};
    const bool enabled=!reference() && !reference_shadow_setup() &&
        !native_mopp_ray_caller_detail::reference_words() && !native_raw_x87_detail::scoped_access_reference();
    for(unsigned index=0;index<=unsigned(Foreign);++index) {
        const auto c=Case(index);
        const bool interrupted=c==Guard || c==StoreFault;
        const unsigned count=c==Normal?256u:c==Crossing?32u:interrupted?157u:1u;
        for(Word n=0;n<count;++n) {
            const auto seed=interrupted?n+1:n;
            const auto prior=run(c,seed,false),actual=run(c,seed,true);
            ++total;
            need(equal(prior,actual),"shadow view CPU, callback, dirty page, serial or storage mismatch");
            const auto &o=actual.output;
            if(c==Normal || c==Crossing) {
                need(!o.fault && o.write_count==157 && !actual.children && prior.dispatched==1 &&
                     actual.dispatched==unsigned(!enabled),"shadow setup admission or count differs");
                direct+=!actual.dispatched;
            } else if(c<Tracing && !o.fault)need(actual.dispatched==1,"ambiguous shadow view skipped its child");
            if(interrupted)
                need(o.fault && o.observed.size()==seed && o.write_count==seed-unsigned(c==Guard),
                     "shadow setup lost the failed access prefix");
            if(c==Sentinel || c==ChildThrow || c==Mutate)
                need(actual.children==1 && o.fault==(c==ChildThrow),"shadow setup suppressed 11E600");
            if(c==Hook || c==Captured)need(actual.callbacks,"shadow setup suppressed caller callbacks");
            if(c==MissingTag || c==MissingOne || c==MissingSource || c==ShortBuffer)
                need(o.fault && o.write_count<157,"missing shadow fields did not stop at the source fault");
        }
    }
    std::cout<<total<<" shadow view setup comparisons passed ("<<direct<<" direct)\n";
}
} // namespace setup

enum class FrustumCase { Ordinary, Empty, Rejected, Sky, OtherMode, ForeignOutput, ForeignCaller,
    WrongRoot, AnchorStack, AnchorOutput, Observer, Guard, StoreObserver, NoScope };

template<class View,class Check>
struct CheckFrustumBoundary final:View {
    Check check;
    void begin(){View::begin();check();}
};

Outcome shadow_frustum(FrustumCase policy,bool grouped){
    namespace geometry=native_geometry_visibility_detail;
    SourceRuntimeMemory bank;
    using Access=SourceRuntimeMemory::Access;
    bank.mount(root-0x1000u,std::vector<std::byte>(0x2000,std::byte{0x5a}),Access::ReadWrite,"shadow stack");
    bank.mount(view_bank,std::vector<std::byte>(0x6000),Access::ReadWrite,"secondary view and frustum");
    constexpr auto base=root-0xa4u,center=root+0x500u;
    constexpr auto radius=0x3f800000u;
    const std::array args{policy==FrustumCase::ForeignCaller?0x1371b0u:0x135c07u,radius,0u,0x12340001u,
        0xfffe0000u,policy==FrustumCase::Sky?0x401u:0x700u,
        policy==FrustumCase::ForeignOutput?base+0x37u:base+0x36u,base+0x40u,base+0x38u};
    for(unsigned n=0;n<args.size();++n)put(bank,base+4*n,args[n]);
    put(bank,base+0x48u,0x134e2fu);
    put(bank,secondary_view,camera_buffer);
    put(bank,secondary_view+0x2a78u,2u);
    put(bank,secondary_view+0x2a7cu,policy==FrustumCase::OtherMode?2u:0u);
    put(bank,camera_buffer,policy==FrustumCase::Empty?0u:1u,2u);
    put(bank,camera_buffer+0xa70u,1u,2u);
    constexpr auto frustum=camera_buffer+0x1974u;
    for(unsigned n=0;n<3;++n){
        put(bank,center+4u*n,policy==FrustumCase::Rejected?0x41800000u:0u);
        put(bank,frustum+0x60u+8u*n,0xc1000000u);
        put(bank,frustum+0x64u+8u*n,0x41000000u);
    }
    for(unsigned n=0;n<6;++n)put(bank,frustum+0x84u+16u*n,0x41000000u);
    SourcePhysicsWorldRuntimeAbi abi{};
    abi.gp={secondary_view,center,0x12340001u,center,base,args[5],radius,secondary_view};
    abi.floating_point=SourcePhysicsFactoryFloatingPoint{0x37fu,0x1f80u};
    for(auto &lane:abi.xmm[7])lane=0x7fc00001u;
    abi.eflags=0xad7u;
    std::uint32_t pc{};
    SourcePhysicsContactRuntimeServices services;
    services.instruction=[&](auto address){pc=address;};
    services.instruction_cursor={&pc,nullptr,nullptr,service_sites,
        std::this_thread::get_id(),&services.instruction.target_type(),true,true};
    std::vector<std::array<std::uint32_t,3>> observed;
    SourcePhysicsContactRecordObserver observer;
    struct Watch{
        std::uint32_t word{};
        bool anchors(std::uint32_t p,std::size_t n)const noexcept{return word>=p && word-p<n;}
    } watch{policy==FrustumCase::AnchorStack?base-4u:policy==FrustumCase::AnchorOutput?base+0x38u:0u};
    source_runtime_register_write_observer(bank,&watch,[&](auto p,auto n){
        if(watch.anchors(p,n))observed.push_back({pc,p,std::uint32_t(n)});
    });
    const int owner{};
    if(policy==FrustumCase::Observer)
        source_runtime_register_write_observer(bank,&owner,[&](auto p,auto n){
            observed.push_back({pc,p,std::uint32_t(n)});
        });
    if(policy==FrustumCase::StoreObserver)
        observer=[&](const auto &event){
            observed.push_back({event.instruction,event.address,std::uint32_t(event.written.size())});
        };
    if(policy==FrustumCase::Guard)
        source_runtime_register_write_guard(bank,&owner,[&](auto at,auto bytes){
            if(at<=base+0x38u && base+0x38u-at<bytes)throw Fault{};
        });
    SourceRuntimeWriteSerial serial(bank,SourceRuntimeWriteSerial::Visibility::CallBoundary);
    State state{bank,observer,services,SourcePhysicsContactImage::TitleUpdate15};
    state.load(abi);
    bool fault=false;
    {
        std::optional<Scope> scope;
        if(grouped && !reference() && policy!=FrustumCase::NoScope)
            scope.emplace(bank,serial,services,policy==FrustumCase::WrongRoot?root+4u:root,watch);
        const auto child=[](State &s,geometry::Child which,auto &before){
            need(which==geometry::Child::frustum &&
                 native_cluster_frustum_abi_detail::bridge_with(s,[](State &v,auto &hook){
                     need(native_sphere_frustum_abi_detail::bridge(v,hook),"Real sphere child refused");
                 },before),"Real frustum child refused");
        };
        try{
            native_raw_x87_detail::Scope fp(state);
            geometry::Noop before;
            geometry::View view(state,child,before,fp,true,grouped && !observer);
            // Compare the actual controller as well as the physical call
            // boundary. The ordered prefix stops after the three byte stores.
            const auto boundary=[&]{
                const bool admitted=grouped && !reference() &&
                    !std::getenv("HALO2_REFERENCE_SHADOW_FRUSTUM_ARGUMENTS") &&
                    !native_raw_x87_detail::scoped_access_reference() &&
                    (policy==FrustumCase::Ordinary||policy==FrustumCase::Empty||policy==FrustumCase::Rejected);
                if(admitted){
                    const std::array pushed{0x1359b6u,center,base+0x36u,secondary_view,
                        radius,args[5],center};
                    const std::array registers{0u,center,base+0x38u,center|1u,base-28u,base+0x36u,
                        secondary_view,camera_buffer};
                    const std::array xmm7{radius,0u,0u,0u};
                    need(pc==0x1359b1u && serial.load()==10u && state.gp==registers &&
                         !std::memcmp(&state.xmm[7],xmm7.data(),16u) && state.flags.zf &&
                         !state.flags.cf && state.flags.pf && !state.flags.sf && !state.flags.of,
                         "Frustum call ABI differs");
                    need(!std::memcmp(bank.view(base-28u,28u).data(),pushed.data(),28u),
                         "Frustum pushed words differ");
                }else need(pc==0x135987u && state.gp[4]==base-12u && serial.load()==6u,
                           "Foreign frustum frame grouped");
            };
            CheckFrustumBoundary<decltype(view),decltype(boundary)> checked{view,boundary};
            geometry::admit(checked);
        }catch(const Fault&){fault=true;}
    }
    if(policy==FrustumCase::Guard)source_runtime_unregister_write_guard(bank,&owner);
    if(policy==FrustumCase::Observer)source_runtime_unregister_write_observer(bank,&owner);
    source_runtime_unregister_write_observer(bank,&watch);
    return {state.save(),bank.checkpoint(),std::move(observed),serial.load(),pc,fault};
}

void compare_shadow_frustums(){
    for(auto policy:{FrustumCase::Ordinary,FrustumCase::Empty,FrustumCase::Rejected,FrustumCase::Sky,
        FrustumCase::OtherMode,FrustumCase::ForeignOutput,FrustumCase::ForeignCaller,FrustumCase::WrongRoot,
        FrustumCase::AnchorStack,FrustumCase::AnchorOutput,FrustumCase::Observer,FrustumCase::Guard,
        FrustumCase::StoreObserver,FrustumCase::NoScope}){
        const auto expected=shadow_frustum(policy,false);
        const auto actual=shadow_frustum(policy,true);
        const auto &a=actual.abi,&b=expected.abi;
        need(actual.fault==expected.fault && actual.fault==(policy==FrustumCase::Guard) &&
             actual.pc==expected.pc && actual.observed==expected.observed &&
             actual.bank==expected.bank && actual.write_count==expected.write_count &&
             a.gp==b.gp && a.eflags==b.eflags && a.xmm==b.xmm && a.x87_status==b.x87_status &&
             a.floating_point->mxcsr==b.floating_point->mxcsr,"Shadow frustum effects differ");
    }
    std::cout<<"14 shadow frustum comparisons passed\n";
}

// Compare the retained 135B60 prefix with a scalar view through the real
// 135970 call boundary, including paths that stop partway through the frame.
enum class SaveCase { Ordinary,Alternate,RowAlias,RadiusAlias,OwnerAlias,CursorAlias,
    Stamped,MissingStamp,MissingPool,MissingOwner,MissingSphere,Split,Anchor,GuardSecond,GuardThird,
    MemoryObserver,StoreObserver,EveryStore,Trace,Hook,OtherCaller,Nested,NoScope,Nonempty };

Outcome shadow_saves(SaveCase policy,bool grouped) {
    namespace admission=native_object_admission_detail;
    using C=SaveCase;
    using Access=SourceRuntimeMemory::Access;
    constexpr auto sp=root-0x80u,handle=0x98760001u,start=root-0x100u;
    constexpr auto flags=0xad7u,normal=0x3f800000u,aliased=0x80000000u;
    SourceRuntimeMemory bank;
    auto backing=std::make_shared<std::array<std::uint32_t,128>>();
    backing->fill(0x5a5a5a5au);
    auto bytes=std::as_writable_bytes(std::span(*backing));
    if(policy==C::Split){
        bank.mount(start,bytes.first(sp+8u-start),Access::ReadWrite,"lower stack");
        bank.mount(sp+8u,bytes.subspan(sp+8u-start),Access::ReadWrite,"upper stack");
    }else bank.mount(start,std::make_shared<SourceRuntimeMemoryBacking>(backing,bytes),Access::ReadWrite,"stack");
    bank.mount(view_bank,std::vector<std::byte>(0x6000),Access::ReadWrite,"shadow object");
    bank.mount(0x4eabccu,std::vector<std::byte>(policy==C::MissingStamp?4u:12u),Access::ReadWrite,"epoch");
    put(bank,0x4eabccu,1u);
    if(policy==C::Stamped)put(bank,0x4eabd4u,1u);
    if(policy!=C::MissingPool){
        bank.mount(0x4ecbd0u,std::vector<std::byte>(4),Access::ReadWrite,"pool");
        put(bank,0x4ecbd0u,view_bank);
    }
    const auto mode=policy==C::Alternate?1u:0u;
    const auto data=policy==C::RadiusAlias?sp-0x3cu:policy==C::MissingSphere?0x55550000u:view_bank+0x400u;
    const auto auxiliary=policy==C::OwnerAlias?sp+0x20u-0x14u:policy==C::MissingOwner?0x55560000u:
        mode?view_bank+0x600u:0u;
    put(bank,view_bank+0x44u,policy==C::RowAlias?sp-20u:view_bank+0x200u);
    put(bank,view_bank+0x214u,data);
    put(bank,secondary_view+0x2ad0u,auxiliary);
    put(bank,secondary_view+0x2a78u,mode);
    if(mode)put(bank,auxiliary+0x14u,0x9761u);
    if(policy!=C::MissingSphere)put(bank,data+(mode?0x5cu:0x3cu),normal);
    const std::array args{policy==C::OtherCaller?0x134e31u:mode?0x134ee5u:0x134e2fu,handle,4u,0x789abc01u,0u};
    for(unsigned n=0;n<args.size();++n)put(bank,sp+36u+4u*n,args[n]);

    std::uint32_t position{};
    auto &pc=policy==C::CursorAlias?(*backing)[(sp+48u-start)/4u]:position;
    bool tracing=policy==C::Trace;
    SourcePhysicsContactRuntimeServices services;
    services.instruction=[&](auto address){pc=address;};
    services.instruction_cursor={&pc,&tracing,nullptr,service_sites,
        std::this_thread::get_id(),&services.instruction.target_type(),true,true};
    std::vector<std::array<std::uint32_t,3>> observed;
    const auto note=[&](auto p,auto n){observed.push_back({pc,p,std::uint32_t(n)});};
    struct Watch {
        std::uint32_t word{};
        bool anchors(std::uint32_t p,std::size_t n) const noexcept{return word>=p && word-p<n;}
    } watch{policy==C::Anchor?sp+8u:0u};
    source_runtime_register_write_observer(bank,&watch,[&](auto p,auto n){
        if(watch.anchors(p,n))note(p,n);
    });
    const int owner{};
    const bool guarded=policy==C::GuardSecond || policy==C::GuardThird;
    if(guarded)source_runtime_register_write_guard(bank,&owner,[&](auto p,auto n){
        const auto hit=sp+(policy==C::GuardSecond?8u:4u);
        if(p<=hit && hit-p<n)throw Fault{};
    });
    if(policy==C::MemoryObserver)source_runtime_register_write_observer(bank,&owner,note);
    SourcePhysicsContactRecordObserver observer;
    if(policy==C::StoreObserver)observer=[&](const auto &event){
        observed.push_back({event.instruction,event.address,std::uint32_t(event.written.size())});
    };
    SourceRuntimeWriteSerial serial(bank,SourceRuntimeWriteSerial::Visibility::CallBoundary);
    std::optional<SourceRuntimeWriteSerial> every;
    if(policy==C::EveryStore)every.emplace(bank);
    State state{bank,observer,services,SourcePhysicsContactImage::TitleUpdate15};
    SourcePhysicsContactRuntimeAbi abi{};
    abi.gp={secondary_view,31u,32u,33u,sp+36u,35u,36u,policy==C::RowAlias?data:aliased};
    abi.eflags=flags;
    abi.floating_point=SourcePhysicsFactoryFloatingPoint{0x37fu,0x1f80u};
    if(policy==C::Nonempty){abi.x87_depth=1;abi.x87[0]=0.75L;}
    abi.xmm[0].fill(0x7fc00001u);
    state.load(abi);
    bool fault=false;
    unsigned calls{};
    {
        std::optional<Scope> scope,nested;
        if(grouped && !reference() && policy!=C::NoScope){
            scope.emplace(bank,serial,services,root,watch);
            if(policy==C::Nested)nested.emplace(bank,serial,services,root+4u,watch);
        }
        const auto child=[&](State &s,admission::Child kind,auto&){
            SourceRuntimePolicyChange released(bank); // The window must already be closed.
            ++calls;
            const auto radius=policy==C::RadiusAlias?aliased:normal;
            const auto center=data+(mode?0x50u:0x30u);
            const std::array registers{secondary_view,center,handle,center,sp-36u,0u,radius,secondary_view};
            const std::array pushed{0x135c07u,radius,policy==C::OwnerAlias?data:mode?0x9761u:0u,
                handle,4u,0u,sp+18u,sp+28u,sp+20u};
            need(pc==0x135c02u && kind==admission::Child::geometry && serial.load()==18u &&
                 s.gp==registers && s.flags.zf==!mode &&
                 !std::memcmp(bank.view(sp-36u,36u).data(),pushed.data(),36u),
                 "Shadow save child boundary differs");
            s.gp[4]+=36u;
            s.gp[0]=1u;
        };
        const auto exercise=[&](auto before){
            native_raw_x87_detail::Scope fp(state);
            const bool eligible=admission::secondary_push_io<State,decltype(before)>(state);
            admission::View view(state,child,before,fp,false,eligible);
            const bool stamped=view.stamped();
            const bool joined=scope && eligible && !admission::reference_stack_io() &&
                !std::getenv("HALO2_REFERENCE_OBJECT_ADMISSION_SAVES") &&
                (policy==C::Ordinary || policy==C::Alternate || policy==C::RowAlias ||
                 policy==C::RadiusAlias || policy==C::OwnerAlias);
            need(stamped==(policy==C::Stamped) && pc==0x135b7au && state.gp[5]==handle &&
                 state.gp[4]==sp && serial.load()==(joined?18u:4u),"Shadow save prefix differs");
            if(!stamped){
                view.object();
                view.sphere();
                need(view.geometry(),"Shadow geometry did not return");
            }
        };
        try {
            if(policy==C::Hook)exercise([&](auto&,auto site){observed.push_back({site,0u,0u});});
            else exercise(admission::Noop{});
        } catch(const Fault&){fault=true;}
          catch(const std::out_of_range&){fault=true;}
    }
    const auto failed=policy==C::GuardSecond?0x135b6au:policy==C::GuardThird?0x135b6fu:
        policy==C::MissingStamp?0x135b7au:policy==C::MissingPool?0x135b8cu:
        policy==C::MissingOwner?0x135bb5u:policy==C::MissingSphere?0x135bc2u:0u;
    const auto prefix=policy==C::GuardSecond?1u:policy==C::GuardThird?2u:
        policy==C::MissingOwner || policy==C::MissingSphere?8u:4u;
    need(fault==bool(failed) && (!fault || (pc==failed && serial.load()==prefix)) &&
         calls==unsigned(!failed && policy!=C::Stamped),"Shadow save fault or dispatch differs");
    if(guarded)source_runtime_unregister_write_guard(bank,&owner);
    if(policy==C::MemoryObserver)source_runtime_unregister_write_observer(bank,&owner);
    source_runtime_unregister_write_observer(bank,&watch);
    return {state.save(),bank.checkpoint(),std::move(observed),serial.load(),pc,fault};
}

void compare_shadow_saves(){
    using C=SaveCase;
    constexpr std::array cases{C::Ordinary,C::Alternate,C::RowAlias,C::RadiusAlias,C::OwnerAlias,C::CursorAlias,
        C::Stamped,C::MissingStamp,C::MissingPool,C::MissingOwner,C::MissingSphere,C::Split,C::Anchor,
        C::GuardSecond,C::GuardThird,C::MemoryObserver,C::StoreObserver,C::EveryStore,C::Trace,C::Hook,
        C::OtherCaller,C::Nested,C::NoScope,C::Nonempty};
    for(const auto policy:cases){
        const auto expected=shadow_saves(policy,false);
        const auto actual=shadow_saves(policy,true);
        const auto &a=actual.abi,&b=expected.abi;
        need(actual.fault==expected.fault && actual.pc==expected.pc && actual.observed==expected.observed &&
             actual.bank==expected.bank && actual.write_count==expected.write_count && a.gp==b.gp &&
             a.eflags==b.eflags && a.xmm==b.xmm && a.x87_status==b.x87_status && a.x87_depth==b.x87_depth &&
             (!a.x87_depth || a.x87[0]==b.x87[0]) && a.floating_point->mxcsr==b.floating_point->mxcsr &&
             a.floating_point->x87_control_word==b.floating_point->x87_control_word,
             "Shadow object register saves differ from scalar execution");
    }
    std::cout<<cases.size()<<" shadow save comparisons passed\n";
}

enum class SphereCase { Ordinary, FullStackPage, OtherMode, Anchor, Guard, Observer, Nested, PartialStack,
    Rebound, Stamped, Forced, StackAlias, MissingOwner, OwnerAlias, FirstSphere, ProbeOverlap, EveryStore,
    SplitCall, AnchorCall, GuardFirst, GuardReturn, AuxiliaryCallAlias, WrongOwner, Unsealed, Nonempty };

struct ShadowCall {
    unsigned routed{};
    std::vector<std::uint32_t> dirty;
};

// The generated shadow unit uses a WorldState subclass for its MMX helpers.
// Exercise the same owner shape, including template admission at 134C00.
struct ShadowLiveState : physics_world_runtime_detail::WorldState {
    using physics_world_runtime_detail::WorldState::WorldState;
    std::array<std::uint64_t,8> partial_known{};
    std::uint8_t partial_valid{};
};

// Enter both real 135970 caller paths. Compare the complete retained memory,
// including inactive argument bytes and register saves left on the stack.
Outcome shadow_sphere(ShadowSphereCache::Caller caller,const ShadowSphereCache::Key& key,
        SphereCase policy,ShadowSphereCache *cache,bool whole=false,ShadowCall *offer=nullptr) {
    using State=ShadowLiveState;
    using Access=SourceRuntimeMemory::Access;
    namespace geometry=native_geometry_visibility_detail;
    namespace admission=native_object_admission_detail;
    namespace bsp=native_bsp_admission_detail;
    const bool object=caller==ShadowSphereCache::Caller::Object;
    const bool rebound=policy==SphereCase::Rebound;
    const auto stack=root-(object?0x80u:0x60u);
    const auto data=policy==SphereCase::StackAlias?stack-0x50u:view_bank+(rebound?0x700u:0x400u);
    const auto handle=rebound?0x99880001u:0x98760001u,center=data+(object?0x50u:0x3cu);
    const auto output=stack+(object?0x14u:0x11u);
    SourceRuntimeMemory bank;
    const auto start=root-0x100u;
    const auto split=policy==SphereCase::PartialStack?stack-44u:
                     policy==SphereCase::SplitCall?stack+44u:root+0x100u;
    if(policy==SphereCase::FullStackPage)
        bank.mount(root-0x1000u,std::vector<std::byte>(0x2000u,std::byte{0x5a}),Access::ReadWrite,"stack pages");
    else bank.mount(start,std::vector<std::byte>(split-start,std::byte{0x5a}),Access::ReadWrite,"stack");
    if(split<root+0x100u)
        bank.mount(split,std::vector<std::byte>(root+0x100u-split,std::byte{0x5a}),Access::ReadWrite,"upper stack");
    bank.mount(view_bank,std::vector<std::byte>(0x6000),Access::ReadWrite,"receiver");
    bank.mount(0x4eabccu,std::vector<std::byte>(12u),Access::ReadWrite,"epoch");
    bank.mount(0x4ecbd0u,std::vector<std::byte>(4),Access::ReadWrite,"pool");
    put(bank,0x4eabccu,rebound?7u:1u);
    if(policy==SphereCase::Stamped || rebound)put(bank,0x4eabd4u,1u);
    put(bank,0x4ecbd0u,view_bank);
    put(bank,view_bank+0x44u,view_bank+0x200u);
    put(bank,view_bank+0x214u,data);
    put(bank,secondary_view+0x2a78u,policy==SphereCase::FirstSphere?0u:2u);
    if(policy==SphereCase::Forced)put(bank,secondary_view+0x2a60u,0x80u);
    if(policy==SphereCase::MissingOwner)put(bank,secondary_view+0x2ad0u,0x7f000000u);
    if(policy==SphereCase::OwnerAlias)put(bank,secondary_view+0x2ad0u,stack-0x14u);
    if(policy==SphereCase::AuxiliaryCallAlias)put(bank,secondary_view+0x2ad0u,stack+40u-0x14u);
    if(rebound) {
        put(bank,data+6u,1u,1u);
        put(bank,secondary_view+0x2ad0u,view_bank+0x900u);
        put(bank,view_bank+0x914u,0x76543210u);
    }
    put(bank,secondary_view+0x2a7cu,policy==SphereCase::OtherMode?2u:1u);
    for(unsigned n=0;n<4;++n) {
        put(bank,center+n*4u,key.sphere[n]);
        put(bank,secondary_view+0x2a68u+n*4u,key.volume[n]);
    }
    SourcePhysicsContactRuntimeAbi abi{};
    if(object) {
        if(whole) {
            // Let a moving volume cross into the real positive path, through
            // x87 containment, four-stream queue append and frame stamp.
            constexpr auto queue=view_bank+0x1000u;
            put(bank,secondary_view+0x14u,queue);
            put(bank,queue,4u);
            for(unsigned n=0;n<4;++n)put(bank,queue+8u+4u*n,queue+0x40u*(n+1u));
            if(policy==SphereCase::Stamped) {
                put(bank,queue+4u,1u,2u);
                put(bank,queue+0x40u,0x800u,2u);
                put(bank,queue+0x80u,handle);
            }
        }
        const std::array args{rebound?0x134ee5u:0x134e2fu,handle,rebound?6u:4u,0x789abc01u,0u};
        if(!offer)for(unsigned n=0;n<args.size();++n)put(bank,stack+36u+4u*n,args[n]);
        abi.gp={secondary_view,31u,32u,rebound?0xdeadbeefu:33u,stack+36u,35u,36u,37u};
        if(offer) {
            abi.gp[0]=0x91234567u;
            abi.gp[4]+=20u;
            if(policy==SphereCase::Nonempty){abi.x87_depth=1;abi.x87[0]=0.625L;}
        }
    } else {
        put(bank,root-0x14u,0x134caau);
        put(bank,root-0x10u,secondary_view);
        put(bank,stack+0x14u,0x1234abcdu);
        abi.gp={123u,0u,handle,0x77u,root-0x14u,secondary_view,data,0x88u};
    }
    abi.eflags=0xad7u;
    abi.x87_status=0x21u;
    abi.floating_point=SourcePhysicsFactoryFloatingPoint{0x37fu,key.mxcsr};
    for(unsigned i=0;i<8;++i)abi.xmm[i].fill(0x7fc00001u+i);
    std::uint32_t pc{};
    SourcePhysicsContactRuntimeServices services;
    services.instruction=[&](auto address){pc=address;};
    services.instruction_cursor={&pc,nullptr,nullptr,service_sites,
        std::this_thread::get_id(),&services.instruction.target_type(),true,true};
    if(offer) {
        services.required_owner=setup::Owner{policy==SphereCase::WrongOwner?nullptr:&bank};
        services.required_owner_policy={&services.required_owner.target_type(),std::this_thread::get_id(),
                                        &bank,&setup::Owner::matches};
        if(policy!=SphereCase::Unsealed)PhysicsLiveWorldTu15::seal(services);
    }
    struct Watch {
        std::uint32_t word{};
        bool anchors(std::uint32_t p,std::size_t n) const noexcept{return word>=p && word-p<n;}
    } watch{policy==SphereCase::Anchor?output:policy==SphereCase::AnchorCall?stack+44u:0u};
    std::vector<std::array<std::uint32_t,3>> observed;
    source_runtime_register_write_observer(bank,&watch,[&](auto p,auto n){
        if(watch.anchors(p,n))observed.push_back({pc,p,std::uint32_t(n)});
    });
    const int owner{};
    const auto stop=policy==SphereCase::Guard?stack-48u:policy==SphereCase::GuardFirst?stack+52u:
                    policy==SphereCase::GuardReturn?stack+36u:0u;
    if(stop)source_runtime_register_write_guard(bank,&owner,[&](auto p,auto n){
        if(p<=stop && stop-p<n)throw Fault{};
    });
    SourcePhysicsContactRecordObserver observer;
    if(policy==SphereCase::Observer)observer=[&](const auto& event){
        observed.push_back({event.instruction,event.address,std::uint32_t(event.written.size())});
    };
    SourceRuntimeWriteSerial serial(bank,SourceRuntimeWriteSerial::Visibility::CallBoundary);
    State state{bank,observer,services,SourcePhysicsContactImage::TitleUpdate15};
    state.load(abi);
    bool fault=false;
    std::optional<detail::SourceRuntimeDirtyPages> call_pages;
    if(offer)call_pages.emplace(bank);
    try {
        std::optional<Scope> scope;
        if(!reference())scope.emplace(bank,serial,services,root+(policy==SphereCase::Nested?4u:0u),watch,cache);
        std::optional<native_raw_x87_detail::Scope<State>> fp;
        if(!offer)fp.emplace(state);
        const auto child=[](State& s,auto,auto& before){
            need(geometry::bridge(s,[](auto&&...){throw std::runtime_error("Unexpected sphere descendant");},before),
                "Shadow geometry child refused");
        };
        if(offer) {
            namespace cluster=native_cluster_contents_detail;
            std::optional<SourceRuntimeWriteSerial> individual;
            if(policy==SphereCase::EveryStore)individual.emplace(bank);
            cluster::Kept kept{};
            kept.view=secondary_view;kept.next=0xffff1234u;kept.inside_fog=0x789abc01u;
            auto route=[&](State& s,std::uint32_t target,std::uint32_t site,auto&) {
                ++offer->routed;
                need(target==0x135b60u && site==(rebound?0x134ee0u:0x134e2au) &&
                     s.gp[0]==secondary_view && s.gp[4]==stack+36u && serial.load()==5u,
                     "Shadow caller did not publish its own frame before the child");
                need(admission::bridge(s,child),"Shadow caller lost the real object admission");
            };
            cluster::Noop before;
            cluster::Adapter adapter{state,route,before};
            adapter.admit_object(rebound?cluster::Walk::other_next:cluster::Walk::collideable_next,
                                 {handle,rebound?6u:4u,kept.inside_fog,0u},kept);
            need(kept.view==secondary_view && kept.next==0xffff1234u && kept.inside_fog==0x789abc01u,
                 "Shadow caller lost its list or fog register");
        } else if(whole && (policy==SphereCase::StackAlias || policy==SphereCase::MissingOwner ||
                     policy==SphereCase::OwnerAlias || policy==SphereCase::FirstSphere ||
                     policy==SphereCase::ProbeOverlap || policy==SphereCase::EveryStore)) {
            std::optional<SourceRuntimeWriteSerial> individual;
            if(policy==SphereCase::EveryStore)individual.emplace(bank);
            detail::SourceRuntimeDirtyPages dirty(bank);
            const auto control=_mm_getcsr();
            need(!Scope::reuse_rejected_object(state) && state.gp==abi.gp && !serial.load() && !pc &&
                control==_mm_getcsr(),
                "Ineligible shadow object bypassed the parent");
            dirty.drain([](auto){throw std::runtime_error("Shadow parent dirtied a page before admission");});
        } else if(whole) {
            need(admission::bridge(state,child),"Shadow object parent refused");
            if(policy==SphereCase::Forced)
                need(!std::memcmp(bank.view(0x4eabd4u,4).data(),bank.view(0x4eabccu,4).data(),4u),
                    "Forced admission lost the current stamp");
        } else if(object) {
            admission::Noop before;
            admission::View view(state,child,before,*fp,true,admission::secondary_push_io<State,admission::Noop>(state));
            need(!view.stamped(),"Unexpected stamp");
            view.object();
            view.sphere();
            if(view.geometry() || view.forced())view.accept();
            view.override_sides();
        } else {
            bsp::Noop before;
            bsp::View view(state,child,before,*fp);
            state.gp[4]=stack;
            view.instance_visible();
        }
    } catch(const Fault&){fault=true;}
    if(offer)call_pages->drain([&](auto p){offer->dirty.push_back(p);});
    if(stop)source_runtime_unregister_write_guard(bank,&owner);
    source_runtime_unregister_write_observer(bank,&watch);
    return {state.save(),bank.checkpoint(),std::move(observed),serial.load(),pc,fault};
}

void compare_shadow_spheres() {
    using Caller=ShadowSphereCache::Caller;
    namespace admission=native_object_admission_detail;
    const ShadowSphereCache::Key base{{0x41000000u,0xc0000000u,0x00000000u,0x3f800000u},
                                      {0x3f000000u,0x3f800000u,0x3e800000u,0x3fa00000u},0x1f80u};
    unsigned comparisons{};
    for(const auto caller:{Caller::Object,Caller::Instance}) {
        ShadowSphereCache cache,parent;
        const auto check=[&](const auto& key,SphereCase policy=SphereCase::Ordinary,bool whole=false){
            const auto expected=shadow_sphere(caller,key,policy,nullptr,whole);
            const auto actual=shadow_sphere(caller,key,policy,whole?&parent:&cache,whole);
            const auto &a=actual.abi,&b=expected.abi;
            need(expected.fault==(policy==SphereCase::Guard) && actual.fault==expected.fault &&
                 actual.pc==expected.pc && actual.observed==expected.observed &&
                 actual.bank==expected.bank && actual.write_count==expected.write_count &&
                 a.gp==b.gp && a.eflags==b.eflags && a.xmm==b.xmm && a.x87_status==b.x87_status &&
                 a.x87_depth==b.x87_depth && a.floating_point->mxcsr==b.floating_point->mxcsr &&
                 a.floating_point->x87_control_word==b.floating_point->x87_control_word,
                 "Shadow sphere effects differ from the original native child");
            ++comparisons;
        };
        check(base);
        check(base);
        for(auto policy:{SphereCase::OtherMode,SphereCase::Anchor,SphereCase::Guard,
                SphereCase::Observer,SphereCase::Nested,SphereCase::PartialStack})check(base,policy);
        const auto& counts=cache.counts(caller);
        const bool enabled=!reference() && !ShadowSphereCache::reference() &&
            !native_raw_x87_detail::scoped_access_reference() &&
            (caller==Caller::Object?!native_object_admission_detail::reference_push_io() &&
                !native_object_admission_detail::reference_stack_io() &&
                !native_geometry_visibility_detail::reference_frustum_scope():
                !native_bsp_admission_detail::reference_callback_free_pushes() &&
                !std::getenv("HALO2_REFERENCE_BSP_INSTANCE_ARGUMENTS"));
        need(counts.rejected==(enabled?2u:0u) && counts.reused==unsigned(enabled) && !counts.overlapping,
             "Shadow sphere cold, repeat or policy refusal counts differ");
        const auto repeated=counts.reused;
        for(unsigned n=0;n<8u;++n) {
            auto changed=base;
            (n<4u?changed.sphere:changed.volume)[n%4u]^=1u;
            check(changed);
        }
        auto changed=base;
        changed.sphere[2]=0x80000000u;
        check(changed);
        changed=base;
        changed.mxcsr|=0x2001u;
        check(changed);
        need(counts.reused==repeated,"Center, radius, signed zero or MXCSR did not invalidate reuse");
        if(caller==Caller::Object) {
            const auto& returns=parent.counts(caller);
            check(base,SphereCase::Ordinary,true); // Cold offer, then two exact returns.
            for(auto policy:{SphereCase::Ordinary,SphereCase::Rebound,SphereCase::OtherMode,SphereCase::Stamped,
                    SphereCase::Forced,SphereCase::StackAlias,SphereCase::MissingOwner,SphereCase::OwnerAlias,
                    SphereCase::FirstSphere,SphereCase::Anchor,SphereCase::Guard,
                    SphereCase::Observer,SphereCase::Nested,SphereCase::PartialStack})check(base,policy,true);
            const bool child=enabled && !admission::reference_geometry_scope();
            const bool grouped=child && !admission::reference_queue_store_io() &&
                !std::getenv("HALO2_REFERENCE_OBJECT_ADMISSION_SAVES") && !std::getenv("HALO2_REFERENCE_SHADOW_OBJECT_RETURNS");
            const bool refresh=grouped && !ShadowSphereCache::reference_refresh();
            need(returns.object_exact==(grouped?2u:0u) && returns.object_refreshed==refresh &&
                returns.object_returns==returns.object_exact+refresh,"Whole shadow object reuse or refusal counts differ");
            const auto negative=[&](const ShadowSphereCache::Key& moving) {
                const auto before=returns;
                check(moving,SphereCase::Ordinary,true);
                need(returns.rejected==before.rejected+child && returns.reused==before.reused &&
                    returns.object_exact==before.object_exact && returns.object_returns==before.object_returns+refresh &&
                    returns.object_refreshed==before.object_refreshed+refresh,
                    "Changed shadow sphere failed to refresh the parent or counted an exact hit");
                // The same sphere pair can be offered through a different
                // caller, object salt, pool row, side and auxiliary owner.
                check(moving,SphereCase::Rebound,true);
                need(returns.rejected==before.rejected+2u*child && returns.reused==before.reused+child &&
                    returns.object_exact==before.object_exact+grouped &&
                    returns.object_returns==before.object_returns+refresh+grouped &&
                    returns.object_refreshed==before.object_refreshed+refresh,
                    "Repeated sphere failed to reuse the exact result with fresh object inputs");
            };
            auto moving=base;
            moving.volume[0]=0x7fa00001u; // COMISS sets masked invalid on this miss.
            const auto before=returns;
            for(auto policy:{SphereCase::Guard,SphereCase::Anchor,SphereCase::Observer,SphereCase::Nested,
                    SphereCase::PartialStack,SphereCase::StackAlias,SphereCase::MissingOwner,
                    SphereCase::OwnerAlias,SphereCase::FirstSphere,SphereCase::EveryStore})check(moving,policy,true);
            need(returns.rejected==before.rejected && returns.object_returns==before.object_returns,
                "Unproven shadow parent recorded a rejection");
            negative(moving);
            for(unsigned step=0;step<32;++step) {
                moving=base;
                moving.volume[step%4u]^=0x10000u*(step+1u);
                moving.mxcsr|=(step%4u)<<13u;
                negative(moving);
            }
            for(unsigned lane=0;lane<4u;++lane) {
                moving=base;
                moving.sphere[lane]^=1u;
                negative(moving);
            }
            moving=base;moving.sphere[2]=0x80000000u;negative(moving);
            moving.mxcsr|=0x8001u;negative(moving);
            moving.sphere[0]=0x7f7fffffu;negative(moving);
            const auto positive=[&](const ShadowSphereCache::Key& inside) {
                const auto prior=returns;
                check(inside,SphereCase::Ordinary,true);
                need(returns.overlapping==prior.overlapping+child && returns.object_returns==prior.object_returns &&
                    returns.rejected==prior.rejected,"Positive shadow offer bypassed or duplicated the live child");
            };
            // Opposite decisions at the same direct-mapped slot. These two
            // volume bit flips cancel in the index, but not in the SSE test.
            auto inside=base;inside.volume=inside.sphere;
            auto near=inside;near.volume[2]=1u; // Subnormal input, still contained.
            check(near,SphereCase::ProbeOverlap,true);
            auto outside=inside;outside.volume[0]^=0x80000000u;outside.volume[1]^=0x00100000u;
            negative(outside);
            positive(inside);
            positive(inside);
            negative(outside);
            inside.volume[0]=0x41200000u; // Distance 2, sum of radii 2.
            positive(inside);
            ++inside.volume[0];
            negative(inside);
            auto unmasked=base;unmasked.mxcsr&=~0x80u;
            need(!parent.object_rejection(unmasked),"Unmasked SSE entered shadow parent refresh");
        }
        for(auto word:{0x7fa00001u,0x7fc12345u,0x7f800000u,0x00000001u,0x7f7fffffu}) {
            changed=base;
            changed.sphere[0]=word;
            check(changed);
            check(changed);
        }
        changed=base;
        changed.sphere=base.volume;
        check(changed);
        check(changed);
        need(!enabled || counts.overlapping>=2u,"Positive containment did not use the live child");
    }
    std::cout<<comparisons<<" shadow sphere comparisons passed\n";
}

// The joined rejection publishes an empty source x87 file. Compare it to
// the previous import/export even when the caller has a live physical lane.
void compare_shadow_rejection_fp() {
    namespace raw=native_raw_x87_detail;
    using Visibility=detail::RenderVisibilityStats;
    using native_cluster_contents_detail::retain_rejection_fp;
    const bool enabled=!std::getenv("HALO2_REFERENCE_SHADOW_REJECTION_FP") &&
        !std::getenv("HALO2_REFERENCE_EMPTY_FP_TRANSFER") && !raw::scoped_access_reference();
    SourceRuntimeMemory bank;
    SourcePhysicsContactRuntimeServices services;
    SourcePhysicsContactRecordObserver observer;
    State state{bank,observer,services,SourcePhysicsContactImage::TitleUpdate15};
    const auto original=raw::capture();
    unsigned comparisons{},retained{};
    for(unsigned rc=0;rc<4u;++rc)for(bool occupied:{false,true})
    for(auto sw:{0u,0x3fu,0x4500u,0x4701u})for(auto mismatch:{0u,0x200u,0x4000u}) {
        auto host=original;
        host.word(0,std::uint16_t(0x37fu|(rc<<10)));
        host.word(4,std::uint16_t(sw));
        host.word(8,occupied?0xfffcu:0xffffu);
        host.mxcsr=0x1f81u|(rc<<13);
        if(occupied) {
            // The caller has +1 in physical R0 and TOP zero.
            const std::uint64_t significand=1ull<<63;
            const std::uint16_t exponent=0x3fffu;
            std::memcpy(host.x87.data()+28,&significand,8);
            std::memcpy(host.x87.data()+36,&exponent,2);
        }
        const auto run=[&](bool direct) {
            // Sticky flags come from the host, even if State is stale.
            state.fp.status=std::uint16_t(sw^mismatch^0x3fu);
            raw::restore(host);
            const bool reused=direct && retain_rejection_fp(state);
            if(!reused){raw::Scope transfer(state);}
            const auto after=raw::capture();
            raw::restore(original);
            need(reused==(direct && enabled && !mismatch) && !state.fp.count && !state.fp.top,
                 "Shadow rejection reused a different x87 status or changed the source file");
            retained+=reused;
            return std::pair{after,state.fp.status};
        };
        const auto expected=run(false),actual=run(true);
        need(raw::equivalent(actual.first,expected.first) && actual.second==expected.second,
             "Shadow rejection host or source x87 image differs");
        ++comparisons;
    }
    const auto refuse=[&] {
        const auto status=state.fp.status;
        need(!retain_rejection_fp(state) && state.fp.status==status,"Shadow rejection bypassed FP ownership");
    };
    state.fp.status=original.word(4);
    state.fp.count=1;refuse();state.fp.count=0;
    state.fp.top=1;refuse();state.fp.top=0;
    state.active_mmx.emplace();refuse();state.active_mmx.reset();
    Visibility::Ledger ledger;
    auto *previous=Visibility::active;
    Visibility::active=&ledger;refuse();Visibility::active=previous;
    std::cout<<comparisons<<" shadow rejection FP comparisons passed, "<<retained<<" retained\n";
}

void compare_shadow_object_calls() {
    namespace admission=native_object_admission_detail;
    using Visibility=detail::RenderVisibilityStats;
    using Caller=ShadowSphereCache::Caller;
    using Case=SphereCase;
    ShadowSphereCache cache;
    const bool eligible=!reference() && !native_cluster_contents_detail::reference_object_call() &&
        !ShadowSphereCache::reference() && !native_raw_x87_detail::scoped_access_reference() &&
        !admission::reference_push_io() && !admission::reference_geometry_scope() &&
        !admission::reference_stack_io() && !admission::reference_queue_store_io() &&
        !native_geometry_visibility_detail::reference_frustum_scope() &&
        !std::getenv("HALO2_REFERENCE_OBJECT_ADMISSION_SAVES") &&
        !std::getenv("HALO2_REFERENCE_SHADOW_OBJECT_RETURNS");
    unsigned comparisons{},joined{};
    const auto check=[&](const ShadowSphereCache::Key& key,Case policy,bool outside=false) {
        ShadowCall control,subject;
        const auto expected=shadow_sphere(Caller::Object,key,policy,nullptr,true,&control);
        auto *ledger=Visibility::get(Visibility::Secondary);
        const auto queries=ledger?ledger->queries:0,decisions=ledger?ledger->decisions:0;
        const auto returns=cache.counts(Caller::Object).object_returns;
        const bool shortcut=outside && eligible &&
            (!ShadowSphereCache::reference_refresh() || cache.object_rejection(key).has_value());
        const auto actual=shadow_sphere(Caller::Object,key,policy,&cache,true,&subject);
        const auto& a=actual.abi;
        const auto& b=expected.abi;
        const bool prior_fault=policy==Case::GuardFirst || policy==Case::GuardReturn;
        need(expected.fault==(prior_fault || policy==Case::Guard) &&
            actual.fault==expected.fault && actual.pc==expected.pc && actual.observed==expected.observed &&
            actual.bank==expected.bank && actual.write_count==expected.write_count && control.dirty==subject.dirty &&
            a.gp==b.gp && a.eflags==b.eflags && a.xmm==b.xmm && a.x87_status==b.x87_status &&
            a.x87_depth==b.x87_depth && a.x87==b.x87 && a.floating_point->mxcsr==b.floating_point->mxcsr &&
            a.floating_point->x87_control_word==b.floating_point->x87_control_word,
            "Shadow caller ABI, ordered callbacks, logical stores or final memory differ");
        need(control.routed==unsigned(!prior_fault) && subject.routed+shortcut==control.routed,
             "Shadow caller skipped or repeated the object child");
        if(prior_fault)
            need(actual.pc==(policy==Case::GuardFirst?0x134e23u:0x134e2au) &&
                actual.write_count==(policy==Case::GuardFirst?0u:4u),"Shadow caller PUSH fault prefix differs");
        if(shortcut) {
            need(actual.write_count==30u && actual.pc==0x135db1u &&
                 cache.counts(Caller::Object).object_returns==returns+1u,
                 "Joined shadow call omitted a parent or child store");
            if(ledger)need(ledger->queries==queries+1u && ledger->decisions==decisions+1u,
                           "Joined shadow call counted a missing or duplicate decision");
            ++joined;
        }
        ++comparisons;
    };
    ShadowSphereCache::Key outside{{0x41000000u,0xc0000000u,0u,0x3f800000u},
                                   {0x3f000000u,0x3f800000u,0x3e800000u,0x3fa00000u},0x1f80u};
    for(unsigned i=0;i<32u;++i) {
        outside.volume[0]=0x3f000000u+i;
        outside.mxcsr=0x1f80u|((i%4u)<<13u)|(i&1u);
        check(outside,Case::Ordinary,true);
        check(outside,Case::FullStackPage,true);
        check(outside,Case::Rebound,true);
    }
    for(auto policy:{Case::Anchor,Case::Guard,Case::Observer,Case::Nested,Case::PartialStack,
                     Case::Stamped,Case::Forced,Case::EveryStore,Case::SplitCall,Case::AnchorCall,
                     Case::GuardFirst,Case::GuardReturn,Case::AuxiliaryCallAlias,Case::WrongOwner,
                     Case::Unsealed,Case::Nonempty,Case::OwnerAlias})check(outside,policy);
    auto crossing=outside;
    crossing.volume=crossing.sphere;
    check(crossing,Case::Ordinary);
    crossing.volume[0]=0x41200000u;
    check(crossing,Case::Rebound);
    ++crossing.volume[0];
    check(crossing,Case::Ordinary,true);
    std::cout<<comparisons<<" shadow caller comparisons passed, "<<joined<<" single admissions\n";
}

void shadow_receiver() {
    SourceRuntimeMemory bank;
    using Access=SourceRuntimeMemory::Access;
    bank.mount(root-0x1000u,std::vector<std::byte>(0x2000,std::byte{0x5a}),Access::ReadWrite,"shadow stack");
    bank.mount(view_bank,std::vector<std::byte>(0x6000,std::byte{0x76}),Access::ReadWrite,"shadow view");
    bank.mount(0x4eabccu,std::vector<std::byte>(12),Access::ReadWrite,"object epoch");
    put(bank,0x4eabccu,1);
    constexpr auto source=root+32u;
    constexpr std::array frame{0x60300000u,0u,source,source+448u,0x3f000000u,0x556e18u,0u,2u};
    for(unsigned n=0;n<frame.size();++n)put(bank,root+n*4u,frame[n]);
    need(Scope::owns_shadow_root(bank,root),"Shadow caller refused");
    for(unsigned n:{0u,1u,2u,3u,5u,6u}) {
        put(bank,root+n*4u,frame[n]^1u);
        need(!Scope::owns_shadow_root(bank,root),"Unexpected shadow input admitted");
        put(bank,root+n*4u,frame[n]);
    }
    for(unsigned i=0;i<camera_words;++i)put(bank,source+4u*i,0x3e000000u+3u*i);
    struct Watch {
        std::uint32_t word{};
        bool anchors(std::uint32_t address,std::size_t bytes) const noexcept {
            return word>=address && word-address<bytes;
        }
    } watch;
    unsigned anchored_writes{};
    source_runtime_register_write_observer(bank,&watch,[&](auto address,auto bytes) {
        if(watch.anchors(address,bytes))++anchored_writes;
    });
    std::uint32_t pc{};
    SourcePhysicsContactRuntimeServices services;
    services.instruction=[&](auto address){pc=address;};
    services.instruction_cursor={&pc,nullptr,nullptr,service_sites,
        std::this_thread::get_id(),&services.instruction.target_type(),true,true};
    SourceRuntimeWriteSerial serial(bank,SourceRuntimeWriteSerial::Visibility::CallBoundary);
    std::optional<Scope> scope;
    if(!reference()) {
        scope.emplace(bank,serial,services,root,watch);
        watch.word=camera_buffer+8u;
        need(!scope->copy_camera(root-0x44u,source,camera_buffer,camera_words),"Anchor overwritten");
        watch.word=0u;
        need(!scope->copy_camera(root-0x44u,source+4u,camera_buffer,camera_words) &&
             !scope->copy_camera(root-0x44u,source,camera_buffer,2u*camera_words) &&
             !scope->object_arguments(root-0x44u,0x134e2au,1,2,3) &&
             !scope->object_arguments(root-0x48u,0x134e2bu,1,2,3),"Foreign shadow frame accepted");
        need(!serial.load() && !anchored_writes,"Refused transfer published a write");
        need(scope->copy_camera(root-0x44u,source,camera_buffer,camera_words) &&
             !std::memcmp(bank.view(source,camera_bytes).data(),bank.view(camera_buffer,camera_bytes).data(),camera_bytes),
             "Shadow camera words differ");
        need(scope->fill(root-0x20u,0x137457u,secondary_view+0x1cu,128u,0xffffffffu) &&
             serial.load()==camera_words+128u,"Shadow reset serial differs");
    }

    // Both object lists must preserve all four arguments, including the
    // high bytes of the fog word, and publish the original CALL cursor.
    namespace cluster=native_cluster_contents_detail;
    for(const auto walk:{cluster::Walk::collideable_next,cluster::Walk::other_next}) {
        const auto site=walk==cluster::Walk::collideable_next?0x134e2au:0x134ee0u;
        constexpr auto sp=root-0x48u;
        for(const bool guarded:{false,true}) {
            watch.word=guarded?sp-8u:0u;
            const auto prior=serial.load();
            const auto observed=anchored_writes;
            SourcePhysicsContactRecordObserver observer;
            State state{bank,observer,services,SourcePhysicsContactImage::TitleUpdate15};
            SourcePhysicsContactRuntimeAbi abi{};
            abi.gp[4]=sp;
            abi.floating_point=SourcePhysicsFactoryFloatingPoint{0x37fu,0x1f80u};
            state.load(abi);
            cluster::Kept kept{};
            kept.view=secondary_view;kept.next=0xffffffffu;kept.inside_fog=0x789abc01u;
            const std::array expected{site+5u,0x98760001u,guarded?4u:3u,kept.inside_fog,0u};
            unsigned calls{};
            auto child=[&](State &s,std::uint32_t target,std::uint32_t from,auto&) {
                need(target==0x135b60u && from==site && pc==site && s.gp[4]==sp-20u &&
                     s.gp[0]==secondary_view && serial.load()==prior+5u,"Shadow object child ABI differs");
                need(!std::memcmp(bank.view(sp-20u,20u).data(),expected.data(),20u),"Shadow arguments differ");
                ++calls;s.gp[4]+=20u;
            };
            cluster::Noop before;
            cluster::Adapter adapter{state,child,before};
            adapter.admit_object(walk,{expected[1],expected[2],expected[3],expected[4]},kept);
            need(calls==1 && state.gp[4]==sp && anchored_writes==observed+unsigned(guarded),
                 "Object arguments skipped an observer or child");
        }
    }
    // Both transferred and scalar object frames must arrive at the real
    // 135970 boundary with the same registers, arguments and radius spill.
    namespace admission=native_object_admission_detail;
    constexpr auto sp=root-0x80u;
    constexpr auto radius=0x80000000u;
    constexpr auto data=view_bank+0x400u,auxiliary=view_bank+0x600u;
    bank.mount(0x4ecbd0u,std::vector<std::byte>(4),Access::ReadWrite,"object pool");
    put(bank,0x4ecbd0u,view_bank);
    put(bank,view_bank+0x44u,view_bank+0x200u);
    put(bank,view_bank+0x200u+12u+8u,data);
    put(bank,auxiliary+0x14u,0x9761u);
    watch.word=0;
    constexpr std::array object_args{0x134ee5u,0x98760001u,4u,0x789abc01u,0u};
    for(unsigned n=0;n<object_args.size();++n)put(bank,sp+36u+n*4u,object_args[n]);
    for(const auto mode:{0u,1u})for(const auto anchor:{0u,sp+4u,sp-12u,sp+24u,sp+18u}) {
        put(bank,secondary_view+0x2ad0u,mode?auxiliary:0u);
        put(bank,secondary_view+0x2a78u,mode);
        put(bank,data+0x3cu,mode?0u:radius);
        put(bank,data+0x5cu,mode?radius:0u);
        watch.word=anchor;
        const auto prior=serial.load();
        const auto observed=anchored_writes;
        SourcePhysicsContactRecordObserver observer;
        State state{bank,observer,services,SourcePhysicsContactImage::TitleUpdate15};
        SourcePhysicsContactRuntimeAbi abi{};
        abi.gp={secondary_view,31u,32u,33u,sp+36u,35u,36u,37u};
        abi.floating_point=SourcePhysicsFactoryFloatingPoint{0x37fu,0x1f80u};
        state.load(abi);
        const auto child=[&](State &s,admission::Child kind,auto&) {
            const std::array args{0x135c07u,radius,mode?0x9761u:0u,0x98760001u,4u,0u,sp+18u,sp+28u,sp+20u};
            const std::array saves{37u,36u,35u,33u};
            const auto center=data+(mode?0x50u:0x30u);
            const std::array registers{secondary_view,center,0x98760001u,center,sp-36u,0u,radius,secondary_view};
            need(kind==admission::Child::geometry && s.gp==registers && pc==0x135c02u &&
                 s.flags.zf==(mode==0u) && std::bit_cast<std::uint32_t>(_mm_cvtss_f32(s.xmm[0]))==radius,
                 "Shadow geometry child ABI differs");
            need(!std::memcmp(bank.view(sp-36u,36u).data(),args.data(),36u) &&
                 !std::memcmp(bank.view(sp,16u).data(),saves.data(),16u) &&
                 !std::memcmp(bank.view(sp+24u,4u).data(),&radius,4u),"Shadow geometry stack differs");
            for(unsigned offset:{18u,20u,28u})need(physics_world_runtime_detail::r(bank,sp+offset,1)==1u,
                 "Shadow geometry output initializer differs");
            need(physics_world_runtime_detail::r(bank,sp+32u)==data,"Shadow object data differs");
            need(serial.load()==prior+18u && anchored_writes==observed+unsigned(anchor!=0u),
                 "Shadow geometry skipped a store or observer");
            s.gp[4]+=36u;
            s.gp[0]=1;
        };
        native_raw_x87_detail::Scope fp(state);
        admission::Noop before;
        admission::View view(state,child,before,fp,false,
            admission::secondary_push_io<State,admission::Noop>(state));
        need(!view.stamped() && state.gp[5]==0x98760001u,"Object handle or stamp differs");
        view.object();
        view.sphere();
        need(view.geometry() && state.gp[4]==sp,"Shadow geometry return differs");
    }
    // The BSP caller of 135970 has a different stack and two intervening loads.
    namespace bsp=native_bsp_admission_detail;
    constexpr auto entry=root-0x14u,stack=root-0x60u;
    enum class Case { Ordinary,Alias,Anchor,Nested,Observer,Guard,EveryStore,NoScope };
    for(auto policy:{Case::Ordinary,Case::Alias,Case::Anchor,Case::Nested,Case::Observer,
                     Case::Guard,Case::EveryStore,Case::NoScope}) {
        watch.word=0;
        put(bank,entry,0x134caau);put(bank,entry+4u,secondary_view);
        put(bank,stack+0x14u,0x1234abcdu);
        const auto instance=policy==Case::Alias?stack-28u-0x48u:data;
        put(bank,instance+0x48u,radius);
        if(policy==Case::Anchor)watch.word=stack-16u;
        if(policy==Case::NoScope)scope.reset();
        std::optional<Scope> nested;
        if(policy==Case::Nested)nested.emplace(bank,serial,services,root+4u,watch);
        std::optional<SourceRuntimeWriteSerial> every;
        if(policy==Case::EveryStore)every.emplace(bank);
        const int owner{};
        if(policy==Case::Guard)source_runtime_register_write_guard(bank,&owner,[&](auto at,auto) {
            if(at==stack-16u)throw Fault{};
        });
        std::vector<std::array<std::uint32_t,2>> stores;
        SourcePhysicsContactRecordObserver observer;
        if(policy==Case::Observer)observer=[&](const auto& store) {
            stores.push_back({store.instruction,store.address});
        };
        State state{bank,observer,services,SourcePhysicsContactImage::TitleUpdate15};
        SourcePhysicsContactRuntimeAbi abi{};
        abi.gp={123u,0x99887654u,0x77654321u,0x77u,entry,secondary_view,instance,0x88u};
        abi.eflags=0xad7u;
        abi.floating_point=SourcePhysicsFactoryFloatingPoint{0x37fu,0x1f80u};
        state.load(abi);
        const auto flags=state.flags.bits();
        unsigned calls{};
        auto prior=serial.load();
        const auto observed=anchored_writes;
        const auto child=[&](State& s,bsp::Child kind,auto&) {
            const auto center=instance+0x3cu;
            const std::array args{0x1371b0u,policy==Case::Alias?abi.gp[1]:radius,abi.gp[1],
                abi.gp[2],0x1234abcdu,0u,stack+19u,stack+18u,stack+17u};
            const std::array regs{secondary_view,center,abi.gp[2],abi.gp[3],stack-36u,secondary_view,instance,center};
            need(kind==bsp::Child::geometry && s.gp==regs && pc==0x1371abu &&
                 s.flags.bits()==flags,"BSP instance child ABI differs");
            need(!std::memcmp(bank.view(stack-36u,36u).data(),args.data(),36u),"BSP instance stack differs");
            need(serial.load()==prior+9u && anchored_writes==observed+unsigned(policy==Case::Anchor),
                 "BSP instance skipped a store or observer");
            ++calls;s.gp[4]+=36u;s.gp[0]=1u;
        };
        native_raw_x87_detail::Scope fp(state);
        bsp::Noop before;
        bsp::View view(state,child,before,fp);
        state.gp[4]=stack;
        const auto initial=state.gp;
        pc=0x13717du;
        const bool admitted=view.shadow_instance_arguments();
        const bool expected=scope && (policy==Case::Ordinary || policy==Case::Alias) &&
            !bsp::reference_callback_free_pushes() && !native_raw_x87_detail::scoped_access_reference() &&
            !std::getenv("HALO2_REFERENCE_BSP_INSTANCE_ARGUMENTS");
        need(admitted==expected,"BSP instance argument admission differs");
        if(admitted) {
            need(serial.load()==prior+9u && pc==0x1371abu,"BSP instance argument publication differs");
            state.gp=initial;
            put(bank,instance+0x48u,radius);
            prior=serial.load();
        } else need(state.gp==initial && pc==0x13717du && serial.load()==prior && stores.empty(),
                    "Refused BSP instance transfer changed state");
        bool fault=false;
        try { need(view.instance_visible() && state.gp[4]==stack,"BSP instance return differs"); }
        catch(const Fault&) { fault=true; }
        if(policy==Case::Guard) {
            source_runtime_unregister_write_guard(bank,&owner);
            need(fault && !calls && pc==0x13719bu && state.gp[4]==stack-12u && serial.load()==prior+3u,
                 "BSP instance fault prefix differs");
        } else need(!fault && calls==1u,"BSP instance child call count differs");
        if(policy==Case::Observer) {
            constexpr std::array pcs{0x13718cu,0x137191u,0x137196u,0x13719bu,0x13719du,
                0x13719eu,0x13719fu,0x1371a6u,0x1371abu};
            need(stores.size()==pcs.size(),"BSP instance observer count differs");
            for(unsigned i=0;i<pcs.size();++i)
                need(stores[i]==std::array{pcs[i],stack-4u*(i+1u)},"BSP instance store order differs");
        }
    }
    scope.reset();
    source_runtime_unregister_write_observer(bank,&watch);
}

void shadow_context() {
    SourceRuntimeMemory bank;
    using Access=SourceRuntimeMemory::Access;
    constexpr auto descriptor=0x61200000u;
    bank.mount(root-0x1000u,std::vector<std::byte>(0x2000,std::byte{0x5a}),Access::ReadWrite,"shadow stack");
    bank.mount(view_bank,std::vector<std::byte>(0x6000,std::byte{0x76}),Access::ReadWrite,"shadow view");
    bank.mount(descriptor,std::vector<std::byte>(0x2000,std::byte{0x55}),Access::ReadWrite,"cluster list");
    bank.mount(0x46a0e8u,std::vector<std::byte>(4),Access::ReadWrite,"threshold");
    bank.mount(0x4f3ce0u,std::vector<std::byte>(8),Access::ReadWrite,"query state");
    put(bank,0x46a0e8u,0x3f800000u);
    put(bank,secondary_view,descriptor);
    std::uint32_t pc{};
    SourcePhysicsContactRuntimeServices services;
    services.instruction=[&](auto address){pc=address;};
    services.instruction_cursor={&pc,nullptr,nullptr,service_sites,
        std::this_thread::get_id(),&services.instruction.target_type(),true,true};
    SourceRuntimeWriteSerial serial(bank,SourceRuntimeWriteSerial::Visibility::CallBoundary);
    SourcePhysicsContactRecordObserver observer;
    auto word=[&](auto address,unsigned width=4) {
        return physics_world_runtime_detail::r(bank,address,width);
    };
    for(const auto clusters:{0u,1u,3u})for(const bool wrong_frame:{false,true}) {
        put(bank,secondary_view+8u,clusters?17u:0xffffu,2);
        put(bank,secondary_view+0x2a74u,clusters==1u?0x3f800000u:0x40000000u);
        put(bank,0x4f3ce4u,0xffffffffu);
        State state{bank,observer,services,SourcePhysicsContactImage::TitleUpdate15};
        SourcePhysicsContactRuntimeAbi abi{};
        abi.gp={123u,0xfeed1234u,32u,33u,root-12u,35u,secondary_view,37u};
        abi.floating_point=SourcePhysicsFactoryFloatingPoint{0x37fu,0x1f80u};
        state.load(abi);
        std::optional<Scope> scope;
        if(!reference())scope.emplace(bank,serial,services,wrong_frame?root+4u:root,Scope::Root::Shadow);
        const bool native=scope && !wrong_frame && !native_light_view_detail::reference_shadow_context() &&
            !native_raw_x87_detail::scoped_access_reference();
        unsigned calls{};
        auto child=[&](State &s,std::uint32_t target,std::uint32_t site) {
            ++calls;
            const auto sp=s.gp[4];
            need(pc==site && word(sp)==site+5u,"Shadow context cursor or return word differs");
            if(!native) {
                need(target==0x135870u && site==0x134c6bu,"Foreign context admitted");
                s.gp[4]+=4u;
            } else if(target==0x14d0e0u) {
                need(site==0x1358ccu && clusters==3u && word(sp+4u)==0xfeed0011u &&
                     word(sp+8u)==secondary_view+0x2a68u && word(sp+12u)==0x40000000u &&
                     word(sp+16u)==512u && word(0x4f3ce4u)==0 && word(0x4f3ce1u,1)==1,
                     "Shadow cluster query ABI differs");
                for(unsigned i=0;i<clusters;++i)put(bank,word(sp+20u)+2u*i,17u+i,2);
                s.gp[0]=clusters;
                s.gp[4]+=24u;
            } else {
                need(target==0x140910u && site==0x13594cu && s.gp[0]==clusters &&
                     s.gp[1]==descriptor+0x1770u && word(sp+8u)==0x176240u && word(sp+12u)==descriptor &&
                     word(0x4f3ce1u,1)==0u && word(descriptor+0xa6cu,2)==clusters,
                     "Shadow cluster order ABI differs");
                for(unsigned i=0;i<clusters;++i)
                    need(word(descriptor+0xa6eu+26u*i)==17u+i && word(descriptor+0x1770u+4u*i)==i,
                         "Visible cluster record differs");
                s.gp[4]+=16u;
            }
        };
        native_light_visibility_detail::Noop before;
        native_light_view_detail::Adapter frame(state,child,before);
        frame.reuse_context();
        need(calls==1u+unsigned(native && clusters==3u) && state.gp[4]==abi.gp[4] &&
             state.gp[5]==abi.gp[5] && state.gp[6]==abi.gp[6] && state.gp[7]==abi.gp[7],
             "Shadow context did not restore the caller");
    }
}
void model_submission_copies() {
    using namespace native_model_hierarchy_detail;
    struct Slot {LocalCopy which;std::uint32_t pc,offset,caller,source_offset;};
    constexpr std::array slots{
        Slot{LocalCopy::child,      0x13694bu,0x018u,0x136596u,0x010u},
        Slot{LocalCopy::alpha,      0x136791u,0x200u,0x136a42u,0x018u},
        Slot{LocalCopy::translucent,0x136698u,0x3e8u,0x1367efu,0x200u},
        Slot{LocalCopy::overlay_a,  0x13680du,0x5d0u,0x1366ecu,0x3e8u},
        Slot{LocalCopy::overlay_b,  0x136885u,0x7b8u,0x136867u,0x5d0u},
        Slot{LocalCopy::child,      0x13694bu,0x018u,0x1368dfu,0x7b8u}};
    enum class Case { Ordinary,Backward,Alias,WrongSlot,WrongCaller,WrongArgument,WrongFrame,
                      Anchor,Guard,MemoryObserver,StoreObserver,EveryStore,Tape,Trace };
    enum class Path { Scalar,Admission,Adapter };
    const auto run=[](Slot slot,Case policy,Path path) -> Outcome {
        using Transfers=native_model_unit_push::Scope;
        // Cross a page mid-record, with both role-appropriate EBP alignments.
        constexpr auto sp=root-0x38u;
        const auto bp=sp+0x9a0u+(slot.caller==0x136596u?4u:0u)+(policy==Case::WrongFrame?8u:0u);
        const auto dst=sp+slot.offset+(policy==Case::WrongSlot?4u:0u);
        const auto src=policy==Case::Alias?dst-4u:bp+24u+slot.source_offset;
        SourceRuntimeMemory bank;
        bank.mount(root-0x1000u,std::vector<std::byte>(0x3000,std::byte{0xa9}),
                   SourceRuntimeMemory::Access::ReadWrite,"model hierarchy stack");
        for(unsigned i=0;i<0x1e4u;i+=4u)put(bank,src+i,0x32fcbe18u+0x97459u*i);
        put(bank,bp+4u,policy==Case::WrongCaller?slot.caller-1u:slot.caller);
        put(bank,bp+8u,policy==Case::WrongArgument?src+4u:src);
        SourceRuntimeWriteSerial serial(bank,SourceRuntimeWriteSerial::Visibility::CallBoundary);
        std::optional<SourceRuntimeWriteSerial> every;
        if(policy==Case::EveryStore)every.emplace(bank);
        struct Receipt {
            bool active;
            bool anchors(std::uint32_t at,std::size_t n)const noexcept {
                return active && at<=root && root-at<n;
            }
        } receipt{policy==Case::Anchor};
        std::vector<std::array<std::uint32_t,3>> observed;
        std::uint32_t pc=0x1365c0u;
        const auto note=[&](auto at,auto bytes){observed.push_back({pc,at,std::uint32_t(bytes)});};
        source_runtime_register_write_observer(bank,&receipt,[&](auto at,auto bytes) {
            if(receipt.anchors(at,bytes))note(at,bytes);
        });
        const int owner{};
        if(policy==Case::Guard)source_runtime_register_write_guard(bank,&owner,[](auto at,auto) {
            if(at==root)throw Fault{};
        });
        if(policy==Case::MemoryObserver)source_runtime_register_write_observer(bank,&owner,note);
        SourcePhysicsContactRecordObserver observer;
        if(policy==Case::StoreObserver)observer=[&](const auto& store){note(store.address,store.written.size());};
        SourceExecutionInputs tape;
        std::optional<SourceExecutionInputBinding> binding;
        if(policy==Case::Tape)binding.emplace(bank,tape);
        bool tracing=policy==Case::Trace;
        SourcePhysicsContactRuntimeServices services;
        services.instruction=[](auto){throw std::runtime_error("Unexpected model hierarchy service");};
        services.instruction_cursor={&pc,&tracing,nullptr,service_sites,
            std::this_thread::get_id(),&services.instruction.target_type(),true,true};
        State state{bank,observer,services,SourcePhysicsContactImage::TitleUpdate15};
        SourcePhysicsContactRuntimeAbi abi{};
        abi.gp={0x55u,0x79u,0xcafef00du,src,sp,bp,src,dst};
        abi.eflags=policy==Case::Backward?0xed7u:0xad7u;
        abi.floating_point=SourcePhysicsFactoryFloatingPoint{0x37fu,0x1f80u};
        state.load(abi);
        bool admitted=false,fault=false;
        if(path==Path::Admission) {
            Transfers scope(bank,serial,services,receipt);
            admitted=Transfers::try_submission(state,slot.pc);
            const bool eligible=policy==Case::Ordinary && !native_model_unit_push::reference() &&
                !native_model_unit_push::reference_copy();
            need(admitted==eligible,"Model hierarchy admission differs");
            if(!admitted)need(serial.load()==0 && state.gp==abi.gp && pc==0x1365c0u && observed.empty(),
                              "Refused model copy published a prefix");
        }
        if(!admitted) {
            std::optional<Transfers> scope;
            if(path==Path::Adapter)scope.emplace(bank,serial,services,receipt);
            Noop before;
            auto call=[](auto&,auto,auto,auto&){throw std::runtime_error("Unexpected hierarchy child");};
            Adapter frame(state,call,before);
            try {frame.copy_submission(slot.which,src,dst);}catch(const Fault&){fault=true;}
        }
        need(serial.load()==(fault?8u:121u) && fault==(policy==Case::Guard),"Model copy prefix count differs");
        binding.reset();tape.finish();
        if(policy==Case::Guard)source_runtime_unregister_write_guard(bank,&owner);
        if(policy==Case::MemoryObserver)source_runtime_unregister_write_observer(bank,&owner);
        source_runtime_unregister_write_observer(bank,&receipt);
        return {state.save(),bank.checkpoint(),std::move(observed),serial.load(),pc,fault};
    };
    const auto compare=[&](Slot slot,Case policy) {
        const auto scalar=run(slot,policy,Path::Scalar);
        for(auto path:{Path::Admission,Path::Adapter}) {
            const auto group=run(slot,policy,path);
            need(group.bank==scalar.bank && group.write_count==scalar.write_count && group.pc==slot.pc &&
                 group.pc==scalar.pc && group.observed==scalar.observed && group.abi.gp==scalar.abi.gp &&
                 group.abi.eflags==scalar.abi.eflags && group.abi.xmm==scalar.abi.xmm,
                 "1365C0 model hierarchy copy or ABI differs");
        }
    };
    for(auto slot:slots)compare(slot,Case::Ordinary);
    for(auto policy:{Case::Backward,Case::Alias,Case::WrongSlot,Case::WrongCaller,Case::WrongArgument,
                     Case::WrongFrame,Case::Anchor,Case::Guard,Case::MemoryObserver,Case::StoreObserver,
                     Case::EveryStore,Case::Tape,Case::Trace})compare(slots.front(),policy);
    std::cout<<"19 model hierarchy copy comparisons passed\n";
}

void model_submission_defaults() {
    namespace submit=native_object_submit_detail;
    using Scope=native_model_unit_push::Scope;
    enum class Case { Ordinary,SplitExtent,WrongCaller,WrongFrame,Backward,Anchor,Guard,
                      MemoryObserver,StoreObserver,EveryStore,Tape,Trace,Before,OtherImage };
    // Original ESP offsets at 136459, including the untouched sort slot,
    // counter arguments and padding in the middle of the default fields.
    struct Field {std::uint32_t pc,offset,width,value;};
    constexpr std::uint32_t counter=0xa5b6712cu;
    constexpr std::array fields{
        Field{0x136459u,0x1f4u,4,0},Field{0x136462u,0x1e0u,1,0},
        Field{0x136469u,0x1dcu,4,counter},Field{0x136470u,0x1e4u,4,~0u},
        Field{0x136477u,0x1e8u,1,0},Field{0x13647eu,0x1ecu,4,0},
        Field{0x136487u,0x1f0u,4,0},Field{0x136490u,0x1b8u,4,0},
        Field{0x136497u,0x1d2u,2,0xffffu}};
    const auto run=[&](Case policy,unsigned stop,bool grouped,std::uint32_t sp) -> Outcome {
        SourceRuntimeMemory bank;
        const auto mount=[&](auto start,auto bytes){
            bank.mount(start,std::vector<std::byte>(bytes,std::byte{0x97}),
                       SourceRuntimeMemory::Access::ReadWrite,"1362A0 stack");
        };
        if(policy==Case::SplitExtent){mount(root-0x1000u,0x1000u);mount(root,0x1000u);}
        else mount(root-0x1000u,0x2000u);
        const auto sub=sp+0x14u;
        put(bank,sp+0x1f8u,policy==Case::WrongCaller?0x136268u:0x136269u);
        put(bank,sp+0x204u,counter);
        std::array<std::byte,0x210> expected{};
        bank.read(sp,expected);
        SourceRuntimeWriteSerial serial(bank,SourceRuntimeWriteSerial::Visibility::CallBoundary);
        std::optional<SourceRuntimeWriteSerial> every;
        if(policy==Case::EveryStore)every.emplace(bank);
        detail::SourceRuntimeDirtyPages dirty(bank);
        std::uint32_t pc=0x136456u;
        std::vector<std::array<std::uint32_t,3>> observed;
        const auto note=[&](auto address,auto bytes){observed.push_back({pc,address,std::uint32_t(bytes)});};
        struct Receipt {
            std::uint32_t address;
            bool anchors(std::uint32_t p,std::size_t n)const noexcept {return address>=p && address-p<n;}
        } receipt{policy==Case::Anchor?sp+0x1e8u:0u};
        source_runtime_register_write_observer(bank,&receipt,[&](auto p,auto n){
            if(receipt.anchors(p,n))note(p,n);
        });
        int observer{};
        if(policy==Case::MemoryObserver)source_runtime_register_write_observer(bank,&observer,note);
        if(policy==Case::Guard)source_runtime_register_write_guard(bank,&observer,[&](auto p,auto n){
            note(p,n);if(observed.size()==stop+1u)throw Fault{};
        });
        SourcePhysicsContactRecordObserver stores;
        if(policy==Case::StoreObserver)stores=[&](const auto& event){
            need(pc==event.instruction,"1362A0 store cursor changed");
            note(event.address,event.written.size());
        };
        SourceExecutionInputs tape;
        std::optional<SourceExecutionInputBinding> binding;
        if(policy==Case::Tape)binding.emplace(bank,tape);
        bool trace=policy==Case::Trace;
        SourcePhysicsContactRuntimeServices services;
        services.instruction=[](auto){throw std::runtime_error("Unexpected 1362A0 service");};
        services.instruction_cursor={&pc,&trace,nullptr,service_sites,
            std::this_thread::get_id(),&services.instruction.target_type(),true,true};
        State state{bank,stores,services,policy==Case::OtherImage?
                    SourcePhysicsContactImage::MapPack11:SourcePhysicsContactImage::TitleUpdate15};
        SourcePhysicsWorldRuntimeAbi abi{};
        abi.gp={~0u,counter,0xadd00833u,0u,sp+(policy==Case::WrongFrame?4u:0u),2u,0x5598f8u,0x35u};
        abi.eflags=policy==Case::Backward?0xed7u:0xad7u;
        abi.floating_point=SourcePhysicsFactoryFloatingPoint{0x37fu,0x1f80u};
        state.load(abi);
        bool admitted=false,fault=false;
        std::vector<std::uint32_t> hooks;
        const auto apply=[&](auto before) {
            auto call=[](auto&,auto,auto,auto&){throw std::runtime_error("Unexpected 1362A0 child");};
            submit::Adapter frame(state,call,before);
            std::optional<Scope> scope;
            if(grouped)scope.emplace(bank,serial,services,receipt);
            admitted=frame.try_defaults(sub,counter);
            if(!admitted) {
                need(serial.load()==0 && observed.empty() && hooks.empty() && pc==0x136456u,
                     "Refused defaults changed the call prefix");
                native_object_submit::object_submit::defaults(frame,sub,counter);
            }
        };
        try {
            if(policy==Case::Before)apply([&](auto&,auto site){hooks.push_back(site);});
            else apply(submit::Noop{});
        } catch(const Fault&){fault=true;}
        const bool eligible=grouped && policy==Case::Ordinary && !submit::reference_defaults() &&
            !native_model_unit_push::reference() && !native_mopp_ray_caller_detail::reference_words() &&
            !native_raw_x87_detail::scoped_access_reference();
        need(admitted==eligible && fault==(policy==Case::Guard),"1362A0 default field admission differs");
        const auto written=fault?stop:unsigned(fields.size());
        need(serial.load()==written && pc==fields[fault?stop:fields.size()-1u].pc,
             "1362A0 default field serial or instruction differs");
        for(unsigned i=0;i<written;++i)
            std::memcpy(expected.data()+fields[i].offset,&fields[i].value,fields[i].width);
        std::array<std::byte,0x210> bytes{};
        bank.read(sp,bytes);
        need(bytes==expected,"1362A0 default fields changed source bytes or padding");
        if(policy==Case::MemoryObserver || policy==Case::StoreObserver || fault) {
            need(observed.size()==written+unsigned(fault),"1362A0 observer count changed");
            for(unsigned i=0;i<observed.size();++i)
                need(observed[i]==std::array{fields[i].pc,sp+fields[i].offset,fields[i].width},
                     "1362A0 ordered store or width differs");
        }
        if(policy==Case::Before) {
            need(hooks.size()==fields.size(),"1362A0 instruction hook missed a store");
            for(unsigned i=0;i<hooks.size();++i)need(hooks[i]==fields[i].pc,"1362A0 hook order differs");
        }
        std::vector<std::uint32_t> pages;
        dirty.drain([&](auto p){pages.push_back(p);});
        if(eligible)need(pages==std::vector<std::uint32_t>{root-0x1000u,root},
                         "1362A0 grouped defaults missed a stack page");
        binding.reset();tape.finish();
        if(policy==Case::MemoryObserver)source_runtime_unregister_write_observer(bank,&observer);
        if(policy==Case::Guard)source_runtime_unregister_write_guard(bank,&observer);
        source_runtime_unregister_write_observer(bank,&receipt);
        return {state.save(),bank.checkpoint(),std::move(observed),serial.load(),pc,fault};
    };
    unsigned cases=0;
    const auto compare=[&](Case policy,unsigned stop=0,std::uint32_t sp=root-0x1e0u) {
        const auto a=run(policy,stop,false,sp),b=run(policy,stop,true,sp);
        need(a.bank==b.bank && a.abi.gp==b.abi.gp && a.abi.eflags==b.abi.eflags && a.abi.xmm==b.abi.xmm &&
             a.observed==b.observed && a.write_count==b.write_count && a.pc==b.pc && a.fault==b.fault,
             "1362A0 scalar and grouped submission differ");
        ++cases;
    };
    for(auto offset=0x1bcu;offset<=0x1f4u;offset+=4u)compare(Case::Ordinary,0,root-offset);
    for(auto policy:{Case::SplitExtent,Case::WrongCaller,Case::WrongFrame,Case::Backward,Case::Anchor,
                     Case::MemoryObserver,Case::StoreObserver,Case::EveryStore,Case::Tape,Case::Trace,
                     Case::Before,Case::OtherImage})compare(policy);
    for(unsigned stop=0;stop<fields.size();++stop)compare(Case::Guard,stop);
    std::cout<<cases<<" model default field comparisons passed\n";
}

void model_unit_pushes() {
    enum class Case { Ordinary,StackCopy,Alias,OutsidePart,OutsideSection,WrongCaller,
                      Anchor,Guard,MemoryObserver,StoreObserver,EveryStore,Tape,Trace };
    const auto run=[](Case policy,bool grouped) -> Outcome {
        // The argument bank crosses a page. The ordinary record is unaligned.
        constexpr auto sp=root+0x20u;
        const auto bp=sp+0x220u+(policy==Case::StackCopy?4u:0u);
        const auto model=policy==Case::StackCopy?sp+0x38u:policy==Case::Alias?sp-4u:sp+0x405u;
        SourceRuntimeMemory bank;
        bank.mount(root-0x1000u,std::vector<std::byte>(0x2000,std::byte{0x71}),
                   SourceRuntimeMemory::Access::ReadWrite,"model push stack");
        for(unsigned i=0;i<0x1e4u;i+=4u)put(bank,model+i,0x89ab1033u+0x445599u*i);
        put(bank,bp+4u,policy==Case::WrongCaller?0x1368f6u:0x1368f7u);
        put(bank,sp+12u,policy==Case::OutsideSection?0x1b8u:3u);
        // A first push to sp-4 must precede the 16-bit read at 136C5E.
        put(bank,sp+16u,policy==Case::OutsidePart || policy==Case::Alias?sp-4u:model+0x12bu);
        put(bank,sp+0x24u,0x76543210u);put(bank,sp+0x2cu,0x12131401u);put(bank,sp+0x30u,0xfedcba00u);
        SourceRuntimeWriteSerial serial(bank,SourceRuntimeWriteSerial::Visibility::CallBoundary);
        std::optional<SourceRuntimeWriteSerial> every;
        if(policy==Case::EveryStore)every.emplace(bank);
        struct Receipt {
            bool active;
            bool anchors(std::uint32_t at,std::size_t n)const noexcept {
                return active && at<=root && root-at<n;
            }
        } receipt{policy==Case::Anchor};
        std::vector<std::array<std::uint32_t,3>> observed;
        std::uint32_t pc=0x136c46u;
        const auto note=[&](auto at,auto bytes){observed.push_back({pc,at,std::uint32_t(bytes)});};
        source_runtime_register_write_observer(bank,&receipt,[&](auto at,auto bytes) {
            if(receipt.anchors(at,bytes))note(at,bytes);
        });
        const int owner{};
        if(policy==Case::Guard)source_runtime_register_write_guard(bank,&owner,[](auto at,auto) {
            if(at==root)throw Fault{};
        });
        if(policy==Case::MemoryObserver)source_runtime_register_write_observer(bank,&owner,note);
        SourcePhysicsContactRecordObserver observer;
        if(policy==Case::StoreObserver)observer=[&](const auto& store){note(store.address,store.written.size());};
        SourceExecutionInputs tape;
        std::optional<SourceExecutionInputBinding> binding;
        if(policy==Case::Tape)binding.emplace(bank,tape);
        bool tracing=policy==Case::Trace;
        SourcePhysicsContactRuntimeServices services;
        services.instruction=[](auto){throw std::runtime_error("Unexpected model push service");};
        services.instruction_cursor={&pc,&tracing,nullptr,service_sites,
            std::this_thread::get_id(),&services.instruction.target_type(),true,true};
        State state{bank,observer,services,SourcePhysicsContactImage::TitleUpdate15};
        SourcePhysicsContactRuntimeAbi abi{};
        abi.gp={0x55u,0x12345678u,0xcafef00du,0x24u,sp,bp,model,0xabcdef01u};
        abi.eflags=0xed7u;abi.floating_point=SourcePhysicsFactoryFloatingPoint{0x37fu,0x1f80u};
        state.load(abi);
        bool admitted=false,fault=false;
        if(grouped) {
            native_model_unit_push::Scope scope(bank,serial,services,receipt);
            admitted=native_model_unit_push::Scope::try_arguments(state);
            const bool eligible=policy==Case::Ordinary || policy==Case::StackCopy;
            need(admitted==(eligible && !native_model_unit_push::reference()),"Model argument admission differs");
            if(!admitted)need(serial.load()==0 && state.gp==abi.gp && pc==0x136c46u && observed.empty(),
                              "Refused model arguments published a prefix");
        }
        if(!admitted) {
            native_model_draw_submission_detail::Noop before;
            native_model_draw_submission_detail::View view(state,before);
            try {view.push_arguments();}catch(const Fault&){fault=true;}
        }
        need(serial.load()==(fault?7u:21u) && fault==(policy==Case::Guard),"Model push prefix count differs");
        binding.reset();tape.finish();
        if(policy==Case::Guard)source_runtime_unregister_write_guard(bank,&owner);
        if(policy==Case::MemoryObserver)source_runtime_unregister_write_observer(bank,&owner);
        source_runtime_unregister_write_observer(bank,&receipt);
        return {state.save(),bank.checkpoint(),std::move(observed),serial.load(),pc,fault};
    };
    for(const auto policy:{Case::Ordinary,Case::StackCopy,Case::Alias,Case::OutsidePart,Case::OutsideSection,
                           Case::WrongCaller,Case::Anchor,Case::Guard,Case::MemoryObserver,Case::StoreObserver,
                           Case::EveryStore,Case::Tape,Case::Trace}) {
        const auto scalar=run(policy,false),group=run(policy,true);
        need(group.bank==scalar.bank && group.write_count==scalar.write_count && group.pc==scalar.pc &&
             group.observed==scalar.observed && group.abi.gp==scalar.abi.gp && group.abi.eflags==scalar.abi.eflags &&
             group.abi.xmm==scalar.abi.xmm,"136C4A..136CDF model argument stores or ABI differ");
    }
    std::cout<<"13 model argument comparisons passed\n";
}

void model_part_calls() {
    using namespace native_model_unit_push;
    enum class Case { Normal,Copy,Sixteen,Early,ThrowFirst,ThrowLater,WrongCaller,ContextAlias,
                      Anchor,Guard,Observer,EveryStore,Tape,Trace,Nonempty,Direction };
    struct Result {
        Outcome out;
        std::vector<std::array<std::uint32_t,27>> calls;
    };
    const auto run=[](Case policy,bool direct)->Result {
        constexpr auto sp=root+0x20u;
        const auto bp=sp+0x220u+(policy==Case::Copy?4u:0u);
        const auto model=policy==Case::Copy?sp+0x38u:sp+0x405u;
        const auto section=policy==Case::Sixteen?4u:1u,row=0x18u+4u*section;
        const auto count=policy==Case::Sixteen?16u:3u;
        SourceRuntimeMemory bank;
        bank.mount(root-0x1000u,std::vector<std::byte>(0x2000,std::byte{0x71}),
                   SourceRuntimeMemory::Access::ReadWrite,"model section");
        for(unsigned i=0;i<0x1e4u;i+=4u)put(bank,model+i,0x89ab1033u+0x445599u*i);
        put(bank,bp+4u,policy==Case::WrongCaller?0x1368f6u:0x1368f7u);
        put(bank,sp+12u,section);put(bank,sp+0x14u,section*32u);
        put(bank,sp+0x18u,0);put(bank,sp+0x1cu,section*16u);
        put(bank,sp+0x2cu,0x11121341);put(bank,sp+0x30u,0x55565781);
        put(bank,model+row,count);
        put(bank,model+row+0x30u,policy==Case::ContextAlias?sp:0x85123456u);
        put(bank,model+0x170u,policy==Case::Copy?2u:policy==Case::Sixteen?0u:0xau);
        for(unsigned i=0;i<count;++i)
            put(bank,model+0x75u+section*16u+i,policy==Case::Early || i==1u?255u:31u+i,1);
        SourceRuntimeWriteSerial serial(bank,SourceRuntimeWriteSerial::Visibility::CallBoundary);
        std::optional<SourceRuntimeWriteSerial> every;
        if(policy==Case::EveryStore)every.emplace(bank);
        struct Receipt {
            bool active;
            bool anchors(std::uint32_t at,std::size_t n)const noexcept {
                return active && at<=root && root-at<n;
            }
        } receipt{policy==Case::Anchor};
        std::vector<std::array<std::uint32_t,3>> observed;
        std::uint32_t pc=0x136bdau;
        const auto note=[&](auto at,auto bytes){observed.push_back({pc,at,std::uint32_t(bytes)});};
        source_runtime_register_write_observer(bank,&receipt,[&](auto at,auto bytes) {
            if(receipt.anchors(at,bytes))note(at,bytes);
        });
        const int owner{};
        if(policy==Case::Guard)source_runtime_register_write_guard(bank,&owner,[](auto at,auto) {
            if(at==root)throw Fault{};
        });
        if(policy==Case::Observer)source_runtime_register_write_observer(bank,&owner,note);
        SourceExecutionInputs tape;
        std::optional<SourceExecutionInputBinding> binding;
        if(policy==Case::Tape)binding.emplace(bank,tape);
        bool tracing=policy==Case::Trace;
        SourcePhysicsContactRecordObserver observer;
        SourcePhysicsContactRuntimeServices services;
        services.instruction=[](auto){throw std::runtime_error("Unexpected native section service");};
        services.instruction_cursor={&pc,&tracing,nullptr,service_sites,
            std::this_thread::get_id(),&services.instruction.target_type(),true,true};
        std::vector<std::array<std::uint32_t,27>> calls;
        const auto draw=[&](auto entry,const NativeTu15DrawUnitCall& in,NativeTu15PhysicsFrameFp& fp,
                            ArgumentUpdates* updates) {
            need(entry==sp-0x58u,"Draw caller frame moved");
            auto& packet=calls.emplace_back();
            std::copy(in.stack.begin(),in.stack.end(),packet.begin());
            packet[21]=in.geometry;packet[22]=in.instance;packet[23]=in.distance_byte;
            packet[24]=fp.control_word;packet[25]=fp.status;packet[26]=fp.mxcsr;
            const auto rewrite=[&](unsigned index,unsigned value) {
                pc=index==12u?0x2cddbu:0x2cde1u;
                if(updates)updates->write(index,value);
                else put(bank,entry+4u+4u*index,value);
            };
            NativeTu15DrawUnitDetails result;
            result.early_refusal=in.geometry==0xffffffffu;
            if(result.early_refusal)return result;
            fp.mxcsr|=0x21u;fp.status|=0x24u;
            rewrite(12u,0xaabb0000u+in.stack[3]);
            if(policy==Case::ThrowFirst || (policy==Case::ThrowLater && calls.size()==3u))throw Fault{};
            rewrite(6u,0xccdd0000u+in.stack[3]);
            result.return_word=0xab000001u;result.rectangle=calls.size()==3u;
            return result;
        };
        services.required_owner=[&](auto&,const auto& call,auto& a,const auto&) {
            need(call.target==0x2cbd0u && call.instruction==0x136ce0u && !call.tail,"Wrong draw boundary");
            NativeTu15DrawUnitCall in{a.gp[0],a.gp[1],a.gp[2],{}};
            bank.read(a.gp[4]+4u,std::as_writable_bytes(std::span(in.stack)));
            NativeTu15PhysicsFrameFp fp{a.floating_point->x87_control_word,a.x87_status,a.floating_point->mxcsr};
            const auto carry=[&]{a.x87_status=fp.status;a.floating_point->mxcsr=fp.mxcsr;};
            NativeTu15DrawUnitDetails result;
            try {result=draw(a.gp[4],in,fp,nullptr);}catch(...){carry();throw;}
            carry();
            a.gp[0]=result.return_word;a.gp[4]+=0x58u;
            for(unsigned i=1;i<4;++i) {
                if(!result.early_refusal)a.xmm[0][i]=0;
                if(result.rectangle)a.xmm[1][i]=0;
            }
        };
        State state{bank,observer,services,SourcePhysicsContactImage::TitleUpdate15};
        SourcePhysicsContactRuntimeAbi abi{};
        abi.gp={count,section,0u,row,sp,bp,model,0xabcdef01u};
        abi.eflags=policy==Case::Direction?0xed7u:0xad7u;
        abi.floating_point=SourcePhysicsFactoryFloatingPoint{0x27fu,0x5f80u};
        abi.x87_depth=policy==Case::Nonempty;abi.x87_status=1u;
        abi.xmm[0]={1,2,3,4};abi.xmm[1]={5,6,7,8};
        state.load(abi);
        native_model_draw_submission_detail::Noop hook;
        native_model_draw_submission_detail::View view(state,hook);
        bool admitted=false,fault=false;
        if(direct) {
            native_model_unit_push::Scope scope(bank,serial,services,receipt,
                [&](auto entry,const auto& in,auto& fp,auto& updates){return draw(entry,in,fp,&updates);});
            try {admitted=view.try_native_parts();}catch(const Fault&){admitted=true;fault=true;}
            const bool eligible=policy<=Case::ThrowLater && !native_model_unit_push::reference() &&
                !reference_units() && !native_mopp_ray_caller_detail::reference_words() &&
                !native_raw_x87_detail::scoped_access_reference();
            need(admitted==eligible,"Unexpected native model section admission");
            if(!admitted)need(serial.load()==0 && calls.empty() && state.gp==abi.gp &&
                              pc==0x136bdau && observed.empty(),"Refused section changed the caller");
            else need(serial.load()==6u,"Native section materialized intermediate stacks");
        }
        if(!admitted) {
            try {view.begin_parts();do view.submit();while(view.next_part());}
            catch(const Fault&){fault=true;}
        }
        binding.reset();tape.finish();
        if(policy==Case::Guard)source_runtime_unregister_write_guard(bank,&owner);
        if(policy==Case::Observer)source_runtime_unregister_write_observer(bank,&owner);
        source_runtime_unregister_write_observer(bank,&receipt);
        return {{state.save(),bank.checkpoint(),std::move(observed),serial.load(),pc,fault},std::move(calls)};
    };
    for(auto policy:{Case::Normal,Case::Copy,Case::Sixteen,Case::Early,Case::ThrowFirst,Case::ThrowLater,
                     Case::WrongCaller,Case::ContextAlias,Case::Anchor,Case::Guard,Case::Observer,Case::EveryStore,
                     Case::Tape,Case::Trace,Case::Nonempty,Case::Direction}) {
        const auto old=run(policy,false),current=run(policy,true);
        const auto& a=old.out;const auto& b=current.out;
        need(old.calls==current.calls && a.bank==b.bank && a.observed==b.observed && a.pc==b.pc &&
             a.fault==b.fault && a.abi.gp==b.abi.gp && a.abi.eflags==b.abi.eflags &&
             a.abi.xmm==b.abi.xmm && a.abi.x87_status==b.abi.x87_status &&
             a.abi.floating_point->mxcsr==b.abi.floating_point->mxcsr &&
             a.abi.floating_point->x87_control_word==b.abi.floating_point->x87_control_word,
             "Native model section inputs, writes, exit or floating point differ");
    }
    std::cout<<"16 native model section comparisons passed\n";
}
namespace rejection_run {
using Word=std::uint32_t;
namespace cluster=native_cluster_contents_detail;
namespace logic=native_cluster_contents;
using Services=SourcePhysicsContactRuntimeServices;
using Abi=SourcePhysicsContactRuntimeAbi;
constexpr Word pool=0x6d0000, entries=pool+0x1000, objects=pool+0x3000, headers=pool+0x800;
constexpr Word start=root-0x48;
struct Table {
    SourceRuntimeMemory bank;
    Word pc{};
    Services services;
    SourcePhysicsContactRecordObserver observer;
    ShadowSphereCache cache;
    Abi abi{};
    struct Watch {
        Word word{};
        Scope::ObjectRun *run{};
        mutable bool leased_arguments{};
        bool anchors(Word p,std::size_t n) const noexcept {
            // An ordinary five-word 135B60 CALL must see no previous borrow.
            if(n==20u && run && run->live())leased_arguments=true;
            return word>=p && word-p<n;
        }
    } watch;
    unsigned count;
    explicit Table(unsigned n,bool edges=false,bool auxiliary=false):count(n) {
        const auto mount=[&](Word address,Word bytes){
            bank.mount(address,std::vector<std::byte>(bytes),SourceRuntimeMemory::Access::ReadWrite,"shadow");
        };
        mount(root-4096,8192); mount(view_bank,0x6000);
        if(edges){mount(0x4eaba4,0x240);mount(0x4ecbd0,4);}else mount(0x4ea000,0x3000);
        mount(pool,0x6800);
        put(bank,0x4eabcc,3);put(bank,0x4ecbd0,pool);put(bank,pool+0x44,headers);
        put(bank,secondary_view+0x2a78,2);
        put(bank,secondary_view+0x2a7c,1);
        if(auxiliary){put(bank,secondary_view+0x2ad0,pool+0x100);put(bank,pool+0x114,0x88803456);}
        put(bank,secondary_view+0x2a68,0x3f000000);put(bank,secondary_view+0x2a6c,0x3f800000);
        put(bank,secondary_view+0x2a70,0x3e800000);put(bank,secondary_view+0x2a74,0x3fa00000);
        put(bank,logic::globals::collideable,pool+0x200);
        put(bank,logic::globals::collideable+4,pool+0x300);
        put(bank,logic::globals::noncollideable,pool+0x210);
        put(bank,logic::globals::noncollideable+4,pool+0x300);
        const unsigned first=n-n/5;
        put(bank,pool+0x200,first?0u:~0u);put(bank,pool+0x210,n>first?first:~0u);
        put(bank,pool+0x300+offsetof(logic::DataArray,datum_size),12u);
        put(bank,pool+0x300+offsetof(logic::DataArray,data),entries);
        for(unsigned i=0;i<n;++i) {
            Word data=objects+i*128;
            put(bank,entries+i*12+4,0x99880000+i);
            put(bank,entries+i*12+8,i+1==first||i+1==n?~0u:i+1);
            put(bank,headers+i*12+8,data);
            put(bank,data+6,i&1u,1);
            put(bank,data+0x50,0x41000000u+i*8u);
            put(bank,data+0x54,0xc0000000u+i*3u);
            put(bank,data+0x58,0x3e900000u);
            put(bank,data+0x5c,0x3f800000u);
        }
        put(bank,start+0x10,5);put(bank,start+0x14,0);
        put(bank,start+0x18,pool+0x1200);put(bank,pool+0x1200+0xa6e,0u,2u);
        put(bank,start+0x20,0x789abc01u);put(bank,start+0x38,secondary_view);
        abi.gp={secondary_view,31u,32u,0u,start,35u,pool+0x300,37u};
        abi.eflags=0xad7u;abi.x87_status=0x21u;abi.floating_point=SourcePhysicsFactoryFloatingPoint{0x37fu,0x1f80};
        for(unsigned i=0;i<8;++i)abi.xmm[i].fill(0x7fc00001u+i);
        services.instruction=[this](auto address){pc=address;};
        services.instruction_cursor={&pc,nullptr,nullptr,service_sites,
            std::this_thread::get_id(),&services.instruction.target_type(),true,true};
        services.required_owner=setup::Owner{&bank};
        services.required_owner_policy={&services.required_owner.target_type(),std::this_thread::get_id(),
                                        &bank,&setup::Owner::matches};
        PhysicsLiveWorldTu15::seal(services);
        source_runtime_register_write_observer(bank,&watch,[this](auto p,auto n){
            if(watch.anchors(p,n))throw Fault{};
        });
    }
    ~Table(){source_runtime_unregister_write_observer(bank,&watch);}
};
enum class Variation {
    ordinary, edges, no_aux, interrupted, changed_stamp, changed_rows, changed_owner,
    changed_trace, changed_masks, changed_fp, remount, remount_view, remount_pool, anchor, watched_after, guarded_after,
    repeated, overlap, invalid_next, invalid_stamp, body_alias, auxiliary_alias, individual,
    wrong_stack, unsealed, watched, observed, active_trace, count
};
struct Record {
    SourceRuntimeMemory::Checkpoint memory;
    std::vector<Abi> boundaries;
    std::vector<Word> itinerary, dirty;
    std::vector<SourcePhysicsContactRecordStore> observed;
    Abi abi;
    Word pc{},windows{},reused{},field_uses{},trace{};
    std::uint64_t serial{},returns{},exact{};
    std::string stop;
    bool leased_callback{};
};
struct Trace : detail::RenderVisibilityStats::Trace {
    const Scope::ObjectRun &run;
    Record &out;
    Trace(const Scope::ObjectRun &run,Record &out):run(run),out(out){}
    bool begin_memberships()noexcept override{return false;}
    void member(Word,unsigned)noexcept override{}
    void location(Word,Word,unsigned,std::array<Word,3>)noexcept override{}
    void begin(detail::RenderVisibilityStats::View)noexcept override{}
    void end()noexcept override{}
    void visit(Word,unsigned)noexcept override{++out.trace;out.leased_callback|=run.live();}
    void decision(Word,unsigned)noexcept override{}
    void queued(Word)noexcept override{}
};
Record exercise(Variation test,bool selected) {
    using enum Variation;
    Table table(13,test==edges,test!=no_aux);
    auto &bank=table.bank;
    Record out;
    Scope::ObjectRun run;
    table.watch.run=&run;
    Trace trace(run,out);
    std::optional<detail::RenderVisibilityStats::TraceScope> trace_scope;
    if(test==active_trace)trace_scope.emplace(trace);
    if(test>=interrupted && test<=guarded_after)put(bank,0x4eabd0+3*4,3u);
    if(test==repeated)put(bank,entries+5u*12+4,0x76540002);
    if(test==overlap)for(Word i=0;i<4;++i)
        put(bank,objects+3*128+0x50+i*4,std::array<Word,4>{0x3f000000,0x3f800000,0x3e800000,0x3fa00000}[i]);
    if(test==invalid_next)put(bank,entries+3*12+8,0x7fff);
    if(test==invalid_stamp)put(bank,entries+3*12+4,0x9999fffe);
    if(test==body_alias)put(bank,headers+3*12+8,root-0x80-0x50);
    if(test==auxiliary_alias)put(bank,secondary_view+0x2ad0,root-0x80-0x14);
    if(test==unsealed)table.services.immutable_instruction_cursor={};
    if(test==observed)table.observer=[&](const auto &s){out.observed.push_back(s);out.leased_callback|=run.live();};
    Word callback_key{};
    const auto watch=[&]{
        source_runtime_register_write_observer(bank,&callback_key,[&](Word p,std::size_t n){
            out.leased_callback|=run.live();
            out.itinerary.insert(out.itinerary.end(),{table.pc,p,Word(n)});
        });
    };
    if(test==watched)watch();
    try {
        SourceRuntimeWriteSerial serial(bank,SourceRuntimeWriteSerial::Visibility::CallBoundary);
        std::optional<SourceRuntimeWriteSerial> individual_writes;
        if(test==individual)individual_writes.emplace(bank);
        detail::SourceRuntimeDirtyPages pages(bank);
        ShadowLiveState state{bank,table.observer,table.services,SourcePhysicsContactImage::TitleUpdate15};
        physics_step_detail::FpScope fp(*table.abi.floating_point);
        state.load(table.abi);
        Scope scope(bank,serial,table.services,root+(test==wrong_stack?4u:0u),table.watch,&table.cache,selected?&run:nullptr);
        cluster::Kept kept{};kept.cluster=0;kept.pool=pool+0x300;kept.view=secondary_view;
        bool changed{};
        auto route=[&](ShadowLiveState &s,Word target,Word site,auto&){
            out.leased_callback|=run.live();
            auto sp=s.gp[4];
            need(target==0x135b60 && sp==start-20 && (site==0x134e2a || site==0x134ee0),"shadow run route");
            Word handle;std::memcpy(&handle,bank.view(sp+4,4).data(),4);
            out.boundaries.push_back(s.save());
            out.itinerary.insert(out.itinerary.end(),{site,handle,table.pc,Word(serial.load())});
            if((handle&0xffffu)==3u && !changed) {
                changed=true;
                if(test==interrupted)throw Fault{};
                if(test==changed_stamp)put(bank,0x4eabd0+5*4,3u);
                if(test==changed_rows) {
                    put(bank,pool+0x44,pool+0x600);
                    for(Word i=0;i<table.count;++i)put(bank,pool+0x600+i*12+8,objects+(table.count-1-i)*128);
                }
                if(test==changed_owner)table.services.required_owner=setup::Owner{nullptr};
                if(test==changed_trace)trace_scope.emplace(trace);
                if(test==remount_view || test==remount_pool) {
                    const auto address=test==remount_view?view_bank:0x4ea000u;
                    const auto bytes=bank.view(address,test==remount_view?0x6000u:0x3000u);
                    std::vector<std::byte> fresh(bytes.begin(),bytes.end());
                    bank.release(address);
                    bank.mount(address,fresh,SourceRuntimeMemory::Access::ReadWrite,"replacement fields");
                    if(test==remount_view)put(bank,secondary_view+0x2a60,0x80u);
                    else put(bank,0x4eabd0+5*4,3u);
                }
                if(test==changed_masks)put(bank,secondary_view+0x2a60,0x80u);
                if(test==changed_fp)_mm_setcsr(0x5f81u);
                if(test==remount) {
                    const auto bytes=bank.view(root-4096,8192);
                    std::vector<std::byte> fresh(bytes.begin(),bytes.end());
                    bank.release(root-4096);
                    bank.mount(root-4096,fresh,SourceRuntimeMemory::Access::ReadWrite,"new stack");
                    put(bank,start+0x10,7);
                }
                if(test==anchor)table.watch.word=sp;
                if(test==watched_after)watch();
                if(test==guarded_after)
                    source_runtime_register_write_guard(bank,&callback_key,[&](Word p,std::size_t){
                        out.leased_callback|=run.live();
                        if(p==start-20)throw Fault{};
                    });
            }
            // Keep the child boundary explicit. The ordinary 135B60
            // body has separate original-instruction coverage.
            s.gp[4]+=20;
        };
        cluster::Noop before;
        cluster::Adapter adapter{state,route,before};
        try {logic::cluster_contents::admit_cluster_objects(adapter,adapter,kept);}
        catch(const Fault&){out.stop="callback";}
        catch(const std::exception &e){out.stop=e.what();}
        need(!run.live(),"borrow escaped shadow walk");
        need(!table.watch.leased_arguments,"CALL entered under a window");
        out.serial=serial.load();out.abi=state.save();out.pc=table.pc;
        pages.drain([&](Word at){out.dirty.push_back(at);});
    } catch(...) {
        if(test==guarded_after)source_runtime_unregister_write_guard(bank,&callback_key);
        if(test==watched || test==watched_after)source_runtime_unregister_write_observer(bank,&callback_key);
        throw;
    }
    if(test==guarded_after)source_runtime_unregister_write_guard(bank,&callback_key);
    if(test==watched || test==watched_after)source_runtime_unregister_write_observer(bank,&callback_key);
    const auto &counts=table.cache.counts(ShadowSphereCache::Caller::Object);
    out.returns=counts.object_returns;out.exact=counts.object_exact;
    out.windows=run.windows;out.reused=run.reused;out.field_uses=run.field_uses;
    out.memory=bank.checkpoint();
    return out;
}
void verify() {
    using enum Variation;
    const auto same=[](const Abi&a,const Abi&b) {
        return a.gp==b.gp && a.eflags==b.eflags && a.fs_base==b.fs_base &&
            a.xmm==b.xmm && a.x87_status==b.x87_status && a.x87_depth==b.x87_depth &&
            a.x87==b.x87 && a.floating_point->x87_control_word==b.floating_point->x87_control_word &&
            a.floating_point->mxcsr==b.floating_point->mxcsr;
    };
    namespace admission=native_object_admission_detail;
    const bool enabled=!native_cluster_contents_detail::reference_object_call() &&
        !ShadowSphereCache::reference() && !ShadowSphereCache::reference_refresh() &&
        !native_raw_x87_detail::scoped_access_reference() &&
        !admission::reference() && !admission::reference_push_io() && !admission::reference_geometry_scope() &&
        !admission::reference_stack_io() && !admission::reference_queue_store_io() &&
        !native_geometry_visibility_detail::reference() && !native_geometry_visibility_detail::reference_frustum_scope() &&
        !std::getenv("HALO2_REFERENCE_OBJECT_ADMISSION_SAVES") &&
        !std::getenv("HALO2_REFERENCE_SHADOW_OBJECT_RETURNS") &&
        !std::getenv("HALO2_REFERENCE_SHADOW_OBJECT_RUN") &&
        !std::getenv("HALO2_REFERENCE_SHADOW_REJECTION_STACK") &&
        !detail::RenderVisibilityStats::enabled();
    unsigned windows{},reused{},faults{};
    for(unsigned i=0;i<unsigned(Variation::count);++i) {
        const auto test=Variation(i);
        try {
            auto original=exercise(test,false);
            auto candidate=exercise(test,true);
            const bool fields=std::getenv("HALO2_REFERENCE_SHADOW_OBJECT_FIELDS")==nullptr;
            need(!original.field_uses && candidate.field_uses==(fields?candidate.reused:0u),"wrong shadow field lifetime");
            need(!original.leased_callback && !candidate.leased_callback,"callback ran under a window");
            need(original.memory==candidate.memory && original.pc==candidate.pc &&
                original.dirty==candidate.dirty && original.serial==candidate.serial &&
                original.itinerary==candidate.itinerary && original.observed==candidate.observed &&
                original.returns==candidate.returns && original.exact==candidate.exact && original.trace==candidate.trace &&
                original.stop==candidate.stop && same(original.abi,candidate.abi) &&
                std::equal(original.boundaries.begin(),original.boundaries.end(),
                           candidate.boundaries.begin(),candidate.boundaries.end(),same),"different shadow run result");
            if(test==interrupted || test==anchor || test==guarded_after || test==invalid_next)
                need(!candidate.stop.empty(),"missing shadow run fault");
            else need(candidate.stop.empty(),"unexpected shadow run fault");
            if(enabled && (test==ordinary || test==edges || test==repeated || test==no_aux))
                need(candidate.windows==1 && candidate.reused==12 && candidate.serial==390,"unshared shadow stack");
            if(!enabled || test==active_trace || test==observed || test==watched ||
               test==wrong_stack || test==unsealed || test==individual)
                need(!candidate.windows && !candidate.reused,"unsafe reuse");
            if(enabled && (test==changed_stamp || test==remount_pool))
                need(candidate.windows==3 && candidate.reused==8,"missed changed stamp");
            if(enabled && (test==changed_rows || test==remount || test==changed_fp))
                need(candidate.windows==2 && candidate.reused==10,"wrong restarted shadow run");
            if(enabled && (test==changed_trace || test==changed_owner || test==changed_masks || test==remount_view || test==watched_after))
                need(candidate.windows==1 && candidate.reused==2,"missed observer or owner transition");
            if(test==active_trace)need(candidate.trace==13,"missing trace visits");
            faults+=!candidate.stop.empty();
            windows+=candidate.windows;reused+=candidate.reused;
        }catch(const std::exception&e) {
            std::cerr<<"Shadow walk case "<<i<<" failed: "<<e.what()<<'\n';
            throw;
        }
    }
    std::cout<<unsigned(Variation::count)<<" shadow query runs, "<<windows<<" windows, "<<reused<<" shared, "<<faults<<" stops\n";
}


} // namespace rejection_run
} // namespace

int main() try {
    rejection_run::verify();
    render_object_rows();
    model_scalar_stores();
    resident_model_sections();
    model_submission_defaults();
    model_submission_copies();
    model_unit_pushes();
    model_part_calls();
    setup::compare();
    compare_shadow_frustums();
    compare_shadow_saves();
    compare_shadow_spheres();
    compare_shadow_rejection_fp();
    compare_shadow_object_calls();
    shadow_receiver();
    shadow_context();
    compare(false,0,Policy::Ordinary);
    compare(false,1,Policy::Ordinary);
    compare(false,512,Policy::Ordinary);
    compare(true,0,Policy::Ordinary);
    compare(true,1,Policy::Ordinary);
    compare(true,6,Policy::Ordinary);
    for(const auto policy:{Policy::GuardFault,Policy::MemoryObserver,Policy::StoreObserver,
            Policy::Tape,Policy::WrongFrame,Policy::Backward}) {
        compare(false,12,policy);
        compare(true,1,policy);
    }
    compare(true,1,Policy::Overlap);
    std::cout<<"19 receiver transfer comparisons passed\n";
    for(unsigned row=0;row<6;++row)compare_camera_clear(0xc3e51u,row,Policy::Ordinary);
    compare_camera_clear(0xc45d4u,0,Policy::Ordinary);
    compare_camera_clear(0xc3e51u,6,Policy::Ordinary,false);
    compare_camera_clear(0xc45d4u,1,Policy::Ordinary,false);
    for(const auto policy:{Policy::Backward,Policy::WrongFrame,Policy::GuardFault,Policy::MemoryObserver,Policy::StoreObserver})
        compare_camera_clear(0xc3e51u,0,policy);
    std::cout<<"14 camera REP comparisons passed\n";
    return 0;
} catch(const std::exception &error) {
    std::cerr<<error.what()<<'\n';
    return 1;
}
