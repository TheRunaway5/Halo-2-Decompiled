#include "native_tu15_observed_frame_cases.hpp"
#include "rendering/native_tu15_render_records.hpp"
#include "rendering/world/native_tu15_decorator_producer.hpp"

namespace {
using namespace frame_misc_harness;
using Word=std::uint32_t;
constexpr Word stack=0x60080800u, directory=0x61000000u, root=0x62000000u;
constexpr Word row=0x63000000u, output=0x64000000u;

#include "native_tu15_decorator_producer_cases.inc"
#include "observed.inc"

Word render_record(Case& c,std::mt19937& rng,Word n) {
    const Word sp=stack+(n&15u);
    random_abi(rng,c,sp);
    c.full_observation=true;
    auto& m=c.memory;
    // Signed admission includes -1 and INT_MIN. The third store can even
    // overwrite the just-published count or the return word.
    const Word indices[]{0,1023,1024,1025,~0u,0x80000000u,0x7fffffffu,Word(rng())};
    const Word destinations[]{row+0xffe,sp,sp-12,0x4c2aa0,0x4c2aa8,0x4c2a94,
                              0xfffffff8u,0xfffffffeu,row+Word(rng()%4096)};
    const Word index=indices[n%std::size(indices)];
    const Word dest=destinations[(n/8)%std::size(destinations)];
    m.put(sp,rng());
    m.put(dest,0xbaadf00du);
    m.put(dest+12,0x80,1);
    m.put(0x4c2aa0,index);
    m.put(0x4c2aa8,dest-index*0x70u);
    m.put(0x4c2ab1,n%3 ? 0xff : 0,1);
    const Word misses[]{0x4c2aa0,sp,dest,dest+12};
    return misses[(n/11)%std::size(misses)];
}

Word particle_record(Case& c,std::mt19937& rng,Word n) {
    const Word sp=stack+(n&15u);
    random_abi(rng,c,sp);
    c.full_observation=true;
    const Word inputs[]{directory+0xfff,sp,0xfffffffcu,0,root,Word(rng())};
    const Word outputs[]{root+0xffe,sp,root,0xfffffffeu,0,Word(rng())};
    const Word first=inputs[n%std::size(inputs)];
    const Word second=outputs[(n/6)%std::size(outputs)];
    c.abi.gp[1]=first-8;
    c.memory.put(sp,Word(rng()));
    c.memory.put(second,Word(rng()));
    c.memory.put(first,second-0x90u);
    const Word misses[]{first,second,sp};
    return misses[(n/11)%std::size(misses)];
}
}

int main(int argc,char** argv) {
    if (argc!=2) return 1;
    const auto count=std::stoul(argv[1]);
    Totals totals;
    std::set<Word> sites;
    exercise_observed(count,totals,true,shadow::run_1e2b0,shadow::update_1e2b0,render_record,0x1e2b0,{},&sites);
    exercise_observed(count,totals,true,shadow::run_41630,shadow::update_41630,decorator_producer,0x41630,{},&sites);
    exercise_observed(count,totals,true,particle::run_22ace0,particle::update_22ace0,particle_record,0x22ace0,{},&sites);
    std::printf("{\"compared\":%llu,\"sites\":%u,\"faults\":%llu,\"stores\":%llu,\"children\":%llu}\n",
                (unsigned long long)totals.compared,unsigned(sites.size()),(unsigned long long)totals.faults,
                (unsigned long long)totals.stores,(unsigned long long)totals.children);
}
