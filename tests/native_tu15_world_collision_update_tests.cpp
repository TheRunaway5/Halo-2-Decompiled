// Built in a temporary directory by validate_native_world_collision_update_tu15.py.
#include "native_tu15_frame_misc_harness.hpp"
#include "native_tu15_world_leaves_remap.hpp"
#include "physics/runtime/native_tu15_world_bound_sweep.hpp"

namespace {
using namespace frame_misc_harness;
namespace owner=halo2::native_world_collision_update;
using Word=std::uint32_t;
struct ObservedWorldState:WorldState {
    using WorldState::WorldState;
    bool selected_observation_pcs{};
};
using State=ObservedWorldState;
Word world_observation_pc(Word canonical,Word tu15,const State& s) {
    return s.selected_observation_pcs && s.image==SourcePhysicsContactImage::TitleUpdate15?tu15:canonical;
}
constexpr Word sp=0x2120f20u,base=0x2100000u,output=0x2110000u;
constexpr Word entries=base+0x100,boxes=base+0x200,nodes=base+0x600,markers=base+0xa00;
constexpr Word added=base+0xc00,removed=base+0xd00;
constexpr Word constants=0x41c680u;
constexpr Word reserve_sites[]={0x2ea521u,0x2ea571u,0x2ea653u,0x2ea694u,0x2ea752u,0x2ea860u,
    0x2ea96du,0x2eaa52u,0x2eab25u,0x2eabf5u,0x2eacbbu,0x2eada4u,0x2eae74u,0x2eaf44u};
unsigned growth_mask{};

// The World allocator has an independent owner. Observe every actual CALL
// frame here and return changed scratch registers to both parent routes.
void run_2df780(State& s) {
    const auto top=s.gp[4];
    const auto address=physics_step_detail::r(s.memory,top,4);
    const auto header=physics_step_detail::r(s.memory,top+4,4);
    const auto stride=physics_step_detail::r(s.memory,top+8,4);
    const auto site=std::ranges::find(reserve_sites,address);
    if(site==std::end(reserve_sites) || (stride!=2 && stride!=8))
        throw std::runtime_error("Unknown reserve site");
    growth_mask|=1u<<(site-reserve_sites);
    log_call(mix(mix(entry_hash(s,address),header),stride));
    s.gp[0]=0x88888888u;s.gp[1]=0x99999999u;s.gp[2]=0xaaaaaaaau;
    s.flags.logic(0,4);s.xmm[0]=_mm_set1_ps(-1.f);
    if(policy==5)throw std::runtime_error("Interrupted capacity change");
    s.pop();
}

#include "collision_update_bodies.inc"

Case sweep(std::mt19937& rng,unsigned index) {
    Case c;
    const auto stack=sp-(index&3u)*4;
    random_abi(rng,c,stack);
    c.abi.gp[1]=base;
    auto& m=c.memory;
    constexpr unsigned bodies=9;
    const unsigned count=index%31==0?0:1+index%3;
    const bool tight=index%2;
    const Word capacity=tight?0u:0x80000100u;
    m.put(stack,rng());m.put(stack+4,entries);m.put(stack+8,boxes);
    m.put(stack+12,count);m.put(stack+16,added);m.put(stack+20,removed);
    m.put(base+0x40,nodes);m.put(base+0x78,markers);
    m.put(added,output);m.put(added+8,capacity);
    m.put(removed,output+0x400);m.put(removed+8,capacity);
    m.put(output,0);
    const auto scalar=[&](Word p,float x){m.put(p,std::bit_cast<Word>(x));};
    for(unsigned lane=0;lane<4;++lane) {
        scalar(constants+4*lane,8388608.f);
        scalar(constants+16+4*lane,128.f);
        scalar(constants+32+4*lane,8388096.f);
        scalar(base+16+4*lane,0.f);scalar(base+32+4*lane,0.f);scalar(base+48+4*lane,128.f);
    }
    for(unsigned n=0;n<bodies;++n) {
        const auto marker=markers+32*n;
        m.put(nodes+16*n+12,index%4 && n>=count && !(n%2)?32*n+1:0x04000000u+4*n);
        m.put(marker+4,output+0x802+64*n);
        m.put(marker+12,capacity);
        if(index%5==0) {
            m.put(marker+8,3);m.put(marker+12,3);
            for(unsigned i=0;i<3;++i)m.put(output+0x802+64*n+2*i,i,2);
        }
    }
    for(unsigned n=0;n<count;++n) {
        m.put(entries+4*n,entries+32+4*n);m.put(entries+32+4*n,n);
        for(unsigned axis=0;axis<4;++axis) {
            const auto lo=rng()%470u+30u,hi=lo+2u+rng()%260u;
            scalar(boxes+n*32+axis*4,float(lo));
            scalar(boxes+n*32+16+axis*4,float(hi));
        }
        if(index%13==0) {
            m.put(boxes+n*32,0x7f800123u);m.put(boxes+n*32+16,0x7f800000u);
            m.put(base+16,0x7fcabcdeu);
        }
    }
    for(unsigned axis=0;axis<3;++axis) {
        constexpr Word low[]{8,0,2},high[]{10,4,6};
        const auto list=base+0x700u+0x100u*axis;
        m.put(base+0x4c+12*axis,list);
        std::vector<std::pair<Word,Word>> values;
        for(unsigned n=0;n<bodies;++n) {
            const Word start=(rng()%210u+25u)*2u;
            values.emplace_back(start,n);
            values.emplace_back(start+1u+2u*(rng()%135u),n);
        }
        std::sort(values.begin(),values.end());
        m.put(list,0);unsigned position=1;
        for(auto [v,n]:values) {
            m.put(list+4*position,v|(n<<16));
            m.put(nodes+16*n+((v&1u)?high[axis]:low[axis]),position,2);
            ++position;
        }
        m.put(list+4*position,65535u);
    }
    switch(index%47) {
    case 0:m.drop(constants);break;
    case 1:m.drop(output);break;
    case 2:m.denied_write=stack-4;break;
    case 3:m.denied_write=added+4;break;
    case 4:m.denied_write=removed+4;break;
    case 5:c.policy=5;break;
    case 6:m.denied_write=stack+8;break;
    case 7:m.denied_write=nodes+6;break;
    case 8:m.denied_write=nodes+8;break;
    case 9:m.denied_write=nodes;break;
    case 10:m.denied_write=((stack-4)&~15u)-0x70u+0x38u;break;
    case 11:case 12:case 13:case 14:case 15:case 16:case 17:case 18:
        c.policy=0x10000u+unsigned(rng()%450u);break;
    }
    return c;
}

// Compare every individual access, including preimage reads and the address
// at which an injected provider failure interrupts the frame.
struct Access {
    Word pc,address,size;
    bool store;
    std::array<std::byte,16> data{};
    bool operator==(const Access&)const=default;
};
struct Bank final:SourcePhysicsContactMemory {
    Memory& memory;
    const Word& cursor;
    std::vector<Access>& trace;
    unsigned stop;
    Bank(Memory& m,const Word& current,std::vector<Access>& log,unsigned failure)
        :memory(m),cursor(current),trace(log),stop(failure) {}
    void record(Word at,std::span<const std::byte> bytes,bool store)const {
        if(bytes.size()>16)throw std::logic_error("Unexpected World access width");
        Access event{census_mode?0u:cursor,at,Word(bytes.size()),store};
        std::memcpy(event.data.data(),bytes.data(),bytes.size());
        trace.push_back(event);
        if(trace.size()==stop)throw std::runtime_error("World provider interrupted");
    }
    void read(Word at,std::span<std::byte> bytes)const override {
        memory.read(at,bytes);record(at,bytes,false);
    }
    void write(Word at,std::span<const std::byte> bytes)override {
        record(at,bytes,true);memory.write(at,bytes);
    }
};
Case groups(std::mt19937& rng,unsigned index) {
    Case c;
    random_abi(rng,c,sp);
    auto& m=c.memory;
    const Word a=rng();
    const Word b=index%3==0?(a&0xffff0000u)|(rng()&0xffffu):rng();
    c.abi.gp[1]=base;
    m.put(sp,rng());m.put(sp+4,index%23==0?sp-4:output);
    m.put(sp+8,index%3==1?a&65535u:a);m.put(sp+12,b);
    m.put(output,rng());
    for(unsigned i=0;i<32;++i)m.put(base+0x1cu+i*4,rng());
    switch(index%29) {
    case 0:m.denied_write=sp-4;break;
    case 1:m.denied_write=output;break;
    case 2:m.drop(output);break;
    case 3:m.drop(base);break;
    case 4:m.put(sp+4,sp+1);break;
    case 5:m.put(sp+4,base+0x1cu+(a&31u)*4u);break;
    }
    return c;
}

template<class Run>
Result execute_case(Memory& memory,const Case& c,bool native,Run run,std::vector<Access>& log) {
    Result r;
    SourcePhysicsContactRecordObserver stores=[&](const auto& event) {
        if(r.stores.size()>16384)throw std::runtime_error("Update exceeded fixture");
        r.stores.push_back(event);
    };
    SourcePhysicsWorldRuntimeServices services,outer;
    services.instruction=[&](Word pc) {
        if(native)throw std::runtime_error("Delivered a translated parent instruction");
        r.cursor=pc;
    };
    if(native && !census_mode) {
        auto& cursor=services.instruction_cursor;
        cursor.position=&r.cursor;
        cursor.service_sites=native_census_detail::service_sites;
        cursor.callback_type=&services.instruction.target_type();
        cursor.executor=std::this_thread::get_id();
        cursor.literal_service_sites=true;
        cursor.observation_only_stores=true;
    }
    leaves_remap::wrap(services,outer);
    const auto saved=_mm_getcsr();
    std::uint16_t x87;
    asm volatile("fnstcw %0":"=m"(x87));
    Bank bank(memory,r.cursor,log,c.policy>=0x10000u?c.policy-0xffffu:0);
    State s{bank,stores,services,SourcePhysicsContactImage::TitleUpdate15};
    s.selected_observation_pcs=!leaves_remap::enabled;
    s.load(c.abi);
    _mm_setcsr(c.mxcsr);
    policy=c.policy;call_log=&r.calls;
    try {r.admitted=run(s,native);}
    catch(const std::exception& e) {r.fault=e.what();}
    call_log=nullptr;
    r.mxcsr=_mm_getcsr();
    r.abi=s.save();
    asm volatile("fnclex\n\tfldcw %0"::"m"(x87));
    _mm_setcsr(saved);
    return r;
}

template<class Run>
void compare_case(unsigned n,const Case& c,Run run,Totals& t) {
    auto left=c.memory.clone(),right=c.memory.clone();
    std::vector<Access> accesses,original;
    const auto a=execute_case(left,c,true,run,accesses);
    const auto b=execute_case(right,c,false,run,original);
    if(accesses!=original) {
        const auto at=std::ranges::mismatch(accesses,original);
        std::fprintf(stderr,"Case %u access %zu of %zu/%zu at %x/%x\n",n,
            std::size_t(at.in1-accesses.begin()),accesses.size(),original.size(),
            at.in1==accesses.end()?0:at.in1->pc,at.in2==original.end()?0:at.in2->pc);
        throw std::runtime_error("World collision access mismatch");
    }
    if((!a.admitted && a.fault.empty()) || a.fault!=b.fault || a.stores!=b.stores ||
       a.calls!=b.calls || !left.same(right) || !same_abi(a.abi,b.abi) ||
       a.mxcsr!=b.mxcsr || (!census_mode && a.cursor!=b.cursor)) {
        std::fprintf(stderr,"Case %u faults '%s'/'%s', cursors %x/%x, stores %zu/%zu, children %zu/%zu, "
            "flags %x/%x, MXCSR %x/%x\n",n,a.fault.c_str(),b.fault.c_str(),a.cursor,b.cursor,
            a.stores.size(),b.stores.size(),a.calls.size(),b.calls.size(),a.abi.eflags,b.abi.eflags,a.mxcsr,b.mxcsr);
        for(unsigned i=0;i<8;++i)if(a.abi.gp[i]!=b.abi.gp[i])
            std::fprintf(stderr,"r%u %x/%x\n",i,a.abi.gp[i],b.abi.gp[i]);
        for(std::size_t i=0;i<std::min(a.stores.size(),b.stores.size());++i)
            if(a.stores[i]!=b.stores[i]) {
                std::fprintf(stderr,"First different store %zu at %x/%x, addresses %x/%x\n",i,
                    a.stores[i].instruction,b.stores[i].instruction,a.stores[i].address,b.stores[i].address);
                break;
            }
        throw std::runtime_error("World collision update mismatch");
    }
    ++t.compared;
    t.stores+=b.stores.size();t.children+=b.calls.size();t.faults+=!b.fault.empty();
}

bool group_case(State& s,bool native) {
    if(native)return owner::groups(s,sites_2e5e20,run_2e5e20);
    run_2e5e20(s);return true;
}

bool sweep_case(State& s,bool native) {
    if(native)return owner::sweep(s,sites_2e68d0,native_sweep_reference_2e68d0,run_2df780);
    run_2e68d0(s);return true;
}

template<class Run>
void refuse(Case c,Run run,Totals& totals) {
    if(census_mode)return;
    check_refusals<State>(c,[&](State& s){s.selected_observation_pcs=true;return run(s,true);});
    totals.refused+=4;
    if(leaves_remap::enabled) {
        std::vector<PhysicsInstructionRemapTu15::Binding> incomplete(std::begin(leaves_remap::sites),std::end(leaves_remap::sites));
        std::erase_if(incomplete,[](auto b){return b.key==0x2e5e42u || b.key==0x2e6932u;});
        leaves_remap::table=incomplete;
        auto bank=c.memory.clone();
        std::vector<Access> log;
        const auto r=execute_case(bank,c,true,run,log);
        leaves_remap::table=leaves_remap::sites;
        if(r.admitted || !r.fault.empty() || r.cursor || !r.stores.empty() || !log.empty() || !bank.same(c.memory))
            throw std::runtime_error("Incomplete remap changed the World");
        ++totals.refused;
    }
}
} // namespace

int main(int argc,char** argv) try {
    if(argc!=3)throw std::runtime_error("Supply count and test mode");
    const auto count=unsigned(std::stoul(argv[1]));
    const std::string mode=argv[2];
    set_mode(leaves_remap::parse(mode),"HALO2_VERIFY_PHYSICS_WORLD_LEAVES");
    std::mt19937 rng(0x2e98d0u);
    Totals totals;
    for(unsigned n=0;n<count;++n)compare_case(n,groups(rng,n),group_case,totals);
    refuse(groups(rng,19),group_case,totals);
    for(unsigned n=0;n<count;++n)compare_case(n,sweep(rng,n),sweep_case,totals);
    refuse(sweep(rng,19),sweep_case,totals);
    if(!totals.faults || totals.compared!=2*count)throw std::runtime_error("Missing fault coverage");
    if(count>=4096 && growth_mask!=0x3fffu)throw std::runtime_error("Incomplete growth site coverage");
    report(2*count,totals,growth_mask,14,mode);
    return 0;
} catch(const std::exception& error) {
    std::fprintf(stderr,"%s\n",error.what());return 1;
}
