// Run 41A31 after reserving the production 41970 frame. Keep the existing
// C0756 test's real native light factory and unchanged original routines.
// The renamed standalone driver is never called.
#include "physics/runtime/native_tu15_frame_attachment_kernel.hpp"
#include "physics/runtime/native_tu15_attachment_schedule.hpp"
#include <ctime>
#define main native_light_scalar_inner_fixture_main
#include "native_tu15_light_scalar_transfer_tests.cpp"
#undef main
namespace halo2 {
class PhysicsLiveWorldTu15 {
public:
    static void seal(SourcePhysicsContactRuntimeServices &services) {
        services.immutable_instruction_cursor.services_=&services;
    }
};
}
namespace {
namespace attach=native_frame_attachment;
namespace caller=native_attachment_schedule_detail;
constexpr Word stack_base=0x62000000u,top=stack_base+0x2000u,sp=top-0x1cb0u;
enum class Mode {
    simple,mapped_name,legacy_name,no_scope,other_cursor,wrong_owner,wrong_executor,trace,trace2,stale,observed,unsealed,anchor,
    shifted,guard,observer,reject_call,reject_first,reject_scale,reject_argument,reject_child,reject_push,
    missing_constant,missing_header,missing_body,missing_tag,missing_functions,missing_child,split,short_frame,
    extra_serial,trace_call,change_return,change_name,change_owner,replace,replace_site,child_object,child_output,throw_observer,live_x87,live_mmx,
    direction,live_callee,low,pending,stale_flags,broken_top,other_image,end
};
struct Answer {
    Result result;
    Word calls{},answer{},locals{},flags{},phase{};
    std::uint64_t elapsed{};
    std::array<Word,8> gp{};
    std::array<Word,5> walk{};
};
struct Caller : Fixture {
    Mode variant;
    Word outer{},alternate{};
    const transfer::Owner *authority{};
    Caller(const Json &row,Mode m,Route r):Fixture(row,
        m==Mode::mapped_name ? Test::mcc : m==Mode::legacy_name ? Test::mcc_old_keys :
        m==Mode::missing_child ? Test::missing_flags : m==Mode::split ? Test::split_arguments :
        m==Mode::short_frame ? Test::missing_stack : Test::clean,r),variant(m) {}
    struct Dispatch {
        Caller *c;
        bool replaced{};
        void operator()(SourcePhysicsContactMemory& memory,const SourcePhysicsContactRuntimeCall& call,
                        Abi &abi,const Observer &observer) const {
            auto &f=*c;
            if(call.instruction==0xc0756u) {
                Required{c}(memory,call,abi,observer);
                return;
            }
            require(!call.tail && call.instruction==0x41a31u && call.target==0xc0700u,"Unexpected scale entry");
            ++f.outer;
            std::optional<transfer::Scope> scope;
            // This is the admission point of the outer Shadow dispatcher.
            // The two comparisons use the same actual C0756 owner.
            if(!observer && f.route!=Route::original)
                scope.emplace(*f.authority,f.services,c,&Caller::valid,f.stats);
            physics_step_detail::FpScope environment(f.fp);
            WorldState child{memory,observer,f.services,SourcePhysicsContactImage::TitleUpdate15};
            child.load(abi);
            try {
                if(f.route==Route::original)original::run_c0700(child);
                else bound::run_c0700(child);
            } catch(...) {abi=child.save();throw;}
            abi=child.save();
        }
        static bool matches(const Services::RequiredOwner &fn,const void *id) noexcept {
            const auto *h=fn.target<Dispatch>();
            return h && h->c==id && !h->replaced;
        }
    };
    static bool valid(const void *p,const transfer::Owner &o,const Services &services) noexcept {
        const auto &self=*static_cast<const Caller *>(p);
        return self.current && &o.bank==&self.bank && &o.serial==self.serial &&
               o.receipts==&self.receipt && &o.cursor==&self.pc && &services==&self.services;
    }
    static bool unwatched(const void *p,Word at,std::size_t) noexcept {
        return !static_cast<const Receipt*>(p)->anchored || at!=sp-32;
    }
    void controls() {
        using enum Mode;
        if(variant==wrong_owner)current=false;
        if(variant==wrong_executor)services.instruction_cursor.executor={};
        if(variant==stale)services.required_owner_policy.owner=&bank;
        if(variant==Mode::trace)Fixture::trace=true;
        if(variant==Mode::trace2)Fixture::trace2=true;
        if(variant==anchor)receipt.anchored=true;
        if(variant==shifted)input.gp[4]-=4;
        if(variant==live_x87){input.x87_depth=1;input.x87[0]=1.L;}
        if(variant==live_mmx){input.active_mmx.emplace();input.x87_status=0;}
        if(variant==direction)input.eflags|=0x400;
        if(variant==pending)input.x87_status|=0x8080;
        if(variant==missing_constant)bank.release(0x46a000);
        if(variant==missing_header)put(0x4ecbd0,0x71000000);
        if(variant==missing_body)put(0x61001208,0x71000000);
        if(variant==missing_tag)put(0x4f0414,0x71000000);
        if(variant==missing_functions)put(0x61001b98,0x71000000);
        if(variant==Mode::observed || variant==throw_observer || route==Route::original)
            observe=[this](const Store &e){
                stores.push_back(e);
                if(variant==Mode::throw_observer && e.instruction==0xc0742u)throw std::runtime_error("Scale observed");
            };
        if(variant==Mode::guard || (variant>=reject_call && variant<=reject_push)) {
            source_runtime_register_write_guard(bank,this,[this](Word at,std::size_t n){
                events.insert(events.end(),{pc,at,Word(n)});
                if ((variant==Mode::reject_call && pc==0x41a31u) || (variant==Mode::reject_first && pc==0xc0700u) ||
                    (variant==Mode::reject_scale && pc==0xc0742u) || (variant==Mode::reject_argument && pc==0xc0754u) ||
                    (variant==Mode::reject_child && pc==0xbcb70u) || (variant==Mode::reject_push && pc==0xc0756u))
                    throw std::runtime_error("Refused scale word");
            });
            guarded=true;
        }
        if(variant==observer || (variant>=trace_call && variant<=child_output)) {
            source_runtime_register_write_observer(bank,this,[this](Word at,std::size_t n) {
                events.insert(events.end(),{pc,at,Word(n)});
                if(!changed && pc==0xc0756u && (variant==Mode::child_object || variant==Mode::child_output)) {
                    changed=true;
                    if(variant==Mode::child_object)put(at+4,0x01000250u);
                    if(variant==Mode::child_output)put(at+12,0x61000200u);
                }
                if(pc!=0x41a31u || changed || variant>=Mode::child_object)return;
                changed=true;
                if(variant==Mode::trace_call)Fixture::trace2=true;
                if(variant==Mode::change_return)put(at,0x118227u);
                if(variant==Mode::change_name)put(0x61002610,0u);
                if(variant==Mode::change_owner)current=false;
                if(variant==Mode::replace)services.required_owner=Dispatch{this,true};
                if(variant==Mode::replace_site)services.instruction_cursor.literal_service_sites=false;
            });
            Fixture::observed=true;
        }
    }
    static std::uint64_t now() {
        timespec t{};
        require(clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t)==0,"Missing CPU clock");
        return std::uint64_t(t.tv_sec)*1000000000u+std::uint64_t(t.tv_nsec);
    }
    Answer run(const Json &row,unsigned repeats=0,bool disabled=false) {
        using namespace native_object_attachments::marker_attachments;
        services.required_owner=Dispatch{this};
        services.required_owner_policy={&services.required_owner.target_type(),std::this_thread::get_id(),this,&Dispatch::matches};
        if(variant!=Mode::unsealed)PhysicsLiveWorldTu15::seal(services);
        Serial count(bank,Serial::Visibility::CallBoundary);
        serial=&count;
        transfer::Owner owner{bank,count,&receipt,pc,variant==Mode::low?sp-31u:stack_base,top+4096,unwatched};
        authority=&owner;
        auto start=input;
        start.gp[4]=top;
        attach::Scope scope(owner,services,this,valid);
        if(route==Route::transfer && variant!=Mode::no_scope)scope.bind_scale(stats);
        if(disabled) {
            const auto serial_before=count.load();
            require(!scope.prepare(start,{0,input.gp[2]}) && serial_before==count.load() && !attach::Provider::current,
                    "Unexpected private 41970 entry");
            return {};
        }
        require(scope.prepare(start,{0,input.gp[2]}),"41970 prepare");
        auto route_child=[](WorldState &v,Word target,Word site){v.required(site,target,false);};
        physics_step_detail::FpScope environment(*input.floating_point);
        Observer silent;
        WorldState prefix{bank,silent,services,SourcePhysicsContactImage::TitleUpdate15};
        prefix.load(start);
        caller::Schedule<WorldState,decltype(route_child)> create(prefix,&pc,nullptr,route_child);
        create.load();
        const auto reservation=attach::reserve(create,0x1ca0u);
        require(reservation.accepted,"41970 did not grant reservation");
        const auto &region=row.at("banks").back();
        require(region.at("address").get<Word>()==stack_base,"Missing light stack");
        // Reset the now-retired 41975 probe bytes to the plain XBE
        // input. Only the post-marker call is under comparison.
        const auto bytes=decode(region.at("before"));
        const Word start_at=variant==Mode::short_frame?sp-24u:stack_base;
        bank.write(start_at,std::span(bytes).subspan(start_at-stack_base));
        controls();
        std::optional<Serial> extra;
        if(variant==Mode::extra_serial)extra.emplace(bank);
        std::optional<transfer::Scope> busy;
        if(variant==Mode::live_callee)busy.emplace(owner,services,this,valid,stats);
        WorldState s{bank,observe,services,variant==Mode::other_image ?
                     SourcePhysicsContactImage::MapPack11 : SourcePhysicsContactImage::TitleUpdate15};
        s.load(input);
        if(variant==Mode::stale_flags)s.other_flags|=0x10u;
        if(variant==Mode::broken_top)s.fp.top=9;
        const auto before=count.load();
        pc=0x41a2d;
        auto *cursor=variant==Mode::other_cursor ? &alternate : &pc;
        caller::Schedule<WorldState,decltype(route_child)> schedule(s,cursor,nullptr,route_child);
        schedule.load();
        schedule.reservation=reservation;
        Walk w{input.gp[6],input.gp[5],input.gp[7],input.gp[3],0u};
        std::string fault;
        Answer answer;
        try {
            answer.answer=schedule.primary_scale(w);
            if(repeats) {
                const auto begin=now();
                for(unsigned i=0;i<repeats;++i)answer.answer=schedule.primary_scale(w);
                answer.elapsed=now()-begin;
            }
        }
        catch(const std::exception &e){fault=e.what();}
        if(variant>=Mode::trace_call && variant<=Mode::child_output)require(changed,"Missing in-flight callback");
        answer.locals=schedule.locals;
        answer.walk={w.object,w.attachment,w.index,w.marker_count,w.marker};
        answer.gp=schedule.gp;
        answer.flags=schedule.flags.bits();
        answer.result=Result{s.save(),pc,external,count.load()-before,stats,bank.checkpoint(),stores,events,fault};
        answer.phase=*cursor;
        answer.calls=outer;
        busy.reset();
        require(!transfer::Provider::current && !attach::Provider::current,"Leaked attachment provider");
        return answer;
    }
};

struct Comparison {
    unsigned cases{},admitted{},interrupted{},faults{},outer{},inner{},physical{},stores{},high_eax{},dead_stack{},no_function{};
    std::array<unsigned,8> changed{};
    void run(const Json &row,Mode mode,bool direct) {
        const auto reference=Caller(row,mode,Route::ordinary).run(row);
        Caller candidate(row,mode,Route::transfer);
        const auto tested=candidate.run(row);
        const auto &a=reference.result,&b=tested.result;
        if(!same(a.abi,b.abi) || a.cursor!=b.cursor || a.external!=b.external || a.writes!=b.writes ||
           a.stats!=b.stats || a.memory!=b.memory || a.observed!=b.observed || a.events!=b.events ||
           a.fault!=b.fault || reference.answer!=tested.answer || reference.flags!=tested.flags ||
           reference.walk!=tested.walk || reference.gp!=tested.gp || reference.locals!=tested.locals ||
           reference.phase!=tested.phase) {
            std::cerr<<"41A31 "<<row.at("id")<<" variant "<<unsigned(mode)<<" gp "<<(a.abi.gp==b.abi.gp)
                     <<" abi "<<same(a.abi,b.abi)<<" stats "<<(a.stats==b.stats)<<" memory "<<(a.memory==b.memory)
                     <<" external "<<a.external<<"/"<<b.external<<" serial "<<a.writes<<"/"<<b.writes
                     <<" cursor "<<std::hex<<a.cursor<<"/"<<b.cursor<<" faults "<<a.fault<<"/"<<b.fault<<'\n';
            throw std::runtime_error("Scale changed state");
        }
        const bool eligible=mode<=Mode::legacy_name || (mode>=Mode::missing_constant && mode<=Mode::missing_child);
        if(reference.calls!=tested.calls+unsigned(direct && eligible)) {
            std::cerr<<"unexpected dispatch mode "<<unsigned(mode)<<" ordinary="<<reference.calls
                     <<" actual="<<tested.calls<<" expecting direct "<<(direct && eligible)<<'\n';
            throw std::runtime_error("Scale admission");
        }
        ++cases;
        admitted+=reference.calls-tested.calls;
        outer+=tested.calls;
        inner+=b.stats.native;
        if(!b.fault.empty()) {
            ++faults;
            interrupted+=reference.calls-tested.calls;
        }
        const bool fault=(mode>=Mode::reject_call && mode<=Mode::missing_child) ||
                         mode==Mode::short_frame || mode==Mode::child_object || mode==Mode::throw_observer ||
                         mode==Mode::live_x87 || mode==Mode::live_mmx;
        if(fault!=!b.fault.empty()) {
            std::cerr<<"Fault control "<<unsigned(mode)<<" "<<b.fault<<'\n';
            throw std::runtime_error("Unexpected fault");
        }
        if(mode!=Mode::simple)return;
        require(b.fault.empty() && b.abi.gp[4]==sp && tested.answer==b.abi.xmm[0][0] &&
                tested.locals==sp+0x10u && b.stats.native==row.at("expected").get<unsigned>(),"Missing dispatch");
        no_function+=!b.stats.native;
        Caller original(row,mode,Route::original);
        const auto original_run=original.run(row);
        const auto &raw=original_run.result;
        Abi expected=candidate.input;
        expected.gp=row.at("final_gp");expected.xmm=row.at("final_xmm");
        expected.eflags=row.at("final_eflags");floating(expected,row.at("final_fp"));
        if(!raw.fault.empty() || !same(expected,raw.abi)) {
            std::cerr<<"41A31 original "<<row.at("id")<<" gp "<<(expected.gp==raw.abi.gp)
                     <<" flags "<<expected.eflags<<"/"<<raw.abi.eflags<<" XMM "<<(expected.xmm==raw.abi.xmm)
                     <<" MXCSR "<<expected.floating_point->mxcsr<<"/"<<raw.abi.floating_point->mxcsr
                     <<" x87 "<<expected.x87_status<<"/"<<raw.abi.x87_status<<" "<<raw.fault<<'\n';
            throw std::runtime_error("Original instruction replay");
        }
        std::vector<Store> writes;
        for(const auto &event:row.at("writes"))
            writes.push_back({event.at("instruction"),event.at("address"),decode(event.at("before")),decode(event.at("written"))});
        require(writes==raw.observed && raw.writes==writes.size(),"Ordered physical stores");
        stores+=writes.size();
        // The prior native BCB70 already retires this scratch and differs
        // in EAX's high bytes and XMM2..4. Above, the actual port baseline
        // must still match every register and byte including those remnants.
        const bool named=row.at("expected").get<unsigned>()!=0;
        if(!named)require(same(expected,b.abi),"No-function route changed a physical register");
        high_eax+=expected.gp[0]!=b.abi.gp[0];
        require((expected.gp[0]&255)==(b.abi.gp[0]&255),"Xbox active byte changed");
        expected.gp[0]=b.abi.gp[0];
        for(unsigned i=2;i<=4;++i) {
            changed[i]+=expected.xmm[i]!=b.abi.xmm[i];
            expected.xmm[i]=b.abi.xmm[i];
        }
        require(same(expected,b.abi),"Xbox parent registers, result or status changed");
        bool dead=false;
        for(const auto &source:row.at("banks")) {
            const auto at=source.at("address").get<Word>();
            const auto data=decode(source.at("after"));
            const auto xbox=original.bank.view(at,data.size());
            const auto native=candidate.bank.view(at,data.size());
            require(std::equal(xbox.begin(),xbox.end(),data.begin()),"Original final bank mismatch");
            for(std::size_t i=0;i<data.size();++i)if(native[i]!=data[i]) {
                require(named && at+i<sp-16 && at+i>=sp-260,"Xbox visible byte difference");
                dead=true;
            }
        }
        dead_stack+=dead;
        ++physical;
    }
};
}
int main(int argc,char **argv)try {
    require(argc==3,"Supply fixture and mode");
    Json rows;
    std::ifstream(argv[1])>>rows;
    if(std::string_view(argv[2])=="disabled") {
        Caller(rows.at(0),Mode::simple,Route::transfer).run(rows.at(0),0,true);
        std::cout<<Json{{"private_41970",false}}.dump()<<'\n';
        return 0;
    }
    if(std::string_view(argv[2])=="benchmark") {
        // Same prepared fixture in both arms. The ordinary arm includes
        // the nested Shadow ABI, without the live World's wider lookup.
        constexpr unsigned repeats=8192;
        Json samples;
        for(const auto expected:{0,1}) {
            const auto &r=*std::find_if(rows.begin(),rows.end(),[expected](const Json &x){return x.at("expected")==expected;});
            for(unsigned pair=0;pair<21;++pair) {
                Answer a,b;
                for(unsigned side=0;side<2;++side) {
                    const bool fast=((pair+side)&1u)!=0;
                    (fast?b:a)=Caller(r,Mode::simple,fast?Route::transfer:Route::ordinary).run(r,repeats);
                }
                require(a.calls==repeats+1 && !b.calls && a.answer==b.answer && same(a.result.abi,b.result.abi) &&
                        a.result.memory==b.result.memory && a.result.stats==b.result.stats &&
                        a.result.writes==b.result.writes && a.result.fault.empty() && b.result.fault.empty(),
                        "Unequal timing pair");
                samples[expected?"named":"unnamed"].push_back({double(a.elapsed)/repeats,double(b.elapsed)/repeats});
            }
        }
        std::cout<<samples.dump()<<'\n';
        return 0;
    }
    Comparison c;
    const bool enabled=std::string_view(argv[2])=="direct";
    for(const auto &r:rows)c.run(r,Mode::simple,enabled);
    const auto &r=rows.at(0);
    require(r.at("expected")==1,"Missing named child");
    for(unsigned i=1;i<unsigned(Mode::end);++i)c.run(r,Mode(i),enabled);
    const Json summary{{"cases",c.cases},{"physical",c.physical},{"admitted",c.admitted},{"interrupted",c.interrupted},
        {"faults",c.faults},{"outer",c.outer},{"inner",c.inner},{"stores",c.stores},{"unnamed",c.no_function},
        {"high_eax",c.high_eax},{"retired_stack",c.dead_stack},{"xmm",c.changed}};
    std::cout<<summary.dump()<<'\n';
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}
