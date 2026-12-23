#include "native_tu15_frame_misc_harness.hpp"
#include "physics/runtime/native_tu15_frame_cache_clock.hpp"
#include "halo2/source_geometry_schedule_tu15.hpp"
#include "rendering/native_tu15_display_resources.hpp"
#include <tuple>

namespace {
using namespace frame_misc_harness;
using Word=std::uint32_t;
constexpr Word stack=0x24000e00, header=0x24001040, manager=0x24002000, table=0x24003000,
               rows=0x24004000, scratch=0x24005000;
Word selected(Word value,SourcePhysicsContactImage) {return value;} // authenticated identity map

// Simulate observable child results including register changes, a moved
// stack and a changed queue. The original and installed bodies use the
// same child. Replaying a child would change both the log and its stores.
void child(WorldState& s,Word pc,Word value) {
    const auto site=s.pop();
    log_call(mix(entry_hash(s,pc),site));
    s.gp[0]=value;s.gp[1]=site^pc;
    s.flags.logic(value,4);
    w(s.memory,s.observe,pc,scratch,4,site);
    if(policy&0x200u)s.gp[4]+=4u;
}
void run_12ef10(WorldState& s){child(s,0x12ef10,0x33);}
void run_12ef60(WorldState& s){child(s,0x12ef60,0x44);}
void run_12f0c0(WorldState& s){child(s,0x12f0c0,0x55);}
void run_12edf0(WorldState& s){child(s,0x12edf0,0x66);}
void run_33b590(WorldState& s) {
    const auto now=policy&0x20u?0xfffffff0u:policy&0x40u?100u:99u;
    child(s,0x33b590,now+((policy&0x80u)?Word(call_log->size()):0u));
}
void run_130980(WorldState& s) {
    SourceGeometryScheduleTu15::request(s.memory,s.gp[1],s.gp[0]);
    child(s,0x130980,0xc001u);
}
void run_16e6a0(WorldState& s) {
    const bool full=(policy&0xfu)==10u;
    child(s,0x16e6a0,full?~0u:0x81230002u);
    if(policy&0x100u){s.gp[2]=table+0x100;s.gp[6]=header+0x100;}
}
#include "display_reference.inc"

struct Bank final:Memory {
    using Access=std::tuple<bool,Word,std::size_t>;
    mutable std::vector<Access> log;
    mutable unsigned borrowed{};
    bool views;
    unsigned fail;
    Bank(const Case& c,bool direct,unsigned interruption):Memory(c.memory.clone()),views(direct),fail(interruption){}
    void note(bool store,Word address,std::size_t width) const {
        log.emplace_back(store,address,width);
        if(log.size()==fail)throw std::runtime_error("Interrupted resource access");
    }
    void read(Word at,std::span<std::byte> out)const override {
        note(false,at,out.size());Memory::read(at,out);
    }
    void write(Word at,std::span<const std::byte> data) override {
        note(true,at,data.size());Memory::write(at,data);
    }
    std::optional<std::span<const std::byte>> try_read_view(Word at,std::size_t size) const noexcept override {
        if(!views || size>4096-(at&4095u))return {};
        const auto it=pages.find(at>>12);
        if(it==pages.end())return {};
        ++borrowed;
        return std::span(*it->second).subspan(at&4095u,size);
    }
};

Case fixture(Word n,std::mt19937& rng) {
    Case c;
    random_abi(rng,c,stack);c.policy=n;
    const auto kind=n%16;
    auto& m=c.memory;
    c.abi.gp[6]=kind?header:0u;
    for(Word at=stack-32;at<stack+48;at+=4)m.put(at,rng());
    m.put(header+8,kind==1?0u:kind==2?~0u:1u);m.put(header+12,kind==3?~0u:0u);
    m.put(header+0x1e,kind==4 || kind==5,1);m.put(header+0x1f,kind==8?4:0,1);
    m.put(header+0x20,kind==4?~0u:0x81000002u);
    m.put(0x4f2d6c,manager);m.put(manager+0x64,table);m.put(manager+0x38,rng());
    m.put(0x4f2d60,table);m.put(table+0x44,rows);m.put(table+0x144,rows+0x100);
    m.put(0x4f2d70,kind==6 || kind==7?1:0);m.put(0x4f2968,kind==6,1);
    m.put(0x4f2d50,n&16?100u:98u);m.put(0x4f2d54,rng());m.put(0x56e1f8,n&16?100u:98u);
    m.put(rows+0x44,rng());m.put(scratch,0u);
    return c;
}

unsigned comparisons{},interruptions{},handoffs{},borrowed{};
using Task=void(*)(WorldState&);
unsigned compare(const Case& c,Task original,Task installed,bool direct=false,unsigned stop=0) {
    Bank baseline(c,false,stop),candidate(c,direct,stop);
    auto run=[&](Bank& memory,bool native) {
        SourceGeometryScheduleTu15 schedule(memory);
        const auto result=execute(memory,c,native,[&](WorldState& s){installed(s);return true;},original);
        const auto requests=schedule.publish([](Word){return true;});
        const bool prediction=installed==run_1307c0 && c.abi.gp[6];
        if(requests.size()!=(prediction?1u:0u) ||
           (prediction && (requests[0].header!=c.abi.gp[6] || requests[0].request_flags)))
            throw std::runtime_error("Prediction lost or duplicated an action");
        return result;
    };
    const auto a=run(baseline,false),b=run(candidate,true);
    if(a.fault!=b.fault || a.cursor!=b.cursor || a.calls!=b.calls || a.stores!=b.stores ||
       a.instructions!=b.instructions || !same_abi(a.abi,b.abi) || a.mxcsr!=b.mxcsr ||
       !baseline.same(candidate) || (!direct && baseline.log!=candidate.log) ||
       (stop && a.fault.empty()) || (!stop && !a.fault.empty())) {
        std::fprintf(stderr,"resource=%x policy=%u views=%u interrupted=%u pc=%x/%x calls=%zu/%zu "
                     "writes=%zu/%zu error='%s'/'%s'\n",installed==run_1307c0?0x1307c0u:0x12f110u,c.policy,direct,stop,
                     a.cursor,b.cursor,a.calls.size(),b.calls.size(),a.stores.size(),b.stores.size(),
                     a.fault.c_str(),b.fault.c_str());
        throw std::runtime_error("Display resource mismatch");
    }
    ++comparisons;borrowed+=candidate.borrowed;
    interruptions+=bool(stop);handoffs+=c.activate_trace_at_store && !a.instructions.empty();
    return unsigned(baseline.log.size());
}
}

void check_replay_cache_clock() {
    halo2::native_frame_cache_clock::Samples first, second;
    unsigned live_calls = 0;
    const auto live = [&] { ++live_calls; return 0xfffffff0u; };
    const auto check = [](bool ok) {
        if (!ok) throw std::runtime_error("Cache clock leaked across a root or a World");
    };
    check(first.sample(live) == 0xfffffff0u);
    unsigned due = 0;
    for (unsigned step = 0; step < 61; ++step) {
        first.at_step([&] {
            const Word now = first.sample(live);
            check(now == 1 + (1000 * step) / 30);
            if (step == 3) {
                first.at_step([&] { check(first.sample(live) == now); });
                check(first.sample(live) == now);
                check(second.sample(live) == 0xfffffff0u);
                second.at_step([&] { check(second.sample(live) == 1 && first.sample(live) == now); });
            }
            // 12F124 uses unsigned JA. Equality leaves the deadline alone.
            if (now > due) due = first.sample(live) + 200;
            if (step == 6) check(now == due && due == 201);
        });
    }
    check(due == 2067 && live_calls == 2);
    try {
        first.at_step([&] {
            check(first.sample(live) == 2034);
            throw 17;
        });
        check(false);
    } catch (int tag) {
        check(tag == 17);
    }
    check(first.sample(live) == 0xfffffff0u && live_calls == 3);
}

int main() {
    check_replay_cache_clock();
    std::mt19937 rng(0x1307c0u);
    for(auto [original,installed]:{std::pair<Task,Task>{native_frame_misc_reference_1307c0,run_1307c0},
                                  std::pair<Task,Task>{native_frame_misc_reference_12f110,run_12f110}}) {
        for(Word n=0;n<1024;++n) {
            auto c=fixture(n,rng);
            const auto count=compare(c,original,installed,true);
            if(n<16 || n==0x13a || n==0x139) {
                for(unsigned stop=1;stop<=count;++stop)compare(c,original,installed,false,stop);
                c.full_observation=true;compare(c,original,installed);
            }
            if(n<32)for(auto pc:{0x12ef10,0x12ef60,0x12f0c0,0x33b590,0x12edf0,0x16e6a0,0x130980}) {
                c.activate_trace_at_store=pc;
                compare(c,original,installed);
            }
        }
    }
    if(!borrowed || !handoffs || !interruptions)throw std::runtime_error("Missing resource route");
    std::printf("%u comparisons, %u interruptions, %u handoffs, %u native views\n",
                comparisons,interruptions,handoffs,borrowed);
}
