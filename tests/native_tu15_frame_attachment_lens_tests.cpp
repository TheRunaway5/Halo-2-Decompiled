// Exercise the actual priority and lens owners between 41A90 and 41BA8.
// The validator supplies an unmodified physical i386 execution of that
// interval. No replacement is installed for a projection or queue child.
#include "physics/runtime/native_tu15_attachment_schedule.hpp"
#include "physics/runtime/native_tu15_frame_attachment_kernel.hpp"
#include "halo2/detail/source_runtime_dirty_pages.hpp"
#include "halo2/native_tu15_render_object_ownership_binding.hpp"
#include "halo2/source_lens_flare_tu15.hpp"
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

namespace {
using namespace halo2;
using namespace halo2::physics_world_runtime_detail;
namespace transfer=native_frame_attachment;
namespace schedule=native_attachment_schedule_detail;
namespace logic=native_object_attachments::marker_attachments;
using Word=std::uint32_t;
using Json=nlohmann::json;
using Services=SourcePhysicsWorldRuntimeServices;
using Abi=SourcePhysicsWorldRuntimeAbi;
using Serial=SourceRuntimeWriteSerial;
using Observer=SourcePhysicsContactRecordObserver;
using Store=SourcePhysicsContactRecordStore;
constexpr std::array sites{0x38846eu,0x21f590u,0x33b595u};
constexpr Word stack=0x600f0000u,base=stack-8192u,sp=stack-0x1cb0u;
void check(bool ok,const char *message) {if(!ok)throw std::runtime_error(message);}
std::vector<std::byte> decode(const std::string &hex) {
    const auto digit=[](char c){return c>='a'?c-'a'+10:c-'0';};
    std::vector<std::byte> data;
    data.reserve(hex.size()/2);
    for(std::size_t i=0;i<hex.size();i+=2)data.push_back(std::byte((digit(hex[i])<<4)|digit(hex[i+1])));
    return data;
}
Abi registers(const Json &row,bool end) {
    Abi abi{};
    abi.gp=row.at(end?"final_gp":"gp");abi.eflags=row.at(end?"final_eflags":"eflags");
    abi.xmm=row.at(end?"final_xmm":"xmm");
    const auto &fp=row.at(end?"final_fp":"before_fp");
    abi.floating_point=SourcePhysicsFactoryFloatingPoint{fp[0].get<std::uint16_t>(),fp[2].get<Word>()};
    abi.x87_status=fp[1];
    return abi;
}
bool same(const Abi &l,const Abi &r) {
    return l.gp==r.gp && l.xmm==r.xmm && l.eflags==r.eflags && l.fs_base==r.fs_base &&
        l.x87_depth==r.x87_depth && l.x87_status==r.x87_status && !l.active_mmx && !r.active_mmx &&
        l.floating_point->x87_control_word==r.floating_point->x87_control_word &&
        l.floating_point->mxcsr==r.floating_point->mxcsr;
}
enum class Case {
    real, observed, watched, guard, mutate, reject_priority, reject_result, every_store, anchored, owner, trace,
    short_stack, split, shifted, bad_view, bad_position, missing_queue
};
struct Result {
    Abi abi;
    SourceRuntimeMemory::Checkpoint memory;
    std::vector<Store> observed;
    std::vector<Word> events,pages;
    std::string fault;
    std::uint64_t writes{},reads{};
    Word cursor{},external{};
};
struct Fixture {
    SourceRuntimeMemory bank;
    Services services;
    Observer observe;
    Word pc{};
    bool trace{},trace2{},guarded{},watched{},anchored{},changing{},active=true;
    Result result;
    void put(Word at,Word value){bank.write(at,std::as_bytes(std::span(&value,1)));}
    struct Required {
        Fixture *self;
        static bool matches(const Services::RequiredOwner &fn,const void *expected) noexcept {
            const auto *actual=fn.target<Required>();
            return actual && actual->self==expected;
        }
        void operator()(SourcePhysicsContactMemory &memory,const SourcePhysicsContactRuntimeCall &call,
                        Abi &abi,const Observer &observer)const {
            auto &f=*self;
            ++f.result.external;
            check(!call.tail && &memory==&f.bank,"Unexpected required lens owner");
            if(call.target==0x3e9b0u) {
                check(call.instruction==0x41b0au && r(memory,abi.gp[4],4)==0x41b0fu,"Bad priority call");
                const auto entry=abi.gp[4];
                native_tu15_render_object_ownership_run(memory,call.target,abi,observer);
                check(abi.gp[4]==entry+4u,"Priority consumed a lens word");
            } else {
                check(call.instruction==0x41b13u && call.target==0x2db80u &&
                      r(memory,abi.gp[4],4)==0x41b18u,"Bad lens call");
                const auto entry=abi.gp[4];
                source_run_lens_flare_tu15(memory,call.target,abi,*abi.floating_point,f.services,observer);
                check(abi.gp[4]==entry+40u,"Lens request did not retire nine words");
            }
        }
    };
    ~Fixture() {
        if(watched)source_runtime_unregister_write_observer(bank,&result);
        if(guarded)source_runtime_unregister_write_guard(bank,this);
    }
    static bool valid(const void *ctx,const transfer::Owner &owner,const Services &services)noexcept {
        const auto &f=*static_cast<const Fixture *>(ctx);
        return f.active && &f.services==&services && owner.receipts==ctx && &f.pc==&owner.cursor &&
               &owner.bank==&f.bank;
    }
    Result run(const Json &row,Case test,bool typed) {
        auto initial=registers(row,false);
        for(const auto &piece:row.at("banks")) {
            const auto bytes=decode(piece.at("before"));
            const auto at=piece.at("address").get<Word>();
            if(test==Case::missing_queue && at==0x52d000u)continue;
            if(test==Case::split && at==base) {
                constexpr Word cut=sp-16u-base;
                bank.mount(at,std::span(bytes).first(cut),SourceRuntimeMemory::Access::ReadWrite,"lens low");
                bank.mount(at+cut,std::span(bytes).subspan(cut),SourceRuntimeMemory::Access::ReadWrite,"lens high");
            } else bank.mount(at,bytes,SourceRuntimeMemory::Access::ReadWrite,"lens original");
        }
        services.instruction=[this](Word next){pc=next;};
        services.instruction_cursor={&pc,&trace,&trace2,sites,std::this_thread::get_id(),
                                     &services.instruction.target_type(),true,true};
        services.required_owner=Required{this};
        services.required_owner_policy={&services.required_owner.target_type(),std::this_thread::get_id(),
                                        this,&Required::matches};
        Serial counter(bank,Serial::Visibility::CallBoundary);
        transfer::Owner owner{bank,counter,this,pc,test==Case::short_stack?sp-100u:base,stack+4096u,
            [](const void *p,Word,std::size_t) noexcept {return !static_cast<const Fixture *>(p)->anchored;}};
        WorldState state{bank,observe,services,SourcePhysicsContactImage::TitleUpdate15};
        auto dispatch=[](WorldState &v,Word target,Word site){v.required(site,target,false);};
        using Frame=schedule::Schedule<WorldState,decltype(dispatch)>;
        Frame frame(state,&pc,nullptr,dispatch);
        transfer::Scope scope(owner,services,this,valid,transfer::submit_lens);
        if(typed && !transfer::reference()) {
            // Enter via the real 41970 private invitation, then install the
            // recorded marker boundary after the preceding marker services.
            auto original=bank.checkpoint();
            auto caller=initial;caller.gp[4]=stack;caller.gp[0]=0x1ca0u;
            state.load(caller);frame.load();
            check(scope.prepare(caller,{0u,initial.gp[6]}),"Caller preparation refused");
            frame.allocate();
            check(frame.reservation.accepted && frame.reservation.lens.admit,"Missing lens transfer");
            bank.restore(original);
        }
        if(test==Case::bad_view)put(0x4c66f8u,0x10000u);
        if(test==Case::bad_position) {
            put(0x61000628u,0u); // reach 2DC02 without the optional marker-scale read
            initial.gp[3]=0x70000000u;
        }
        if(test==Case::shifted) {
            const auto before=bank.view(sp,0x1cc0);
            std::vector<std::byte> copy(before.begin(),before.end());
            bank.write(sp-4u,copy);
            initial.gp[4]-=4u;
            initial.gp[3]-=4u;
        }
        if(test==Case::owner)active=false;
        if(test==Case::anchored)anchored=true;
        if(test==Case::trace)trace=true;
        if(test==Case::observed)observe=[this](const Store &event){result.observed.push_back(event);};
        if(test==Case::watched) {
            source_runtime_register_write_observer(bank,&result,[this](Word at,std::size_t bytes) {
                result.events.insert(result.events.end(),{pc,at,Word(bytes)});
            });
            watched=true;
        }
        if(test>=Case::guard && test<=Case::reject_result) {
            source_runtime_register_write_guard(bank,this,[this,test](Word at,std::size_t bytes) {
                result.events.insert(result.events.end(),{pc,at,Word(bytes)});
                if(test==Case::mutate && pc==0x41b13u && !changing) {
                    changing=true;put(sp-12u,0u);changing=false;
                }
                if(test==Case::reject_priority && pc==0x41b0au && at==sp-40u)
                    throw std::runtime_error("Priority save refused");
                if(test==Case::reject_result && pc==0x2db91u)
                    throw std::runtime_error("Result byte refused");
            });
            guarded=true;
        }
        std::optional<Serial> watch;
        if(test==Case::every_store)watch.emplace(bank);
        halo2::detail::SourceRuntimeDirtyPages dirty(bank);
        const auto writes=counter.load();
        auto *stats=transfer::metrics();
        const auto reads=stats?stats->lens_reads:0;
        state.load(initial);frame.load();frame.locals=initial.gp[4]+0x10u;
        logic::Walk walk{};frame.take_marker(walk);
        schedule::Memory<Frame> memory{frame};
        try {
            check(logic::submit_at_marker(memory,frame,walk),"Hit lens limit");
            frame.publish(0x41b24u);
        } catch(const std::exception &failure){result.fault=failure.what();}
        result.abi=state.save();
        _mm_setcsr(0x1f80);
        result.memory=bank.checkpoint();result.writes=counter.load()-writes;result.cursor=pc;
        result.reads=stats?stats->lens_reads-reads:0;
        dirty.drain([&](Word at){result.pages.push_back(at);});
        return std::move(result);
    }
};

struct Summary {
    std::uint64_t cases{},faults{},words{},physical{},retired{},stores{};
    void run(const Json &row,Case test) {
        const auto ordinary=Fixture().run(row,test,false);
        Fixture direct;
        const auto actual=direct.run(row,test,true);
        if(!same(ordinary.abi,actual.abi) || ordinary.memory!=actual.memory ||
           ordinary.observed!=actual.observed || ordinary.events!=actual.events || ordinary.fault!=actual.fault ||
           ordinary.cursor!=actual.cursor || ordinary.writes!=actual.writes || ordinary.pages!=actual.pages) {
            std::cerr<<"case "<<int(test)<<" register "<<same(ordinary.abi,actual.abi)
                <<" memory "<<(ordinary.memory==actual.memory)<<" stores "<<ordinary.writes<<'/'<<actual.writes
                <<" cursor "<<std::hex<<ordinary.cursor<<'/'<<actual.cursor<<std::dec
                <<" fault "<<ordinary.fault<<'/'<<actual.fault<<'\n';
            throw std::runtime_error("Lens delivery changed");
        }
        const bool fault=test==Case::reject_priority || test==Case::reject_result || test>=Case::bad_view;
        if(fault!=!actual.fault.empty()) {
            std::cerr<<"case "<<int(test)<<" unexpected result "<<actual.fault<<'\n';
            throw std::runtime_error("Unexpected fault");
        }
        const bool paired=(test==Case::real || test>=Case::bad_view) &&
            !transfer::reference() && !transfer::lens_reference();
        if(!ordinary.external || actual.external!=(paired?0:ordinary.external)) {
            std::cerr<<"case "<<int(test)<<" required "<<ordinary.external<<'/'<<actual.external<<'\n';
            throw std::runtime_error("Unexpected lens owner");
        }
        if(!paired)check(actual.reads==0,"Used unqualified arguments");
        if(test==Case::mutate)check(ordinary.writes<40,"Guard mutation ignored");
        if(test==Case::real) {
            const auto expected=registers(row,true);
            if(!same(actual.abi,expected)) {
                std::cerr<<"Regs "<<Json(actual.abi.gp)<<" expected "<<Json(expected.gp)
                    <<" flags "<<std::hex<<actual.abi.eflags<<'/'<<expected.eflags
                    <<" mxcsr "<<actual.abi.floating_point->mxcsr<<'/'<<expected.floating_point->mxcsr
                    <<" x87 "<<actual.abi.x87_status<<'/'<<expected.x87_status<<std::dec<<'\n';
                throw std::runtime_error("Original register mismatch");
            }
            for(const auto &piece:row.at("banks")) {
                const auto bytes=decode(piece.at("after"));
                auto actual_bytes=direct.bank.view(piece.at("address").get<Word>(),bytes.size());
                auto diff=std::mismatch(bytes.begin(),bytes.end(),actual_bytes.begin());
                if(diff.first!=bytes.end()) {
                    const auto address=piece.at("address").get<Word>()+Word(diff.first-bytes.begin());
                    std::cerr<<"Bank "<<std::hex<<address<<" expected "<<std::to_integer<int>(*diff.first)
                        <<" got "<<std::to_integer<int>(*diff.second)<<std::dec<<'\n';
                    throw std::runtime_error("Original memory mismatch");
                }
            }
            if(paired && transfer::metrics())check(actual.reads==row.at("arg_reads").get<Word>(),"Argument count differs");
            const auto logged=Fixture().run(row,Case::observed,true);
            std::vector<Store> original;
            for(const auto &event:row.at("writes"))
                original.push_back({event.at("instruction"),event.at("address"),
                    decode(event.at("before")),decode(event.at("written"))});
            check(logged.external==2 && logged.observed==original && actual.writes==original.size(),
                  "Original lens stores differ");
            stores+=actual.writes;words+=actual.reads;++physical;
        }
        ++cases;faults+=fault;retired+=ordinary.external-actual.external;
    }
};
}
int main(int argc,char **argv)try {
    check(argc==2,"Expected physical lens fixtures");
    const auto rows=Json::parse(std::ifstream(argv[1]));
    Summary summary;
    for(const auto &row:rows)try {
        summary.run(row,Case::real);
        if(row.at("id").get<unsigned>()%16==9)
            for(int t=int(Case::observed);t<=int(Case::missing_queue);++t)summary.run(row,Case(t));
    } catch(...) {std::cerr<<"Lens fixture "<<row.at("id")<<'\n';throw;}
    std::cout<<Json{{"comparisons",summary.cases},{"physical",summary.physical},{"stores",summary.stores},
        {"faults",summary.faults},{"forwarded",summary.words},{"direct_children",summary.retired}}<<'\n';
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}
