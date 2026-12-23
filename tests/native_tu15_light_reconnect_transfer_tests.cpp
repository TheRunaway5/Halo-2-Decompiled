// Compare full C0F60 before/after the C100F transfer with the live
// light_caller_native ABI and genuine placement factory. The detach child
// can deliberately invalidate permissions or replace the attachment.
#include "physics/runtime/native_tu15_light_reconnect_transfer_kernel.hpp"
#include "physics/runtime/native_tu15_object_subtree.hpp"
#include "halo2/cache.hpp"
#include "halo2/native_tu15_data_array_delete.hpp"
#include "halo2/detail/source_runtime_dirty_pages.hpp"
#include "halo2/detail/source_runtime_excluded_writes.hpp"
#include "halo2/detail/source_runtime_word_watch.hpp"
#include "before.hpp"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>
#include <map>
#include <nlohmann/json.hpp>
#include <random>

namespace {
using namespace halo2;
using namespace halo2::physics_world_runtime_detail;
namespace transfer=native_light_reconnect_transfer;
using Word=std::uint32_t;
using Json=nlohmann::json;
using Services=SourcePhysicsWorldRuntimeServices;
using Abi=SourcePhysicsWorldRuntimeAbi;
using Serial=SourceRuntimeWriteSerial;
using Observer=SourcePhysicsContactRecordObserver;
using Store=SourcePhysicsContactRecordStore;
using Lease=SourceRuntimeNativeWriteLease;
constexpr std::array sites{0x38846eu,0x21f590u,0x33b595u};
constexpr Word stack=0x600f0000u,base=stack-8192u,body=0x61001000u;
constexpr Word caller=0x8400000bu;
void check(bool ok,const char *message) {if(!ok)throw std::runtime_error(message);}
bool reference_stores() {
    for(const auto *name:{"HALO2_REFERENCE_WARM_SCALAR_STORE","HALO2_REFERENCE_DIRECT_WRITE_FUSION",
                         "HALO2_REFERENCE_WRITE_DISPATCH"})
        if(const auto *value=std::getenv(name);value && *value)return true;
    return false;
}
void check_lease(const Lease &lease) {
    if(const auto *value=std::getenv("HALO2_REFERENCE_WRITE_DISPATCH");value && *value)
        check(!lease && lease.refusal()==SourceRuntimeNativeWriteRefusal::ReferenceDispatch,
              "Reference dispatch unexpectedly granted a lease");
    else check(bool(lease),"Failed to establish test lease");
}
std::vector<std::byte> decode(const std::string &hex) {
    const auto digit=[](char c){return c>='a'?c-'a'+10:c-'0';};
    std::vector<std::byte> data;
    data.reserve(hex.size()/2);
    for(std::size_t i=0;i<hex.size();i+=2)data.push_back(std::byte((digit(hex[i])<<4)|digit(hex[i+1])));
    return data;
}
bool same(const Abi &l,const Abi &r) {
    return l.gp==r.gp && l.xmm==r.xmm && l.eflags==r.eflags && l.fs_base==r.fs_base &&
        l.x87_depth==r.x87_depth && l.x87_status==r.x87_status && l.x87==r.x87 &&
        l.active_mmx.has_value()==r.active_mmx.has_value() &&
        (!l.active_mmx || (l.active_mmx->physical==r.active_mmx->physical &&
                           l.active_mmx->known_mask==r.active_mmx->known_mask)) &&
        l.floating_point->x87_control_word==r.floating_point->x87_control_word &&
        l.floating_point->mxcsr==r.floating_point->mxcsr;
}
namespace original {
Word sign_extend(Word x,unsigned n) {
    check(n==2,"Unexpected sign extension");
    return Word(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(x))));
}
#include "subtree/subtree_bbd10.inc"
namespace unlink_light {
void dispatch(WorldState &s,Word target,Word site,bool tail) {
    check(!tail && target==0x16e8a0u && (site==0x1d3121u || site==0x1d3160u),"Unexpected detach owner");
    auto abi=s.save();
    native_tu15_data_array_delete_abi(s.memory,abi,s.observe);
    s.load(abi);
}
#include "subtree/subtree_1d30f0.inc"
#include "subtree/subtree_c5250.inc"
}
void run_c3750(WorldState &){throw std::logic_error("Unexpected placement");}
void run_c5250(WorldState &s);
#include "subtree/subtree_c0f60.inc"
#include "subtree/subtree_c0f60_reference.inc"
namespace before {
#include "subtree/subtree_c0f60_before.inc"
}
namespace bound {
#include "subtree/subtree_c0f60_observed.inc"
}
}
enum class Route { before, direct, original };
template<Route route> void invoke(WorldState &s) {
    if constexpr(route==Route::original)original::run_c0f60(s);
    else if constexpr(route==Route::before)original::before::run_c0f60(s);
    else original::bound::run_c0f60(s);
}
enum class Case {
    tick, placement, motion, reconnect, journal, factory_fault, placement_fault, marker_fault, placement_marker_fault, observed, watched, guard, reject_light,
    reject_resume, mutate_light, mutate_resume, serial, anchored, short_stack, split, shifted, trace, nested,
    foreign_lease, unannounced_lease, missing_journal, df, no_cursor, stale_services, x87, mmx, cross_page,
    detach, detach_owner, detach_receipt, detach_wrapped, detach_policy, detach_capture, detach_watch, detach_guard,
    detach_trace, detach_executor, detach_fault, detach_lost, detach_restore, detach_depth, detach_cursor
};
struct Result {
    Abi abi;
    SourceRuntimeMemory::Checkpoint memory;
    std::vector<Store> observed;
    std::vector<Word> events,pages;
    std::string fault;
    std::uint64_t writes{},native{},hits{};
    Word cursor{},external{},residue{},return_pc{};
    std::uint16_t hardware_flags{};
};
struct Fixture {
    SourceRuntimeMemory bank;
    Services services;
    Observer observe;
    Word pc{},light{};
    Case test{};
    bool trace{},trace2{},guarded{},watched{},journal{},anchored{},changing{},active=true;
    unsigned execution_depth=1;
    bool nested_caller_frame{};
    struct Stats {
        std::uint64_t native{};
        std::map<Word,std::uint64_t> sites;
    }light_caller_stats;
    SourcePhysicsFactoryFloatingPoint fp{0x27f,0x1f80};
    Result result;
    Abi initial{};
    halo2::detail::SourceRuntimeWordWatch receipt{[this](Word at,std::size_t n){
        result.events.insert(result.events.end(),{pc,at,Word(n)});
    }};
    bool registered{};
#include "world_light.inc"
    void put(Word at,Word value){bank.write(at,std::as_bytes(std::span(&value,1)));}
    struct Required {
        Fixture *self;
        const void *identity=self;
        static bool matches(const Services::RequiredOwner &fn,const void *expected) noexcept {
            const auto *actual=fn.target<Required>();
            return actual && actual->identity==expected && actual->self==expected;
        }
        void operator()(SourcePhysicsContactMemory &memory,const SourcePhysicsContactRuntimeCall &call,
                        Abi &abi,const Observer &)const {
            auto &f=*self;
            ++f.result.external;
            check(!call.tail && &memory==&f.bank && call.target==0xc4d30u && call.instruction==0xc100fu,
                  "Unexpected required owner");
            ++f.light_caller_stats.sites[call.instruction];
            f.pc=call.target;
            f.light_caller_native(memory,call,abi);
            ++f.light_caller_stats.native;
        }
    };
    static bool valid_frame_transfer(const void *ctx,const transfer::Owner &owner,const Services &bound)noexcept {
        const auto &f=*static_cast<const Fixture *>(ctx);
        return f.active && &f.services==&bound && owner.receipts==ctx && &f.pc==&owner.cursor &&
               &owner.bank==&f.bank && Required::matches(bound.required_owner,ctx);
    }
    ~Fixture(){
        if(registered)source_runtime_unregister_write_observer(bank,this);
        if(journal)source_runtime_unregister_write_observer(bank,&journal);
        if(watched)source_runtime_unregister_write_observer(bank,&result);
        if(guarded)source_runtime_unregister_write_guard(bank,this);
    }
    void watch() {
        source_runtime_register_write_observer(bank,&result,[this](Word at,std::size_t bytes) {
            result.events.insert(result.events.end(),{pc,at,Word(bytes)});
        });
        watched=true;
    }
    void guard() {
        source_runtime_register_write_guard(bank,this,[this](Word at,std::size_t bytes) {
            result.events.insert(result.events.end(),{pc,at,Word(bytes)});
            if(test==Case::reject_light && pc==0xc100eu)throw std::runtime_error("Light save refused");
            if((test==Case::reject_resume || test==Case::detach_guard) && pc==0xc100fu)
                throw std::runtime_error("Return save refused");
            if(!changing && test==Case::mutate_light && pc==0xc100fu) {
                changing=true;put(stack-20u,light);changing=false;
            }
        });
        guarded=true;
    }
    void detach(WorldState &s) {
        check(s.pop()==0xc1004u,"Wrong detach slot");
        put(body+0x204u,test==Case::detach_fault?0xfffeu:light);
        switch(test) {
        case Case::detach_owner:active=false;break;
        case Case::detach_depth:execution_depth=2;break;
        case Case::detach_receipt:anchored=true;break;
        case Case::detach_wrapped:services.required_owner=[wrapped=Required{this}](auto &&...args){wrapped(args...);};break;
        case Case::detach_policy:services.required_owner_policy.owner=&result;break;
        case Case::detach_executor:services.required_owner_policy.executor={};break;
        case Case::detach_capture:services.required_owner=Required{this,&result};break;
        case Case::detach_watch:watch();break;
        case Case::detach_guard:guard();break;
        case Case::detach_trace:trace2=true;break;
        case Case::detach_lost:services.required_owner={};break;
        case Case::detach_restore:bank.restore(bank.checkpoint());break;
        case Case::detach_cursor:services.instruction_cursor.callback_type=nullptr;break;
        default:break;
        }
    }
    void setup(const Json &row,Case use) {
        test=use;light=row.at("light");
        constexpr auto access=SourceRuntimeMemory::Access::ReadWrite;
        for(const auto &piece:row.at("banks")) {
            auto bytes=decode(piece.at("before"));
            const auto address=piece.at("address").get<Word>();
            if((test==Case::marker_fault || test==Case::placement_marker_fault) && address==0x1500000u) {
                // C4D30 publishes the marker position and target X before
                // writing target Y. Keep those earlier effects on failure.
                const auto cut=0x9100u+0x110u*(light&0xffffu)+0x94u;
                check(cut+4u<bytes.size(),"Missing marker target");
                bank.mount(address,std::span(bytes).first(cut),access,"light prefix");
                bank.mount(address+cut,std::span(bytes).subspan(cut,4u),
                           SourceRuntimeMemory::Access::ReadOnly,"target Y");
                bank.mount(address+cut+4u,std::span(bytes).subspan(cut+4u),access,"light remainder");
            } else bank.mount(address,bytes,access,"placement light");
        }
        const std::vector<std::byte> scratch(12288,std::byte{0xa5});
        if(test==Case::split) {
            constexpr Word cut=stack-20u-base;
            bank.mount(base,std::span(scratch).first(cut),access,"low stack");
            bank.mount(base+cut,std::span(scratch).subspan(cut),access,"high stack");
        } else bank.mount(base,scratch,access,"stack");
        const auto sp=test==Case::cross_page?stack+20u:stack-(test==Case::shifted?2u:0u);
        const bool detach=test>=Case::detach;
        // BE959 asks both detach and reconnect. BA763 asks for reconnect
        // only. Both first check the real BBD10 object and parent flags.
        const bool moving=test==Case::motion,presenting=test==Case::reconnect;
        put(body+0x14u,~0u);
        put(sp,presenting?0xba768u:0xbe95eu);put(sp+4u,caller);put(sp+8u,detach || moving);
        put(sp+12u,1);put(sp+16u,0);put(sp+20u,!moving && !presenting);
        if(detach || test==Case::mutate_light || test==Case::factory_fault || test==Case::placement_fault)
            put(body+0x204u,0xfffeu);
        std::mt19937 rng(0xc100fu+row.at("index").get<Word>());
        for(auto &reg:initial.gp)reg=rng();
        for(auto &lane:initial.xmm)for(auto &word:lane)word=rng();
        initial.eflags=0x202u|(rng()&0x8d5u)|(test==Case::df?0x400u:0u);
        initial.fs_base=rng();
        initial.gp[4]=sp;
        initial.floating_point=SourcePhysicsFactoryFloatingPoint{
            std::uint16_t(0x7fu|((rng()%3u+1u)<<8u)|(rng()&0xc00u)),Word(0x1f80u|(rng()&0xe07fu))};
        initial.x87_status=std::uint16_t(rng()&0x7f3fu);
        if(test==Case::x87) {initial.x87_depth=1;initial.x87[0]=-3.5L;}
        if(test==Case::mmx) {
            initial.x87_status&=~0x3800u;
            auto &alias=initial.active_mmx.emplace();alias.known_mask=1;
            alias.physical[0].fill(std::byte{0xa5});
        }
        source_runtime_register_write_observer(bank,this,std::ref(receipt));registered=true;
        if(test==Case::trace)trace=true;
        if(test==Case::anchored)anchored=true;
        if(test==Case::nested)nested_caller_frame=true;
        if(test==Case::observed)observe=[this](const Store &event){result.observed.push_back(event);};
        if(test==Case::watched)watch();
        if(test>=Case::guard && test<=Case::mutate_light)guard();
        if(test==Case::journal || test==Case::reconnect || test==Case::placement_marker_fault) {
            source_runtime_register_write_observer(bank,&journal,halo2::detail::SourceRuntimeExcludedWrites(base,stack+4096u,[this](Word at,std::size_t bytes){
                if(at<base || at+bytes>stack+4096u)result.events.insert(result.events.end(),{pc,at,Word(bytes)});
            }));
            journal=true;
        }
        services.instruction=[this](Word next){
            pc=next;
            if((trace || trace2) && (next==0xc100eu || next==0xc100fu))
                result.events.insert(result.events.end(),{next,0u,0u});
        };
        if(test!=Case::no_cursor)services.instruction_cursor={&pc,&trace,&trace2,sites,std::this_thread::get_id(),
                                      &services.instruction.target_type(),true,true};
        services.required_owner=Required{this};
        services.required_owner_policy={&services.required_owner.target_type(),std::this_thread::get_id(),
                                        this,&Required::matches};
        if(test==Case::mutate_resume)
            services.required_owner=[this](auto &m,const auto &c,Abi &a,const auto &o) {
                put(a.gp[4],0xdeadbeefu);Required{this}(m,c,a,o);
            };
    }
    transfer::Owner authority(Serial &counter) {
        return {bank,counter,this,pc,test==Case::short_stack?stack-20u:base,stack+4096u,
            [](const void *p,Word,std::size_t) noexcept {return !static_cast<const Fixture *>(p)->anchored;}};
    }
    template<Route route> Result run(const Json &row,Case use) {
        setup(row,use);
        Serial counter(bank,Serial::Visibility::CallBoundary);
        std::optional<Serial> watch;
        if(test==Case::serial)watch.emplace(bank);
        halo2::detail::SourceRuntimeDirtyPages dirty(bank);
        const auto writes=counter.load();
        auto backup=services;
        WorldState state{bank,observe,services,SourcePhysicsContactImage::TitleUpdate15};
        auto execute=[&](const Lease *lease,const void *key){
            std::optional<transfer::Scope> scope;
            if constexpr(route==Route::direct)
                scope.emplace(authority(counter),test==Case::stale_services?backup:services,*this,lease,key);
            state.load(initial);
            try {invoke<route>(state);}
            catch(const std::exception &ex){result.fault=ex.what();}
            result.abi=state.save();
            asm volatile("fnstsw %0":"=m"(result.hardware_flags)::"memory");
            _mm_setcsr(0x1f80);
        };
        constexpr std::array range{SourceRuntimeNativeWriteRange{base,12288}};
        if(test==Case::placement || test==Case::journal || test==Case::reconnect || test==Case::placement_fault ||
           test==Case::placement_marker_fault || test==Case::unannounced_lease || test==Case::missing_journal) {
            auto lease=Lease::for_call_boundary(bank,range,counter,std::array<const void *,2>{this,&journal});
            check_lease(lease);
            if(test==Case::unannounced_lease)execute(nullptr,nullptr);
            else execute(&lease,test==Case::missing_journal?nullptr:&journal);
        } else if(test==Case::foreign_lease) {
            SourceRuntimeMemory other;
            Serial other_counter(other,Serial::Visibility::CallBoundary);
            auto lease=Lease::for_call_boundary(other,range,other_counter);
            check_lease(lease);
            execute(&lease,&journal);
        } else execute(nullptr,nullptr);
        check(!transfer::Provider::current,"Escaped provider");
        result.memory=bank.checkpoint();result.writes=counter.load()-writes;result.cursor=pc;
        result.native=light_caller_stats.native;result.hits=light_caller_stats.sites[0xc100fu];
        result.residue=word(bank,initial.gp[4]-20u);result.return_pc=word(bank,initial.gp[4]-24u);
        dirty.drain([&](Word at){result.pages.push_back(at);});
        return std::move(result);
    }
};

void original::run_c5250(WorldState &s) {
    auto *required=s.services.required_owner.target<Fixture::Required>();
    check(required,"Missing detach context");
    if(required->self->test==Case::motion)unlink_light::run_c5250(s);
    else required->self->detach(s);
}
struct Summary {
    std::uint64_t cases{},faults{},direct{},fallback{},ordered{},writes{},factory{},raw{},late{};
    void compare(const Json &row,Case test) {
        const bool marker_fault=test==Case::marker_fault || test==Case::placement_marker_fault;
        if(marker_fault && !row.at("marker").get<bool>())return;
        const auto ordinary=Fixture().run<Route::before>(row,test);
        const auto actual=Fixture().run<Route::direct>(row,test);
        const auto equal=[&](const Result &expected){
            return same(expected.abi,actual.abi) && expected.memory==actual.memory &&
                   expected.hardware_flags==actual.hardware_flags && expected.hits==actual.hits &&
                   expected.native==actual.native && expected.observed==actual.observed &&
                   expected.events==actual.events && expected.fault==actual.fault &&
                   expected.cursor==actual.cursor && expected.writes==actual.writes && expected.pages==actual.pages;
        };
        if(!equal(ordinary)) {
            std::cerr<<"case "<<int(test)<<" register "<<same(ordinary.abi,actual.abi)
                <<" memory "<<(ordinary.memory==actual.memory)<<" stores "<<ordinary.writes<<'/'<<actual.writes
                <<" cursor "<<std::hex<<ordinary.cursor<<'/'<<actual.cursor<<std::dec
                <<" fault "<<ordinary.fault<<'/'<<actual.fault<<'\n';
            throw std::runtime_error("Light reconnect changed");
        }
        const bool fault=marker_fault || test==Case::reject_light || test==Case::reject_resume || test==Case::mutate_resume ||
            test==Case::factory_fault || test==Case::placement_fault || test==Case::detach_guard ||
            test==Case::detach_lost || test==Case::detach_fault || test==Case::x87 || test==Case::mmx;
        if(fault!=!actual.fault.empty()) {
            std::cerr<<"case "<<int(test)<<" unexpected result "<<actual.fault<<'\n';
            throw std::runtime_error("Unexpected fault");
        }
        if(!fault) {
            const auto translated=Fixture().run<Route::original>(row,test);
            if(!equal(translated)) {
                std::cerr<<"case "<<int(test)<<" vs translated regs "<<same(translated.abi,actual.abi)
                    <<" memory "<<(translated.memory==actual.memory)
                    <<" events "<<(translated.events==actual.events)<<" flags "<<std::hex
                    <<translated.hardware_flags<<'/'<<actual.hardware_flags<<std::dec<<'\n';
                throw std::runtime_error("Raw C0F60 mismatch");
            }
            ++raw;
            check(actual.native==1 && actual.hits==1 && ordinary.external==1,"Light caller not exercised");
            check(actual.residue==row.at("light").get<Word>() && actual.return_pc==0xc1014u,"Missing dead words");
        }
        const bool allowed=(test<=Case::placement_marker_fault || test==Case::detach || test==Case::detach_fault ||
                            test==Case::detach_restore) && !transfer::reference() && !reference_stores();
        if((allowed && ordinary.external!=1) || actual.external!=(allowed?0:ordinary.external)) {
            std::cerr<<"case "<<int(test)<<" required "<<ordinary.external<<'/'<<actual.external<<'\n';
            throw std::runtime_error("Unexpected reconnect route");
        }
        if(test==Case::trace || test==Case::detach_trace) {
            // Reference dispatch can also emit write receipts. The full
            // interleaved sequence was compared above, including those writes.
            std::vector<Word> callbacks;
            for(std::size_t i=0;i<actual.events.size();i+=3u)
                if(actual.events[i+2u]==0u) callbacks.push_back(actual.events[i]);
            check(callbacks==std::vector<Word>{0xc100eu,0xc100fu},
                  "Live trace missed a reconnect push");
        }
        if(allowed && fault) {
            check(actual.abi.gp[4]==stack-24u && actual.cursor==0xc4d30u &&
                  actual.residue==(marker_fault?row.at("light").get<Word>():0xfffeu) &&
                  actual.return_pc==0xc1014u && actual.native==0 && actual.hits==1,"Exception residue lost");
            if(marker_fault) {
                check(actual.writes>6u,"Missing prior marker stores");++late;
            }
            ++factory;
        }
        ++cases;faults+=fault;direct+=allowed;fallback+=!allowed;
        ordered+=actual.observed.size()+actual.events.size()/3u;writes+=actual.writes;
    }
};

unsigned call_pair_checks() {
    SourceRuntimeMemory bank,other;
    constexpr auto rw=SourceRuntimeMemory::Access::ReadWrite;
    auto words=std::make_shared<std::array<Word,2048>>();
    auto storage=std::make_shared<SourceRuntimeMemoryBacking>(words,std::as_writable_bytes(std::span(*words)));
    bank.mount(stack-4096u,storage,rw,"paired stack");
    Serial counter(bank,Serial::Visibility::CallBoundary),foreign(other,Serial::Visibility::CallBoundary);
    halo2::detail::SourceRuntimeDirtyPages dirty(bank);
    auto pages=[&]{
        std::vector<Word> marked;dirty.drain([&](Word p){marked.push_back(p);});return marked;
    };
    Word pc=0xc100cu;
    unsigned checks=0;
    auto warm=[&]{bank.write(stack+128u,std::as_bytes(std::span(&pc,1)));pages();};
    auto attempt=[&](bool accepted,Word top=stack,const Lease *parent=nullptr,Word *at=nullptr,
                     const Serial *owner=nullptr) {
        ++checks;
        if(reference_stores())accepted=false;
        const auto before=bank.checkpoint();
        const auto writes=counter.load();
        auto &cursor=at?*at:pc;
        const auto saved=cursor;
        const bool pushed=Lease::try_push_call_pair(bank,top,cursor,{0xc100eu,0x81234567u},
            {0xc100fu,0xc1014u},owner?*owner:counter,parent);
        if(pushed!=accepted) {
            std::cerr<<"pair check "<<checks<<" accepted "<<pushed<<'\n';
            throw std::runtime_error("Wrong pair admission");
        }
        if(!accepted) {
            check(cursor==saved && bank.checkpoint()==before && counter.load()==writes && pages().empty(),
                  "Partial pair refusal");return;
        }
        check(cursor==0xc100fu && counter.load()==writes+2u &&
              r(bank,top-4u,4)==0x81234567u && r(bank,top-8u,4)==0xc1014u,"Bad pair publication");
        std::vector<Word> expected{(top-8u)&~4095u};
        if(expected.front()!=((top-4u)&~4095u))expected.push_back((top-4u)&~4095u);
        check(pages()==expected,"Bad dirty pages");
        pc=0xc100cu;
    };
    attempt(false);warm();attempt(true);attempt(true,stack+4u);
    attempt(false,4u);attempt(false,stack-1u);attempt(false,0x80000004u);
    attempt(false,stack,nullptr,&(*words)[1022]);attempt(false,stack,nullptr,&(*words)[1023]);
    attempt(false,stack,nullptr,nullptr,&foreign);
    {SourceRuntimePolicyHold hold(bank);attempt(false);}
    {SourceRuntimePolicyChange changing(bank);attempt(false);}
    constexpr std::array ranges{SourceRuntimeNativeWriteRange{stack-4096u,8192u}};
    {
        const auto lease=Lease::for_call_boundary(bank,ranges,counter);
        check_lease(lease);
        attempt(false);attempt(true,stack,&lease);
        std::thread worker([&]{warm();attempt(false,stack,&lease);});worker.join();
    }
    {
        const auto lease=Lease::for_call_boundary(other,ranges,foreign);
        check_lease(lease);attempt(false,stack,&lease);
    }
    {
        Serial subscriber(bank);
        warm();attempt(false);
    }
    int seen{};
    const auto observe=[&](Word,std::size_t){++seen;};
    halo2::detail::SourceRuntimeWordWatch receipt(observe);
    source_runtime_register_write_observer(bank,&receipt,std::ref(receipt));
    attempt(false);warm();attempt(true);
    receipt.reset(std::array{stack-4u});attempt(false);receipt.reset();
    attempt(false,stack+4u);
    source_runtime_register_write_observer(bank,&seen,
        halo2::detail::SourceRuntimeExcludedWrites(stack-4u,stack+4096u,observe));
    warm();attempt(false);
    source_runtime_unregister_write_observer(bank,&seen);
    source_runtime_unregister_write_observer(bank,&receipt);
    source_runtime_register_write_guard(bank,&seen,observe,stack-4u);
    warm();seen=0;attempt(false);
    source_runtime_unregister_write_guard(bank,&seen);
    check(seen==0,"Admission called user guard");
    warm();attempt(true);
    bank.release(stack-4096u);
    bank.mount(stack-4096u,std::vector<std::byte>(4092u),rw,"return only");
    bank.mount(stack-4u,std::vector<std::byte>(4100u),rw,"argument only");
    warm();attempt(false);
    bank.release(stack-4096u);bank.release(stack-4u);
    bank.mount(stack-4096u,std::vector<std::byte>(4096u),SourceRuntimeMemory::Access::ReadOnly,"read-only");
    bank.mount(stack,std::vector<std::byte>(4096u),rw,"high");
    warm();attempt(false);
    return checks;
}

double median(std::vector<double> values) {
    std::sort(values.begin(),values.end());return values[values.size()/2u];
}
template<Route route> double batch(Fixture &f,bool presentation,Word calls,Serial &serial) {
    WorldState state{f.bank,f.observe,f.services,SourcePhysicsContactImage::TitleUpdate15};
    const auto run=[&](const Lease *lease,const void *key) {
        std::optional<transfer::Scope> current;
        if constexpr(route==Route::direct)current.emplace(f.authority(serial),f.services,f,lease,key);
        state.load(f.initial);
        const auto begin=std::chrono::steady_clock::now();
        for(Word i=0;i<calls;++i) {
            state.gp=f.initial.gp;
            invoke<route>(state);
        }
        const auto end=std::chrono::steady_clock::now();
        f.result.abi=state.save();_mm_setcsr(0x1f80);
        return std::chrono::duration<double,std::nano>(end-begin).count()/calls;
    };
    if(!presentation)return run(nullptr,nullptr);
    const auto lease=Lease::for_call_boundary(f.bank,std::array{SourceRuntimeNativeWriteRange{base,12288}},
        serial,std::array<const void *,2>{&f,&f.journal});
    check(bool(lease),"Missing timing lease");return run(&lease,&f.journal);
}
Json bench(const Json &row,bool presentation,Word rounds,Word calls) {
    check(!transfer::reference() && !transfer::metrics(),"Disable references and counters for timing");
    const auto test=presentation?Case::reconnect:Case::motion;
    Fixture a,b;
    a.setup(row,test);b.setup(row,test);
    // The placement journal ignores scratch. Avoid allocating a store log
    // during a timing trial. Keep its inert policy slot and real dispatch.
    for(auto *f:{&a,&b})if(presentation) {
        source_runtime_unregister_write_observer(f->bank,&f->journal);
        source_runtime_register_write_observer(f->bank,&f->journal,
            halo2::detail::SourceRuntimeExcludedWrites(base,stack+4096u,[](Word,std::size_t){}));
    }
    Serial a_counter(a.bank,Serial::Visibility::CallBoundary),b_counter(b.bank,Serial::Visibility::CallBoundary);
    const auto before=[&]{return batch<Route::before>(a,presentation,calls,a_counter);};
    const auto direct=[&]{return batch<Route::direct>(b,presentation,calls,b_counter);};
    std::vector<double> old_ns,new_ns,delta,ratio;
    before();direct();
    for(Word i=0;i<rounds;++i) {
        double x{},y{};
        if(i&1u){x=before();y=direct();}else{y=direct();x=before();}
        old_ns.push_back(x);new_ns.push_back(y);delta.push_back(x-y);ratio.push_back(y/x);
    }
    const auto expected=(rounds+1u)*calls;
    check(a.result.external==expected && b.result.external==0 &&
          a.light_caller_stats.native==expected && b.light_caller_stats.native==expected,
          "Timing route changed");
    check(a.bank.checkpoint()==b.bank.checkpoint() && a_counter.load()==b_counter.load() &&
          same(a.result.abi,b.result.abi) && a.pc==b.pc,"Timing residue changed");
    return Json{{"index",row.at("index")},{"flags",row.at("flags")},{"kind",row.at("kind")},
                {"placement",presentation},{"rounds",rounds},{"calls_per_round",calls},
                {"stores_per_call",double(a_counter.load())/expected},{"old_ns",median(old_ns)},
                {"direct_ns",median(new_ns)},{"saved_ns",median(delta)},{"ratio",median(ratio)}};
}

} // namespace
int main(int argc,char **argv) try {
    check(argc>=2,"cases.jsonl required");
    std::ifstream samples(argv[1]);std::string line;Summary summary;
    if(argc>=3) {
        const auto rounds=argc>=4?Word(std::stoul(argv[3])):17u;
        const auto calls=argc>=5?Word(std::stoul(argv[4])):4096u;
        while(std::getline(samples,line)) {
            const auto row=Json::parse(line);
            try {
                for(bool presentation:{false,true})std::cout<<bench(row,presentation,rounds,calls)<<std::endl;
            } catch(...) {std::cerr<<"timing sample "<<row.at("index")<<'\n';throw;}
        }
        return 0;
    }
    const auto pairs=call_pair_checks();
    while(std::getline(samples,line)) {
        const auto row=Json::parse(line);
        try {
            const auto end=std::getenv("HALO2_VERIFY_OBJECT_SUBTREE")?Case::journal:Case::detach_cursor;
            for(int i=0;i<=int(end);++i)summary.compare(row,Case(i));
        } catch(...) {std::cerr<<"sample "<<row.at("index")<<'\n';throw;}
        if(reference_stores())break;
    }
    check(summary.cases!=0,"No samples");
    std::cout<<Json{{"pair_checks",pairs},{"cases",summary.cases},{"faults",summary.faults},{"direct",summary.direct},
       {"fallback",summary.fallback},{"ordered",summary.ordered},{"writes",summary.writes},
       {"factory_faults",summary.factory},{"late_faults",summary.late},{"translated",summary.raw}}<<'\n';
    return 0;
} catch(const std::exception &failure) {std::cerr<<failure.what()<<'\n';return 1;}
