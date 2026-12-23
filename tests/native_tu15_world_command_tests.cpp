#include "native_tu15_frame_misc_harness.hpp"
#include "physics/runtime/native_tu15_world_command.hpp"
#include "gameplay/multiplayer/native_tu15_command_fields.hpp"
#include <cfenv>
#include <tuple>

using namespace frame_misc_harness;
namespace {
using Word=std::uint32_t;
constexpr Word stack=0x20100570, clock_bank=0x80401840, props=0x80405020;
constexpr Word object=0x80409130, session=0x80804200, snapshot=0x80907601;
constexpr Word pressure=0x1496f0,sweep=0x283380,fields=0x25c290;
struct ObservedWorldState : WorldState {
    using WorldState::WorldState;
    bool selected_observation_pcs{};
};
enum class Mode { plain, cursor, trace, dynamic, census };
enum class Action { mark, read, write, observe, child };
struct Outcome : Result {
    using Event=std::tuple<Action,Word,Word,Word>;
    std::vector<Event> events;
    std::size_t reject{};
    bool record_cursor{},installed{};
    unsigned reports{},levels{},attempts{};
    void visit(Action action, Word address, Word width=0) {
        if(events.size()>60000)throw std::runtime_error("Unexpected event limit");
        events.emplace_back(action,record_cursor?cursor:0,address,width);
        if(reject==events.size())throw std::runtime_error("Interrupted command frame");
    }
};
Outcome* current{};
struct Bank : Memory {
    std::unique_ptr<SourceDirectPageIndex> index;
    explicit Bank(const Memory& memory,bool direct):Memory(memory.clone()) {
        if(!direct)return;
        index=std::make_unique<SourceDirectPageIndex>();
        for(const auto& [number,page]:pages) {
            auto& block=index->blocks[number>>10];
            if(!block)block=std::make_unique<SourceDirectPageIndex::Block>();
            (*block)[number&1023].bytes=page->data();
        }
        direct_pages_=index.get();
    }
    void read(Word at,std::span<std::byte> out) const override {
        current->visit(Action::read,at,out.size());
        Memory::read(at,out);
    }
    void write(Word at,std::span<const std::byte> in) override {
        current->visit(Action::write,at,in.size());
        Memory::write(at,in);
    }
};
void invoke(Word entry,ObservedWorldState& state,bool installed);

// Children may change live globals, flags and the volatile registers. Keep
// the authentic ABI and return-slot order even in a nested guard entry.
void child(ObservedWorldState& s,Word target,Word site=0) {
    auto& g=s.gp;
    const auto after=r(s.memory,g[4]);
    log_call(mix(mix(entry_hash(s,target),after),site));
    current->visit(Action::child,target,after);
    const auto scenario=policy%16;
    Word value=0,arguments=0;
    switch(target) {
    case 0x149ad0: {
        const auto n=current->levels++;
        switch(scenario) {
        case 1:value=1;break;
        case 2:value=n==0?2:0;break;
        case 3:value=n<2?3:1;break;
        case 6:value=n<13?3:0;break;
        case 7:value=n<61?2:1;break;
        case 8:value=n<4?2:0;break;
        case 9:value=n<5?3:0;break;
        case 11:value=0xffffffffu;break;
        case 12:value=n<16?2:0;break;
        default:value=2;break;
        }
        break;
    }
    case 0x1cd130:
        arguments=4;
        w(s.memory,s.observe,target,0x486058,4,scenario==3?98:44);
        break;
    case 0x1ccbe0:
        arguments=12;
        if(scenario==9 && !current->attempts)
            w(s.memory,s.observe,target,g[4]+0x30,4,0xfffffffeu);
        if(scenario==14 && !current->attempts) {
            s.push(target,0x1ccbff);
            invoke(pressure,s,current->installed);
        }
        ++current->attempts;
        value=0xface0000u | (scenario==3 || (scenario>=6 && scenario<=9) || scenario==12);
        break;
    case 0x1cb330:
        if(scenario==6)w(s.memory,s.observe,target,0x486070,4,0);
        break;
    case 0x1cb220:
        w(s.memory,s.observe,target,clock_bank+8,4,101);
        break;
    case 0x149680:
        w(s.memory,s.observe,target,0x486070,4,17);
        break;
    case 0x1498a0:
        w(s.memory,s.observe,target,clock_bank+8,4,0x80000002);
        break;
    default:throw std::logic_error("Unexpected pressure child");
    }
    g[0]=value;
    g[1]=target^after;
    g[2]=site^0x543210ff;
    s.flags.minus(g[2],g[1],4);
    s.xmm[2]=_mm_set_ss(.125f);
    s.pop();
    g[4]+=arguments;
}
void run_148740(ObservedWorldState& s){child(s,0x149ad0);}
void run_1482f0(ObservedWorldState& s){child(s,0x149680);}
void run_1c5ff0(ObservedWorldState& s){child(s,0x1cb220);}
void dispatch(ObservedWorldState& s,Word target,Word site,bool tail) {
    if(tail)throw std::logic_error("Unexpected tail call");
    child(s,target,site);
}
#include "world_command_bodies.inc"
void invoke(Word entry,ObservedWorldState& state,bool installed) {
    if(installed)candidate::run(entry,state);
    else original::run(entry,state);
}

Case fixture(Word entry,unsigned n,std::mt19937& rng) {
    Case c;
    random_abi(rng,c,stack);
    c.policy=n;
    auto& m=c.memory;
    for(Word at=stack-0x90;at<stack+0x40;at+=4)m.put(at,rng());
    const auto k=n%16;
    if(entry==pressure) {
        m.put(0x48b873,k==0?1:0,1);
        m.put(0x48b872,0xa5,1);
        m.put(0x486058,k==4?97:k==10?0xffffffffu:55);
        m.put(0x486070,k==12?0:1);
        m.put(0x51df54,clock_bank);
        m.put(clock_bank+8,100);
        if(n>=64) {
            if(n%23==0)m.denied_write=0x48b873;
            if(n%31==0)m.drop(0x486058);
            if(n%47==0)m.drop(clock_bank);
        }
    } else if(entry==sweep) {
        constexpr Word owner=0x80403fd0,body_pool=0x80406510,bodies=0x80407400;
        constexpr Word object_pool=0x80408600,objects=0x80408830,exclusions=0x80500220;
        const Word list=k==7?props+0xfdc:props;
        const Word count=k==0?0:k==1?0xffffffffu:k==8?1:5;
        m.put(stack+4,owner);
        m.put(owner+0x30,list);m.put(owner+0x34,count);
        for(Word i=0;i<5;++i) {
            m.put(list+8*i,(i==k%5 && k!=2)?0x2001u:0x2002u+i);
            m.put(list+8*i+4,k==3?0xffffffffu:0x8abc0002u);
        }
        m.put(0x52be5c,body_pool);m.put(body_pool+0x44,bodies);
        m.put(bodies+8,0xfedc0003u);m.put(bodies+160*2+8,0xfedc0003u);
        m.put(0x4ecbd0,object_pool);m.put(object_pool+0x44,objects);
        m.put(objects+12*3+8,object);
        m.put(object+0xc0,0xab00u | (k==4?0:k%2?2:4),2);
        const Word id=0xabcdef11u;
        m.put(object+0xb8,k==5?0xffffffffu:id);
        m.put(0x51daf0,exclusions);
        m.put(exclusions+0x1d80,k==6?0:k==7?0x80000000u:4);
        for(Word i=0;i<4;++i)m.put(exclusions+0x1d00+i*4,k>=10 && i==k%4?id:rng());
        if(n>=64) {
            if(n%11==0)m.drop(list);
            if(n%17==0)m.drop(object);
            if(n%19==0)m.drop(exclusions+0x1d00);
            if(n%31==0)m.put(owner+0x34,0x7fffffffu);
        }
    } else {
        const unsigned variant=n%32;
        const Word dst=variant==17?session+8:variant==18?snapshot+0x9f9:variant==19?session+6:snapshot;
        const Word mask=variant==20?stack+4:variant==21?session+8:0x80b08810u;
        m.put(0x4f63b8,session);
        m.put(stack+4,n<32?31:((n/32)%32));
        m.put(stack+8,mask);m.put(stack+12,dst);
        if(variant!=20)m.put(mask,rng());
        if(variant==15 || variant==16)c.abi.eflags|=1024u;
        else c.abi.eflags&=~1024u;
        for(Word i=0;i<14;++i) {
            const Word value=rng();
            m.put(session+6+i*2,value,2);
            m.put(dst+i*2,value^(variant==i+1),2);
        }
        m.put(session+0x6c,variant%3?0x145:0x45,2);m.put(dst+28,0x45,1);
        m.put(session+0xc08,variant%4,1);m.put(dst+29,variant%3==0?0:255,1);
        m.put(session+0x6e,0x789a,2);m.put(dst+30,variant%2?0x789a:0x8899,2);
        m.put(session+0xe0,0xfedc,2);m.put(dst+32,variant%2?0x8888:0xfedc,2);
        if(n>=64) {
            if(n%19==0)m.denied_write=mask;
            if(n%29==0)m.drop(dst);
            if(n%31==0)m.drop(session);
            if(n%43==0)m.write_clear_dword_addr=mask;
        }
    }
    if(n>=64 && n%53==0)m.drop(stack);
    return c;
}

Outcome evaluate(Bank& bank,Word entry,const Case& c,bool installed,bool selected,Mode mode,std::size_t reject) {
    Outcome out;
    out.installed=installed;
    out.reject=reject;
    out.record_cursor=mode!=Mode::plain && mode!=Mode::census;
    current=&out;
    bool trace=mode==Mode::trace;
    SourcePhysicsWorldRuntimeServices services;
    if(mode!=Mode::plain)services.instruction=[&](Word pc) {
        out.cursor=pc;
        ++out.reports;
        if(trace) {
            out.instructions.push_back(pc);
            out.visit(Action::mark,pc);
        }
    };
    constexpr std::array sites{0x38846eu,0x21f590u,0x33b595u};
    if(mode==Mode::cursor || mode==Mode::dynamic) {
        auto& cursor=services.instruction_cursor;
        cursor.position=&out.cursor;
        cursor.service_sites=sites;
        cursor.callback_type=&services.instruction.target_type();
        cursor.executor=std::this_thread::get_id();
        cursor.literal_service_sites=true;
        cursor.first_trace=&trace;
    }
    SourcePhysicsContactRecordObserver observe;
    if(mode!=Mode::plain)observe=[&](const SourcePhysicsContactRecordStore& event) {
        out.stores.push_back(event);
        out.visit(Action::observe,event.address,event.written.size());
        if(mode==Mode::dynamic) {
            trace=true;
            if(event.instruction==0x25c2f5)bank.put(session+8,0xab31,2);
            if(event.instruction==0x25c359)bank.put(stack+4,0x10,1);
            if(event.instruction==0x149718)bank.put(0x486058,99);
            if(event.instruction==0x283387)bank.put(props,0x2001);
        }
    };
    std::fenv_t saved;
    std::fegetenv(&saved);
    ObservedWorldState state{bank,observe,services,SourcePhysicsContactImage::TitleUpdate15};
    state.load(c.abi);
    state.selected_observation_pcs=selected;
    _mm_setcsr(c.mxcsr);
    policy=c.policy;
    call_log=&out.calls;
    try{invoke(entry,state,installed);}
    catch(const std::exception& e){out.fault=e.what();}
    call_log=nullptr;
    out.abi=state.save();
    out.mxcsr=_mm_getcsr();
    std::fesetenv(&saved);
    current=nullptr;
    return out;
}
struct Summary {
    std::uint64_t compared{},faults{},calls{},stores{},instructions{},pages{};
    std::set<Word> visited;
    std::set<std::pair<Action,Word>> cuts;
};
bool compare(Summary& summary,Word entry,const Case& c,bool direct,bool selected,Mode mode,std::size_t reject=0) {
    Bank left(c.memory,direct),right(c.memory,direct);
    auto a=evaluate(left,entry,c,false,selected,mode,reject);
    auto b=evaluate(right,entry,c,true,selected,mode,reject);
    if(a.fault!=b.fault || (reject && a.fault!="Interrupted command frame") ||
       (!reject && c.policy<64 && !a.fault.empty()) || a.events!=b.events || a.calls!=b.calls ||
       a.stores!=b.stores || a.instructions!=b.instructions || (a.record_cursor && a.cursor!=b.cursor) ||
       (mode==Mode::census && b.reports) || a.mxcsr!=b.mxcsr || !same_abi(a.abi,b.abi) || !left.same(right)) {
        std::fprintf(stderr,"Owner %x case %u direct %d selected %d mode %d cut %zu: '%s'/'%s', "
            "events %zu/%zu, calls %zu/%zu, stores %zu/%zu, cursor %x/%x, flags %x/%x, marks %zu/%zu\n",
            entry,c.policy,direct,selected,int(mode),reject,a.fault.c_str(),b.fault.c_str(),a.events.size(),b.events.size(),
            a.calls.size(),b.calls.size(),a.stores.size(),b.stores.size(),a.cursor,b.cursor,a.abi.eflags,b.abi.eflags,
            a.instructions.size(),b.instructions.size());
        for(unsigned j=0;j<8;++j)if(a.abi.gp[j]!=b.abi.gp[j])
            std::fprintf(stderr,"  gp%u %x/%x\n",j,a.abi.gp[j],b.abi.gp[j]);
        for(std::size_t j=0;j<std::min(a.events.size(),b.events.size());++j)if(a.events[j]!=b.events[j]) {
            const auto [ka,pa,aa,wa]=a.events[j];const auto [kb,pb,ab,wb]=b.events[j];
            std::fprintf(stderr,"  event %zu code %u/%u pc %x/%x addr %x/%x width %u/%u\n",
                j,unsigned(ka),unsigned(kb),pa,pb,aa,ab,wa,wb);
            break;
        }
        return false;
    }
    ++summary.compared;
    summary.faults+=!a.fault.empty();
    summary.stores+=a.stores.size();
    summary.calls+=a.calls.size();
    summary.instructions+=a.instructions.size();
    summary.pages+=direct;
    if(!reject && mode==Mode::trace && c.policy<32 && !direct && selected) {
        summary.visited.insert(a.instructions.begin(),a.instructions.end());
        for(std::size_t i=0;i<a.events.size();++i) {
            const auto [action,pc,at,width]=a.events[i];
            if(summary.cuts.emplace(action,pc).second &&
               !compare(summary,entry,c,direct,selected,mode,i+1))return false;
        }
    }
    return true;
}
}

int main(int argc,char** argv)try {
    const bool census=native_census_detail::enabled() && !native_census_detail::count_native_reports();
    const bool reference=std::getenv("HALO2_REFERENCE_WORLD_COMMAND");
    const unsigned cases=argc>1?unsigned(std::stoul(argv[1])):500;
    if(cases<32)throw std::runtime_error("Need at least 32 cases per owner");
    std::mt19937 rng(0x148360);
    Summary totals;
    for(const auto entry:{pressure,sweep,fields}) {
        const auto start=totals.compared;
        for(unsigned n=0;n<cases;++n) {
            auto c=fixture(entry,n,rng);
            for(bool selected:{false,true}) {
                if(entry==fields && !selected)continue;
                if(census) {
                    if(!compare(totals,entry,c,n%2,selected,Mode::census))return 1;
                } else for(const auto mode:{Mode::plain,Mode::cursor,Mode::trace,Mode::dynamic}) {
                    const bool direct=n>=32 && (n%3)!=0;
                    if(!compare(totals,entry,c,direct,selected,mode))return 1;
                    if(n<32 && !compare(totals,entry,c,true,selected,mode))return 1;
                }
            }
        }
        std::printf("entry=%x compared=%llu\n",entry,(unsigned long long)(totals.compared-start));
    }
    if(!census) {
        for(auto marker:expected_sites)if(!totals.visited.contains(marker)) {
            std::fprintf(stderr,"Missing authentic marker %x\n",marker);
            return 1;
        }
        if(totals.visited.size()!=std::size(expected_sites))throw std::runtime_error("Unexpected marker");
    }
    std::printf("PASS compared=%llu faults=%llu children=%llu stores=%llu marks=%llu direct=%llu "
                "sites=%zu cuts=%zu reference=%d census=%d\n",
        (unsigned long long)totals.compared,(unsigned long long)totals.faults,
        (unsigned long long)totals.calls,(unsigned long long)totals.stores,
        (unsigned long long)totals.instructions,(unsigned long long)totals.pages,
        totals.visited.size(),totals.cuts.size(),reference,census);
    return 0;
}catch(const std::exception& e){std::fprintf(stderr,"%s\n",e.what());return 1;}
