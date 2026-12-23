// Compare 16B6D1..16B6EA through both the checked World service and
// the direct gather provider. Physical i386 runs include the entire 145560
// child, so both in-place packed arithmetic and the PUSH residue are checked.
#include "physics/runtime/native_tu15_frame_gather_kernel.hpp"
#include "gameplay/objects/native_tu15_sandbox_object_attachment.hpp"
#include "halo2/native_weapon_effect_dispatch_tu15.hpp"
#include "native_tu15_motion_transfer_common.hpp"

namespace {
using namespace halo2;
using namespace motion_transfer_test;
namespace gather=native_frame_gather;
namespace attachment=native_sandbox_object_attachment_detail;
using State=gather::State;
constexpr Word page=0x600ef000u, sp=page+0x800u, bp=sp+0xa0u, marker=page+0x100u;
constexpr Word output=bp-0x60u, alternate=page+0x400u;
enum class Test {
    clean,stale_registers,separate,late_policy,changed_executor,changed_marker,changed_frame,wrong_site,
    trace,second_trace,owner,services,cursor,no_cursor,receipts,no_anchor,watch_push,watch_return,
    watch_matrix,low,high,live_x87,live_mmx,busy,every_store,split_push,split_left,split_right,
    alias_index,alias_left,alias_argument,alias_cursor,record,observer,redirect,modify_right,modify_index,
    bank_observer,guard,read_only,missing_parent,missing_marker,missing_right,missing_left,
    interrupt,reject_push,reject_return,reject_middle,count
};
struct Result {
    Abi after{};
    std::vector<Word> events;
    std::vector<Store> observed;
    std::string fault;
    std::uint64_t writes{};
    Word calls{},pc{};
    SourceRuntimeMemory::Checkpoint memory;
};
struct Fixture {
    Test test;
    SourceRuntimeMemory bank;
    Services services;
    Observer observe;
    Abi input{};
    bool trace{},trace2{},watched{},guarded{};
    std::shared_ptr<std::array<Word,1024>> shared;
    Word storage{},other{};
    Word &pc;
    Word source{},node{},record{};
    Result out;
    void put(Word address,Word value) {bank.write(address,std::as_bytes(std::span(&value,1)));}
    Word word(Word at) const {return physics_step_detail::r(bank,at,4);}
    struct Required {
        Fixture *fixture;
        void operator()(SourcePhysicsContactMemory &m,const SourcePhysicsContactRuntimeCall &call,
                        Abi &a,const Observer &o) const {
            auto &f=*fixture;
            require(&m==&f.bank && !call.tail && call.instruction==0x16b6e6 && call.target==0x145560,
                    "Wrong attachment matrix boundary");
            ++f.out.calls;
            native_weapon_effect_dispatch_tu15_run(m,call.target,a,f.services,o);
        }
        static bool matches(const Services::RequiredOwner &fn,const void *context) noexcept {
            const auto *p=fn.target<Required>();
            return p && p->fixture==context;
        }
    };
    Fixture(const Json &row,Test t):test(t),
        shared(t==Test::alias_cursor?std::make_shared<std::array<Word,1024>>():nullptr),
        pc(shared?(*shared)[(output-page)/4u]:storage),source(row.at("source_address")),
        node(row.at("node")),record(test==Test::alias_index?sp-6u:marker) {
        input.gp=row.at("gp");input.xmm=row.at("xmm");input.eflags=row.at("eflags");input.fs_base=0x60200000u;
        floating(input,row.at("before_fp"));
        if(test==Test::live_x87){input.x87_depth=1;input.x87[0]=-1.75L;}
        if(test==Test::live_mmx){input.active_mmx.emplace();input.x87_status=0;}
        if(test==Test::changed_marker)input.gp[3]+=4;
        if(test==Test::changed_frame)input.gp[5]+=4;
        if(test==Test::alias_index)input.gp[3]=record;
        const auto fields=row.at("fields").get<std::array<Word,26>>();
        std::array<std::byte,4096> bytes{};
        const Word destination=input.gp[5]-0x60u;
        std::memcpy(bytes.data()+(source-page),fields.data(),52);
        std::memcpy(bytes.data()+(destination-page),fields.data()+13,52);
        bytes[record+2u-page]=std::byte(node);
        if(test==Test::alias_left)source=output;
        if(test==Test::alias_argument)source=sp-8u;
        const Word parent=source-12u-(test==Test::alias_index?(output&255u):node)*52u;
        std::memcpy(bytes.data()+(input.gp[5]+12u-page),&parent,4);
        if(shared) {
            std::memcpy(shared->data(),bytes.data(),bytes.size());
            auto writable=std::as_writable_bytes(std::span(*shared));
            bank.mount(page,std::make_shared<SourceRuntimeMemoryBacking>(shared,writable),Access::ReadWrite,"cursor");
        } else {
            Word start=page;
            auto mount=[&](Word end,Access permission=Access::ReadWrite) {
                bank.mount(start,std::span(bytes).subspan(start-page,end-start),permission,"attachment");
                start=end;
            };
            if(test==Test::separate){mount(sp-8u);mount(output);}
            if(test==Test::split_push)mount(sp-4u);
            if(test==Test::split_left)mount(source+16u);
            if(test==Test::split_right)mount(output+16u);
            if(test==Test::read_only){mount(output+32u);mount(output+40u,Access::ReadOnly);}
            if(test==Test::missing_parent){mount(bp+12u);start+=4u;}
            if(test==Test::missing_marker){mount(marker+2u);start+=1u;}
            if(test==Test::missing_right){mount(output+4u);start+=4u;}
            if(test==Test::missing_left){mount(source+44u);start+=8u;}
            mount(page+4096u);
        }
        services.instruction=[this](Word p){pc=p;};
        services.instruction_cursor={&pc,&trace,&trace2,literal_sites,std::this_thread::get_id(),
                                     &services.instruction.target_type(),true,true};
        services.required_owner=Required{this};
        services.required_owner_policy={&services.required_owner.target_type(),std::this_thread::get_id(),
                                        this,&Required::matches};
        if(test==Test::owner)services.required_owner_policy.owner=&bank;
        if((test>=Test::observer && test<=Test::modify_index) || test==Test::interrupt)
            observe=[this](const Store &store) {
                out.observed.push_back(store);
                if(test==Test::redirect && store.instruction==0x16b6d7u)put(sp-4u,alternate);
                if(test==Test::modify_right && store.instruction==0x1455cdu)put(output+4u,0x7f800012u);
                if(test==Test::modify_index && store.instruction==0x16b6d7u)put(marker+2u,node^1u);
                if(test==Test::interrupt && store.instruction==0x145605u)throw FormatError("observer fault");
            };
        if(test==Test::bank_observer) {
            source_runtime_register_write_observer(bank,&watched,[this](Word at,std::size_t size) {
                out.events.insert(out.events.end(),{pc,at,Word(size)});
            });
            watched=true;
        }
        if(test==Test::guard || test>=Test::reject_push) {
            source_runtime_register_write_guard(bank,this,[this](Word at,std::size_t size) {
                out.events.insert(out.events.end(),{pc,at,Word(size)});
                if((test==Test::reject_push && at==sp-4u) || (test==Test::reject_return && at==sp-8u) ||
                   (test==Test::reject_middle && at==output+32u))throw FormatError("guard refusal");
            });
            guarded=true;
        }
        PhysicsLiveWorldTu15::seal(services);
    }
    ~Fixture() {
        if(guarded)source_runtime_unregister_write_guard(bank,this);
        if(watched)source_runtime_unregister_write_observer(bank,&watched);
    }
    void call(State &s) {
        auto dispatch=[](State &v,Word target,Word site){v.required(site,target,false);};
        auto unused=[](auto&&...){throw std::logic_error("Unexpected matrix producer");};
        using Frame=attachment::Adapter<State,decltype(dispatch),decltype(unused),decltype(unused)>;
        native_object_tick_detail::Trace<State> recording;
        Frame frame(s,test==Test::no_cursor?nullptr:&pc,test==Test::record?&recording:nullptr,dispatch,unused,unused);
        frame.load();
        if(test==Test::stale_registers){s.gp.fill(0x12345678);s.flags.zf=!s.flags.zf;}
        native_object_tick_detail::boundary::Memory<Frame> memory{frame};
        const Word parent=memory.load32(attachment::Access::arg_parent_nodes,frame.ebp_slot(0x0c));
        if(test==Test::wrong_site)pc=0x16b6d4u;
        if(test==Test::late_policy)services.required_owner_policy.owner=nullptr;
        if(test==Test::changed_executor)services.instruction_cursor.executor={};
        trace=test==Test::trace;
        trace2=test==Test::second_trace;
        attachment::Kept held;
        frame.compose_145560(memory,parent,record,held);
        require(frame.previous==0x16b6e6 && held.slot_ptr==s.gp[6] && held.unit_or_sub==s.gp[3] &&
                held.mask_or_marker==s.gp[7] && frame.gp==s.gp && frame.flags.bits()==s.flags.bits(),
                "Lost attachment registers");
        if(test==Test::record)require(recording.calls.size()==1,"Missing matrix call record");
    }
    Result run(bool candidate) {
        physics_step_detail::FpScope host(*input.floating_point);
        Serial serial(bank,test==Test::every_store?Serial::Visibility::EveryStore:Serial::Visibility::CallBoundary);
        const auto allowed=[](const void *p,Word at,std::size_t size) noexcept {
            const auto test=*static_cast<const Test*>(p);
            const Word anchor=test==Test::watch_push?sp-4u:test==Test::watch_return?sp-8u:
                              test==Test::watch_matrix?output+51u:0u;
            return anchor<at || anchor>=at+size;
        };
        gather::Owner owner{bank,serial,test==Test::receipts?nullptr:&test,test==Test::cursor?other:pc,
                           test==Test::low?sp-4u:page,test==Test::high?output+44u:page+4096u,allowed};
        if(test==Test::no_anchor)owner.unwatched=nullptr;
        auto copy=services;
        State state{bank,observe,services,SourcePhysicsContactImage::TitleUpdate15};
        state.load(input);
        {
            std::optional<Lease> busy;
            if(test==Test::busy)busy.emplace(bank,std::array{gather::Range{sp-8u,8u}});
            std::optional<gather::Scope> scope;
            if(candidate)scope.emplace(owner,test==Test::services?copy:services);
            try {call(state);}
            catch(const std::exception &error){out.fault=error.what();}
        }
        require(!gather::Provider::current,"Stale gather scope");
        out.pc=pc;
        out.after=state.save();
        out.writes=serial.load();
        out.memory=bank.checkpoint();
        return std::move(out);
    }
};

struct Checks {
    bool control;
    unsigned comparisons{},physical{},accepted{},fallbacks{},faults{};
    void verify_entry(const Json &row,const Fixture &f,const Result &out) {
        auto expected=f.input;
        expected.gp=row.at("final_gp");expected.xmm=row.at("final_xmm");
        floating(expected,row.at("final_fp"));
        // IMUL only defines OF and CF. Preserve the TU1.5 port's previous
        // values for PF, AF, ZF, SF in the full comparison with the owner.
        expected.eflags=(row.at("final_eflags").get<Word>()&~0xd4u)|(f.input.eflags&0xd4u);
        if(!same(expected,out.after)) {
            differences(expected,out.after);
            throw std::runtime_error("Attachment product differs from physical TU1.5");
        }
        const auto observed=Fixture(row,Test::observer).run(false);
        require(observed.observed.size()==11 && out.writes==11 && out.pc==0x14566eu,"Incomplete product");
        for(unsigned i=0;i<11;++i) {
            const auto &record=observed.observed[i];
            const auto &x=row.at("writes").at(i);
            require(record.instruction==x[0] && record.address==x[1] &&
                    record.before==decode(x[2]) && record.written==decode(x[3]),"Original write differs");
            const auto bytes=f.bank.view(record.address,record.written.size());
            require(std::equal(bytes.begin(),bytes.end(),record.written.begin(),record.written.end()),
                    "Direct product lost a stack or matrix word");
        }
        ++physical;
    }
    void compare(const Json &row,Test test) {
        const auto ref=Fixture(row,test).run(false);
        Fixture f(row,test);
        const auto got=f.run(true);
        const bool direct=!control && test<=Test::separate;
        if(!same(ref.after,got.after) || ref.pc!=got.pc || ref.events!=got.events || ref.observed!=got.observed ||
           ref.memory!=got.memory || ref.writes!=got.writes || ref.calls!=got.calls+direct || ref.fault!=got.fault) {
            std::cerr<<"Calls "<<ref.calls<<'/'<<got.calls<<" PC "<<ref.pc<<'/'<<got.pc<<" stores "
                     <<ref.writes<<'/'<<got.writes<<" faults "<<ref.fault<<'/'<<got.fault<<'\n';
            differences(ref.after,got.after);
            throw std::runtime_error("Attachment product differs from checked World service");
        }
        const bool failed=test>=Test::read_only || test==Test::live_mmx;
        if(failed!=!got.fault.empty())throw std::runtime_error("Unexpected fault path "+got.fault);
        if(test==Test::clean)verify_entry(row,f,got);
        if(test==Test::redirect)require(got.after.gp[0]==alternate,"Ignored the changed destination");
        if(test==Test::modify_index)require(got.after.gp[1]==f.source+((f.node&1u)?-52u:52u),"Stale node index");
        if(test==Test::missing_marker)require(got.pc==0x16b6d8 && got.writes==1,"Missed marker fault prefix");
        if(test==Test::missing_right)require(got.pc==0x145641 && got.writes==8,"Lost committed rows");
        if(test==Test::reject_middle)require(got.pc==0x145605 && got.writes==5,"Guarded store prefix");
        if(test==Test::guard || test==Test::bank_observer)
            require(got.events.size()==33,"Missing observed writes");
        ++comparisons;
        accepted+=direct;
        fallbacks+=got.calls;
        faults+=failed;
    }
};
}

int main(int argc,char **argv) try {
    require(argc==3,"Expected cases and mode");
    const Json rows=Json::parse(std::ifstream(argv[1]));
    Checks checks{std::string_view(argv[2])=="control"};
    for(const auto &row:rows) {
        if(checks.control && row.at("id")>=8)break;
        for(unsigned n=0;n<unsigned(Test::count);++n) {
            if(n && (checks.control || row.at("id")>=8))break;
            try {checks.compare(row,Test(n));}
            catch(...) {
                std::cerr<<"Mode "<<argv[2]<<" case "<<row.at("name")<<" variant "<<n<<'\n';
                throw;
            }
        }
    }
    std::cout<<Json{{"comparisons",checks.comparisons},{"physical",checks.physical},{"accepted",checks.accepted},
                    {"fallbacks",checks.fallbacks},{"faults",checks.faults}}.dump()<<'\n';
    return 0;
} catch(const std::exception &e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
