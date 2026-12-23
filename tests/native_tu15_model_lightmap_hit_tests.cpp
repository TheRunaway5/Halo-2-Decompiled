#include "native_tu15_observed_frame_cases.hpp"
#include "rendering/models/native_tu15_lightmap_hit.hpp"

namespace {
using namespace frame_misc_harness;
using Word = std::uint32_t;
constexpr Word stack=0x60080800u, directory=0x61000000u, root=0x62000000u;
constexpr Word row=0x63000000u, output=0x64000000u;

// Compare full child entry states, return addresses and the live stack.
// Values returned by these controlled children exercise both continuations.
void child(WorldState& s, Word entry, Word cleanup, Word result) {
    const Word ret=r(s.memory,s.gp[4],4);
    log_call(mix(entry_hash(s,entry),ret));
    if (policy==~0u) throw std::runtime_error("Lightmap child rejected");
    s.pop();
    s.gp[4]+=cleanup;
    s.gp[0]=result;
    s.gp[1]^=ret;
    s.gp[2]^=entry;
    s.xmm[2]=_mm_set_ss(2.f);
}

#include "native_tu15_lightmap_bsp_hit_cases.inc"
#include "native_tu15_lightmap_object_hit_cases.inc"
#include "native_tu15_lightmap_hit_color_cases.inc"

// Route by the actual return address. Shared children such as 1349E0
// are reached with distinct arguments in all three blocks of D4350.
void route_child(WorldState& s,Word entry) {
    const Word ret=r(s.memory,s.gp[4],4);
    if (ret<0xd46e9) return bsp_hit_child(s,entry,ret);
    if (ret>=0xd49bd && ret<0xd4e6e) return hit_color_child(s,entry,ret);
    object_hit_child(s,entry,ret);
}

void run_d42b0(WorldState& s) { route_child(s,0xd42b0); }
void run_1404d0(WorldState& s) { route_child(s,0x1404d0); }
void run_140510(WorldState& s) { route_child(s,0x140510); }
void run_d5130(WorldState& s) { route_child(s,0xd5130); }
void run_d54d0(WorldState& s) { route_child(s,0xd54d0); }
void run_d5ae0(WorldState& s) { route_child(s,0xd5ae0); }
void run_d5b70(WorldState& s) { route_child(s,0xd5b70); }
void run_d5300(WorldState& s) { route_child(s,0xd5300); }
void run_d5610(WorldState& s) { route_child(s,0xd5610); }
void run_d5700(WorldState& s) { route_child(s,0xd5700); }
void run_1349e0(WorldState& s) { route_child(s,0x1349e0); }
void run_24470(WorldState& s) { route_child(s,0x24470); }
void run_241a0(WorldState& s) { route_child(s,0x241a0); }
void run_d58e0(WorldState& s) { route_child(s,0xd58e0); }
void run_24570(WorldState& s) { route_child(s,0x24570); }

void dispatch(WorldState& s,Word target,Word site,bool tail) {
    const bool known=(target==0x30bd0 && site==0xd4bef) ||
        (target==0x1349e0 && (site==0xd46a5 || site==0xd46b9 || site==0xd4ae1 ||
                             site==0xd4c8d || site==0xd4d0d || site==0xd4e21 || site==0xd4f48)) ||
        (target==0x24570 && (site==0xd4af7 || site==0xd4b52));
    if (!known || tail)
        throw std::runtime_error("Unexpected surface lighting child");
    log_call(mix(target,site));
    route_child(s,target);
}

#include "observed.inc"
}

int main(int argc,char** argv) {
    if (argc!=2) return 1;
    const auto count=std::stoul(argv[1]);
    Totals totals;
    std::set<Word> sites;
    exercise_observed(count,totals,true,model::run_d4350,model::update_d4350,bsp_hit,0xd4350,{},&sites);
    exercise_observed(count,totals,true,model::run_d4350,model::update_d4350,object_hit,0xd4350,{},&sites);
    exercise_observed(count,totals,true,model::run_d4350,model::update_d4350,hit_color,0xd4350,{},&sites);
    exercise_observed(count,totals,true,combat::run_d4350,combat::update_d4350,bsp_hit,0xd4350,{},&sites);
    exercise_observed(count,totals,true,combat::run_d4350,combat::update_d4350,object_hit,0xd4350,{},&sites);
    exercise_observed(count,totals,true,combat::run_d4350,combat::update_d4350,hit_color,0xd4350,{},&sites);
    std::printf("{\"compared\":%llu,\"sites\":%u,\"faults\":%llu,\"stores\":%llu,\"children\":%llu}\n",
                (unsigned long long)totals.compared,unsigned(sites.size()),(unsigned long long)totals.faults,
                (unsigned long long)totals.stores,(unsigned long long)totals.children);
}
