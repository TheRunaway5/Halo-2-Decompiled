// Compare the typed 41975 reservation with the ordinary required owner and
// complete 32A660. For the raw translation and replay use body.inc and
// reference.inc from validate_native_frame_misc_tu15.py --owner 41970.
// Arguments: randomized seeds, optionally the physical i386 case file.
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_live_support_fp_scope.hpp"
#include "physics/runtime/native_tu15_attachment_schedule.hpp"
#include "physics/runtime/native_tu15_frame_attachment_kernel.hpp"
#include "physics/runtime/native_tu15_stack_probe_observed.hpp"
#include "halo2/detail/source_runtime_dirty_pages.hpp"
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <random>

namespace {
using namespace halo2;
using namespace halo2::physics_world_runtime_detail;
namespace transfer=native_frame_attachment;
namespace schedule=native_attachment_schedule_detail;
using Word=std::uint32_t;
using Json=nlohmann::json;
using Services=SourcePhysicsWorldRuntimeServices;
using Abi=SourcePhysicsWorldRuntimeAbi;
using Serial=SourceRuntimeWriteSerial;
using Access=SourceRuntimeMemory::Access;
using Observer=SourcePhysicsContactRecordObserver;
using Store=SourcePhysicsContactRecordStore;
constexpr std::array sites{0x38846eu,0x21f590u,0x33b595u};
constexpr Word stack=0x600f0000u,base=stack-8192u,data_base=0x61000000u;

void check(bool ok,const char *message) {
    if(!ok)throw std::runtime_error(message);
}
namespace original {
Word selected(Word address,SourcePhysicsContactImage){return address;}
Word sign_extend(Word value,unsigned width) {
    if(width==1)return Word(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(value))));
    if(width==2)return Word(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(value))));
    throw std::runtime_error("Bad sign extension");
}
void dispatch(WorldState &state,Word target,Word site,bool tail){state.required(site,target,tail);}
#include "body.inc"
#include "reference.inc"
}
std::vector<std::byte> decode(const std::string &hex) {
    const auto digit=[](char c){return c>='a'?c-'a'+10:c-'0';};
    std::vector<std::byte> data;
    data.reserve(hex.size()/2);
    for(std::size_t i=0;i<hex.size();i+=2)data.push_back(std::byte((digit(hex[i])<<4)|digit(hex[i+1])));
    return data;
}
void floating(Abi &abi,const Json &words) {
    abi.floating_point=SourcePhysicsFactoryFloatingPoint{words[0].get<std::uint16_t>(),words[2].get<Word>()};
    abi.x87_status=words[1];
}
bool same(const Abi &l,const Abi &r) {
    if(l.gp!=r.gp || l.xmm!=r.xmm || l.eflags!=r.eflags || l.fs_base!=r.fs_base ||
       l.x87_depth!=r.x87_depth || l.x87_status!=r.x87_status ||
       l.floating_point->x87_control_word!=r.floating_point->x87_control_word ||
       l.floating_point->mxcsr!=r.floating_point->mxcsr)return false;
    for(unsigned i=0;i<l.x87_depth;++i)if(std::memcmp(&l.x87[i],&r.x87[i],10))return false;
    return true;
}
enum class Route { raw, ordinary, typed };
enum class Test {
    busy, empty, markers, changed_object, missing_pool, child_fault,
    wrong_owner, stale_type, wrong_executor, wrong_cursor, wrong_services, wrong_receipt,
    remap, stale_mode, stale_object, wrong_return, native_borrow, native_window,
    late_owner, late_anchor, late_observer, late_guard, late_serial,
    absent_call, absent_owner,
    traced, observed, throw_observer, throw_guard, reject_counter, reject_move,
    reject_edi, reject_mode, reject_object, protected_stack, write_observer, every_write, guard_mutation,
    deny_pages, short_stack, unaligned, unmapped_first, unmapped_tail, split_stack,
    read_only, direction, x87, count
};
constexpr bool eligible(Test test){return test<=Test::child_fault;}
constexpr bool fails(Test test) {
    return test==Test::missing_pool || test==Test::child_fault || test==Test::absent_owner ||
           (test>=Test::throw_observer && test<=Test::reject_object) || test==Test::unmapped_first ||
           test==Test::unmapped_tail || test==Test::read_only;
}
struct Result {
    Abi abi;
    Word cursor{},external{};
    std::uint64_t writes{};
    SourceRuntimeMemory::Checkpoint memory;
    std::vector<Store> observed;
    std::vector<Word> events,pages;
    std::string fault;
};
struct Fixture {
    Test test;
    Route route;
    SourceRuntimeMemory bank;
    Services services;
    Abi input{};
    Observer observe;
    Word mode{},object{},pc{},other_pc{},external{},markers{};
    bool trace{},trace2{},observed{},guarded{},mutating{};
    std::vector<Word> events;
    std::vector<Store> stores;
    const Serial *serial{};
    struct Receipt {bool anchored{};} receipt;
    void put(Word at,Word value){bank.write(at,std::as_bytes(std::span(&value,1)));}
    struct Required {
        Fixture *self;
        unsigned generation;
        static bool matches(const Services::RequiredOwner &fn,const void *expected) noexcept {
            const auto *provider=fn.target<Required>();
            return provider && provider->self==expected && !provider->generation;
        }
        void operator()(SourcePhysicsContactMemory &memory,const SourcePhysicsContactRuntimeCall &call,
                        Abi &abi,const Observer &observer)const {
            auto &f=*self;
            check(&memory==&f.bank && !call.tail,"Bad required call");
            check(!transfer::Provider::current,"Reservation leaked to child");
            if(call.target==0x32a660u) {
                ++f.external;
                check(call.instruction==0x41975u && abi.gp[0]==0x1ca0u,"Wrong probe site");
                native_live_support::FpScope scope(*abi.floating_point);
                WorldState child{memory,observer,f.services,SourcePhysicsContactImage::TitleUpdate15};
                child.load(abi);
                try {native_stack_probe_detail::run_complete<true,SourcePhysicsContactImage::TitleUpdate15>(child);}
                catch(...) {abi=child.save();throw;}
                abi=child.save();
                return;
            }
            // Record the post-probe children at the real ABI. Any changed
            // scratch, argument, flags, register or write serial is visible.
            auto &events=f.events;
            events.insert(events.end(),{call.instruction,call.target,Word(f.serial->load()),abi.eflags,
                abi.x87_status,abi.floating_point->mxcsr,abi.floating_point->x87_control_word});
            events.insert(events.end(),abi.gp.begin(),abi.gp.end());
            for(const auto &lanes:abi.xmm)events.insert(events.end(),lanes.begin(),lanes.end());
            Word words=0;
            switch(call.target) {
            case 0xbad60u:
                if(f.test==Test::child_fault)throw std::runtime_error("marker failure");
                words=3;abi.gp[0]=0xbeef0000u|f.markers;
                if(f.test==Test::changed_object) {
                    // No caller lease or pointer may survive into BAD60.
                    // Replace backing, install an observer and overwrite a
                    // caller word the color service must read again.
                    if(!f.observed) {
                        f.bank.restore(f.bank.checkpoint());
                        f.observe_writes();
                    }
                    f.put(f.input.gp[4]+8u,f.object^0x12340000u);
                }
                break;
            case 0xc0700u:abi.xmm[0][0]=0x3fa00000u;break;
            case 0xbcd80u:
                if(f.test==Test::changed_object)
                    check(abi.gp[0]==(f.object^0x12340000u),"Color read stale caller object");
                break;
            case 0x3e9b0u:abi.gp[0]=0x64u;break;
            case 0x2db80u:words=9;break;
            case 0x42840u:words=4;break;
            case 0x42990u:words=6;break;
            default:throw std::logic_error("Unexpected attachment sibling");
            }
            for(Word i=0;i<=words;++i)events.push_back(r(memory,abi.gp[4]+4u*i,4));
            abi.gp[4]+=4u*(1u+words);
            abi.gp[1]^=call.target;
            abi.gp[2]^=call.instruction;
        }
    };

    void synthetic(Word seed) {
        std::mt19937 random(seed);
        for(auto &gp:input.gp)gp=random();
        for(auto &xmm:input.xmm)for(auto &lane:xmm)lane=random();
        const auto top=stack-Word(test==Test::unaligned)*4u;
        input.gp[4]=top;
        input.eflags=0x202u|(random()&0x8d5u);
        input.floating_point=SourcePhysicsFactoryFloatingPoint{0x27f,0x1f80u|((seed%4u)<<13u)};
        if(test==Test::direction)input.eflags|=0x400u;
        if(test==Test::x87){input.x87_depth=1;input.x87[0]=-1.25L;input.x87_status=0x3800u;}
        std::array<std::byte,12288> bytes{};
        for(auto &byte:bytes)byte=std::byte(random());
        mode=(random()&0xffff0000u)|(test==Test::busy?1u+seed%65535u:0u);
        object=(random()&0xffff0000u)|2u;
        if(test==Test::unmapped_first || test==Test::unmapped_tail || test==Test::split_stack) {
            const auto at=top-(test==Test::unmapped_tail?0x1ca0u:0x1000u);
            const auto next=at+(test==Test::split_stack?0u:4u);
            bank.mount(base,std::span(bytes).first(at-base),Access::ReadWrite,"low stack");
            bank.mount(next,std::span(bytes).subspan(next-base),Access::ReadWrite,"high stack");
        } else bank.mount(base,bytes,test==Test::read_only?Access::ReadOnly:Access::ReadWrite,"frame");
        constexpr Word pool=data_base,headers=pool+0x100u,body=pool+0x200u,tags=pool+0x300u;
        constexpr Word definition=pool+0x400u,list=pool+0x500u,tag=pool+0x600u,white=pool+0x700u;
        std::array<std::byte,4096> page{};
        for(auto at:{0x46a000u,0x474000u,0x4ec000u,0x4f0000u,0x56e000u,pool})
            bank.mount(at,page,Access::ReadWrite,"attachment data");
        put(0x4ecbd0u,test==Test::missing_pool?0x70000000u:pool);
        put(pool+0x44u,headers);
        put(headers+2u*12+8u,body);
        put(body,0x60001u);
        put(0x4f0414u,tags);
        put(tags+16u+8u,definition);
        put(tags+48u+8u,tag);
        put(definition+0x94u,test==Test::empty?0u:3u);
        put(definition+0x98u,list);
        constexpr std::array groups{0x6c656e73u,0x4d475332u,0x7464746cu};
        for(Word i=0;i<groups.size();++i) {
            auto row=list+24u*i;
            put(row,groups[i]);put(row+4u,0x540003u);put(row+8u,random());put(row+12u,1u);
        }
        put(0x474c70u,white);
        put(0x46a0d0u,0x3f800000u);
        put(tag+0x28u,random());put(tag+8u,1u);put(tag+12u,tag+0x30u);put(tag+0x30u,random());
        markers=seed%3u;
    }
    Fixture(Test variant,Route selected,Word seed,const Json *row=nullptr):test(variant),route(selected) {
        if(row) {
            input.gp=row->at("gp");input.xmm=row->at("xmm");input.eflags=row->at("eflags");
            floating(input,row->at("before_fp"));
            for(const auto &region:row->at("banks")) {
                const auto bytes=decode(region.at("before"));
                bank.mount(region.at("address"),bytes,Access::ReadWrite,"physical attachment");
            }
            mode=r(bank,stack+4u,4);object=r(bank,stack+8u,4);
        } else synthetic(seed);
        services.instruction=[this](Word site){pc=site;if(trace || trace2)events.push_back(site);};
        services.instruction_cursor={&pc,&trace,&trace2,sites,std::this_thread::get_id(),
                                     &services.instruction.target_type(),true,true};
        services.required_owner=Required{this,Word(test==Test::stale_type)};
        services.required_owner_policy={&services.required_owner.target_type(),std::this_thread::get_id(),
                                        this,&Required::matches};
        if(test==Test::wrong_owner)services.required_owner_policy.owner=&bank;
        if(test==Test::wrong_executor)services.required_owner_policy.executor={};
        if(test==Test::absent_owner)services.required_owner={};
        if(test==Test::traced)trace=true;
        if(test==Test::deny_pages)receipt.anchored=true;
        if(test==Test::observed || test==Test::throw_observer)observe=[this](const Store &event) {
            stores.push_back(event);
            if(test==Test::throw_observer && pc==0x32a69fu)throw std::runtime_error("observer refusal");
        };
        if(test==Test::write_observer)observe_writes();
        if((test>=Test::throw_guard && test<=Test::protected_stack) || test==Test::guard_mutation)guard();
    }
    void observe_writes() {
        source_runtime_register_write_observer(bank,this,[this](Word at,std::size_t bytes) {
            events.insert(events.end(),{pc,at,Word(bytes)});
        });
        observed=true;
    }
    void guard() {
        source_runtime_register_write_guard(bank,this,[this](Word at,std::size_t bytes) {
            events.insert(events.end(),{pc,at,Word(bytes)});
            if((test==Test::throw_guard && pc==0x41975u) || (test==Test::reject_counter && pc==0x32a679u) ||
               (test==Test::reject_move && pc==0x32a69fu) || (test==Test::reject_edi && pc==0x4197au) ||
               (test==Test::reject_mode && at==stack+4u) || (test==Test::reject_object && at==stack+8u))
                throw std::runtime_error("guard refusal");
            if(test==Test::guard_mutation && !mutating && pc==0x32a69fu) {
                mutating=true;
                put(stack+4u,1u);
                mutating=false;
            }
        });
        guarded=true;
    }
    ~Fixture() {
        if(observed)source_runtime_unregister_write_observer(bank,this);
        if(guarded)source_runtime_unregister_write_guard(bank,this);
    }
    static bool authorized(const void *context,const transfer::Owner &owner,const Services &services) noexcept {
        const auto &f=*static_cast<const Fixture*>(context);
        return owner.receipts==&f.receipt && &owner.serial==f.serial &&
               &owner.bank==&f.bank && &services==&f.services && &owner.cursor==&f.pc;
    }
    Result run() {
        Serial counter(bank,Serial::Visibility::CallBoundary);
        serial=&counter;
        std::optional<Serial> watch;
        if(test==Test::every_write)watch.emplace(bank);
        halo2::detail::SourceRuntimeDirtyPages dirty(bank);
        const Services copy=services;
        const auto top=input.gp[4];
        transfer::Owner owner{bank,counter,test==Test::wrong_receipt?static_cast<const void*>(&bank):&receipt,
            test==Test::wrong_cursor?other_pc:pc,test==Test::short_stack?top-16u:base,stack+4096u,
            [](const void *token,Word,std::size_t) noexcept {return !static_cast<const Receipt*>(token)->anchored;}};
        WorldState state{bank,observe,services,SourcePhysicsContactImage::TitleUpdate15};
        std::string fault;
        {
            std::optional<transfer::Scope> scope;
            try {
                state.load(input);
                if(route==Route::typed && test!=Test::absent_call && !observe)
                    scope.emplace(owner,test==Test::wrong_services?copy:services,this,&Fixture::authorized);
                const bool prepared=scope && scope->prepare(input,{mode,object});
                if(!prepared) {
                    put(top,0x60300000u);put(top+4u,mode);put(top+8u,object);
                }
                check(counter.load()==3,"Wrong caller store serial");
                // Exercise a stale caller independently of the live method.
                // Real 41C10 has no callback in this interval.
                if(test==Test::remap) {
                    auto checkpoint=bank.checkpoint();
                    for(auto &part:checkpoint.regions)if(part.address==base)
                        part.bytes[top+4u-base]=std::byte{1};
                    bank.restore(checkpoint);
                    check(counter.load()==3,"Remap unexpectedly changed the write serial");
                }
                if(test==Test::native_borrow) {
                    auto view=bank.mutable_view(bank.native_address(top+4u,4),4);
                    view[0]=std::byte{1};
                    check(counter.load()==4,"Mutable borrow skipped its write serial");
                }
                if(test==Test::native_window) {
                    const std::array words{1u};
                    check(source_runtime_try_write_words(bank,top+4u,words,counter,{}),"Native mutation refused");
                }
                if(test==Test::stale_mode)put(top+4u,1u);
                if(test==Test::stale_object)put(top+8u,object^0x80000000u);
                if(test==Test::wrong_return)put(top,0x60300004u);
                if(test==Test::late_anchor)receipt.anchored=true;
                if(test==Test::late_owner)services.required_owner_policy.owner=nullptr;
                if(test==Test::late_guard)guard();
                if(test==Test::late_observer)observe_writes();
                if(test==Test::late_serial)watch.emplace(bank);
                auto child=[](WorldState &s,Word target,Word site){s.required(site,target,false);};
                if(route==Route::raw || !schedule::bridge(state,original::native_frame_misc_reference_41970,child))
                    original::run_41970(state);
            } catch(const std::exception &error){fault=error.what();}
        }
        check(!transfer::Provider::current,"Leaked attachment provider");
        const auto after=state.save();
        _mm_setcsr(0x1f80u);
        std::vector<Word> pages;
        dirty.drain([&](Word at){pages.push_back(at);});
        return {after,pc,external,counter.load(),bank.checkpoint(),stores,events,pages,fault};
    }
};

struct Summary {
    Word pairs{},direct{},physical{},stores{},faults{},external{},raw{};
    void compare(Test test,Word seed,const Json *row=nullptr) {
        const auto ordinary=Fixture(test,Route::ordinary,seed,row).run();
        Fixture typed(test,Route::typed,seed,row);
        const auto actual=typed.run();
        const auto check_result=[&](const Result &expected) {
            if(!same(expected.abi,actual.abi) || expected.cursor!=actual.cursor ||
               expected.writes!=actual.writes || expected.memory!=actual.memory ||
               expected.observed!=actual.observed || expected.events!=actual.events ||
               expected.pages!=actual.pages || expected.fault!=actual.fault) {
                std::cerr<<"ABI "<<same(expected.abi,actual.abi)<<" memory "<<(expected.memory==actual.memory)
                    <<" events "<<(expected.events==actual.events)<<" writes "<<expected.writes<<'/'<<actual.writes
                    <<" cursor "<<std::hex<<expected.cursor<<'/'<<actual.cursor<<" fault "
                    <<expected.fault<<'/'<<actual.fault<<std::dec<<'\n';
                throw std::runtime_error("Different 41970 result");
            }
        };
        check_result(ordinary);
        if(eligible(test) && !fails(test)) {
            check_result(Fixture(test,Route::raw,seed,row).run());
            ++raw;
        }
        const auto bypass=ordinary.external-actual.external;
        if(bypass!=Word(eligible(test) && !transfer::reference())) {
            std::cerr<<"External "<<ordinary.external<<'/'<<actual.external<<", fault "<<actual.fault<<'\n';
            throw std::runtime_error("Unexpected 32A660 admission");
        }
        if(fails(test)!=!actual.fault.empty()) {
            std::cerr<<"Unexpected fault "<<actual.fault<<'\n';
            throw std::runtime_error("Wrong fault path");
        }
        if(test==Test::guard_mutation)check(actual.writes==8 && actual.cursor==0x41c02u,"Lost guard mutation");
        if(test==Test::write_observer || test==Test::protected_stack) {
            constexpr std::array<Word,9> caller{0,stack,4,0,stack+4u,4,0,stack+8u,4};
            check(actual.events.size()>=caller.size() &&
                  std::equal(caller.begin(),caller.end(),actual.events.begin()),"Changed caller write order");
        }
        if(test==Test::reject_mode)check(actual.writes==1,"Changed partial caller after mode refusal");
        if(test==Test::reject_object)check(actual.writes==2,"Changed partial caller after object refusal");
        if(test==Test::unmapped_first)check(actual.cursor==0x32a689u,"Skipped first page probe");
        if(test==Test::unmapped_tail)check(actual.cursor==0x32a696u,"Skipped final page probe");
        if(row) {
            auto original=typed.input;
            original.gp=row->at("final_gp");original.eflags=row->at("final_eflags");
            original.xmm=row->at("final_xmm");floating(original,row->at("final_fp"));
            check(same(original,actual.abi),"Original i386 register mismatch");
            for(const auto &source:row->at("banks")) {
                const auto data=decode(source.at("after"));
                const auto bytes=typed.bank.view(source.at("address").get<Word>(),data.size());
                check(std::equal(bytes.begin(),bytes.end(),data.begin()),"Original i386 memory mismatch");
            }
            const auto logged=Fixture(Test::observed,Route::typed,seed,row).run();
            check(same(original,logged.abi) && logged.external==1,"Observed probe elided");
            std::vector<Store> writes;
            for(const auto &event:row->at("writes"))
                writes.push_back({event.at("instruction"),event.at("address"),decode(event.at("before")),decode(event.at("written"))});
            check(writes==logged.observed && actual.writes==writes.size()+3,"Original i386 store mismatch");
            stores+=writes.size();
            ++physical;
        }
        ++pairs;
        direct+=bypass;
        faults+=!actual.fault.empty();
        external+=actual.external;
    }
};
} // namespace
int main(int argc,char **argv)try {
    Summary totals;
    const auto loops=argc>1?std::stoul(argv[1]):32u;
    for(Word i=0;i<loops;++i)for(Word t=0;t<Word(Test::count);++t) {
        try {totals.compare(Test(t),i+1);}
        catch(...) {std::cerr<<"Attachment test "<<t<<", seed "<<i+1<<'\n';throw;}
    }
    if(argc>2) {
        std::ifstream file(argv[2]);
        const auto rows=Json::parse(file);
        for(const auto &row:rows) {
            try {totals.compare(Test::markers,0,&row);}
            catch(...) {std::cerr<<"Physical row "<<row.at("id")<<'\n';throw;}
        }
    }
    if(const auto *counts=transfer::metrics())
        check(counts->reservations==totals.direct && counts->stores==4u*totals.direct &&
              counts->probes==2u*totals.direct,"Reservation totals differ");
    std::cout<<Json{{"cases",totals.pairs},{"raw",totals.raw},{"reservations",totals.direct},
        {"physical",totals.physical},{"physical_stores",totals.stores},
        {"faults",totals.faults},{"external",totals.external}}<<'\n';
    return 0;
} catch(const std::exception &e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
