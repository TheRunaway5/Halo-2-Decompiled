// Driver and exact source bodies supplied by validate_native_world_float_controls_tu15.py.
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/vehicles/physics_vehicle_motion_math_internal.hpp"
#include "physics/runtime/native_tu15_world_float_controls.hpp"

namespace {
using namespace frame_misc_harness;
template<class State> struct Pair {
    unsigned entry;
    void (*original)(State&);
    void (*native)(State&);
};
#include "fp-bodies.inc"

template<class State,std::size_t N>
unsigned exercise(const Pair<State> (&entries)[N],unsigned count,bool selected,Totals& totals) {
    constexpr unsigned stack=0x60080000;
    std::mt19937 rng(0x32b26cu);
    std::set<unsigned> visited;
    const auto init=[=](State& s){
        if constexpr(requires {s.selected_observation_pcs;})s.selected_observation_pcs=selected;
    };
    for(const auto& pair:entries)for(unsigned n=0;n<count;++n) {
        Case c;
        random_abi(rng,c,stack);
        c.full_observation=true;
        c.abi.x87_status|=std::uint16_t(rng()&63u);
        c.abi.gp[3]=n%3?rng():n;
        c.memory.put(stack-96,0);
        c.memory.put(stack,rng());
        c.memory.put(stack+4,n%5?rng():n);
        c.memory.put(stack+8,n%3?rng():0x30300u);
        const auto native=[&](State& s){pair.native(s);return true;};
        const auto check=[&] {
            if(!compare<State>(n,c,native,pair.original,totals,false,{},true,init)) {
                std::fprintf(stderr,"control owner %x selected=%d interruption=%x\n",
                    pair.entry,selected,c.reject_instruction);
                throw std::runtime_error("CRT control comparison failed");
            }
        };
        if(n%31==23)c.memory.denied_write=stack-4u*(1u+rng()%7u);
        check();
        if(n<256) {
            auto bank=c.memory.clone();
            const auto result=execute<State>(bank,c,false,native,pair.original,{},init);
            for(auto pc:result.instructions)if(visited.insert(pc).second) {
                c.reject_instruction=pc;
                check();
                c.reject_instruction=0;
            }
            if(n<12)for(const auto& store:result.stores) {
                c.reject_after_store_pc=store.instruction;
                check();
                c.reject_after_store_pc=0;
            }
        }
        if constexpr(!requires (State& s) {s.selected_observation_pcs;}) {
            c.full_observation=false;
            check();
        }
    }
    return visited.size();
}
}
int main(int argc,char** argv) {
    const auto count=argc==2?unsigned(std::atoi(argv[1])):4096u;
    if(halo2::native_world_float_controls::admitted(halo2::SourcePhysicsContactImage::MapPack11))return 2;
    Totals totals;
    unsigned sites=exercise(world_test::calls,count,false,totals);
    sites+=exercise(world_test::calls,count,true,totals);
    sites+=exercise(math_test::calls,count,false,totals);
    std::printf("{\"compared\":%llu,\"stores\":%llu,\"faults\":%llu,\"sites\":%u}\n",
        (unsigned long long)totals.compared,(unsigned long long)totals.stores,
        (unsigned long long)totals.faults,sites);
}
