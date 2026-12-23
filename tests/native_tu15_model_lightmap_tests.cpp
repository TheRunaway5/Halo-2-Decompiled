#include "native_tu15_observed_frame_cases.hpp"
#include "gameplay/objects/native_tu15_factory_model_queries.hpp"
#include "physics/runtime/native_tu15_probe_surface_lookup.hpp"
#include "rendering/models/native_tu15_lightmap_probes.hpp"
#include "rendering/models/native_tu15_lightmap_resources.hpp"
#include "rendering/models/native_tu15_lightmap_owner.hpp"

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

void run_14d410(WorldState& s) { child(s,0x14d410,12,0xa5000000u|(policy&8)); }
void run_14d790(WorldState& s) { child(s,0x14d790,8,0xa5000000u|(policy&16)); }
void run_13fe50(WorldState& s) { child(s,0x13fe50,12,policy&0x10000000u ? ~0u : policy); }
void run_16e770(WorldState& s) {
    const auto pool=s.gp[2],handle=s.gp[0];
    child(s,0x16e770,0,policy&0x20000000u ? ~0u : handle);
    s.gp[2]=pool;
}
void dispatch(WorldState& s,Word target,Word site,bool tail) {
    if (tail) throw std::runtime_error("Unexpected light query tail call");
    log_call(mix(target,site));
    if (target==0x16c620 && (site==0x14db16 || site==0x14dba8)) {
        child(s,target,24,0xa5000000u|(policy&(site==0x14db16 ? 1u : 2u)));
        return;
    }
    if (target==0xc19d0 && site==0x14db7b) {
        child(s,target,8,0xa5000000u|(policy&4));
        return;
    }
    if (target==0x130980 && (site==0xd42eb || site==0xd4321 || site==0x171101)) {
        child(s,target,0,0xa5000000u|((policy>>(site==0x171101 ? 1u : 0u))&1u));
        return;
    }
    if (target==0x1a3b70 && site==0x130f68) {
        // Finish the request in the controlled memory image.
        if (policy&0x40000000u) throw std::runtime_error("Rejected page request");
        const auto done=r(s.memory,s.gp[4]+16,4);
        child(s,target,24,0xadfe0123u);
        const std::array complete{std::byte{1}};
        s.memory.write(done,complete);
        return;
    }
    throw std::runtime_error("Unexpected light query child");
}

#include "observed.inc"
#include "native_tu15_probe_surface_cases.inc"
#include "native_tu15_lightmap_probes_cases.inc"
#include "native_tu15_lightmap_resources_cases.inc"
#include "native_tu15_lightmap_owner_cases.inc"
}

int main(int argc,char** argv) {
    if (argc!=2) return 1;
    const auto count=std::stoul(argv[1]);
    Totals totals;
    std::set<Word> sites;
    exercise_observed(count,totals,true,combat::run_c19d0,combat::update_c19d0,probe_model_pair,0xc19d0,{},&sites);
    exercise_observed(count,totals,true,combat::run_14da70,combat::update_14da70,lightmap_probes,0x14da70,{},&sites);
    exercise_observed(count,totals,true,combat::run_1710f0,combat::update_1710f0,lightmap_query,0x1710f0,{},&sites);
    exercise_observed(count,totals,true,combat::run_d42b0,combat::update_d42b0,lightmap_choose,0xd42b0,{},&sites);
    exercise_observed(count,totals,true,support::run_1f7e00,support::update_1f7e00,probe_context,0x1f7e00,{},&sites);
    exercise_observed(count,totals,true,support::run_1f8040,support::update_1f8040,probe_shape,0x1f8040,{},&sites);
    exercise_observed(count,totals,true,model::run_14da70,model::update_14da70,lightmap_probes,0x14da70,{},&sites);
    exercise_observed(count,totals,true,model::run_1710f0,model::update_1710f0,lightmap_query,0x1710f0,{},&sites);
    exercise_observed(count,totals,true,model::run_d42b0,model::update_d42b0,lightmap_choose,0xd42b0,{},&sites);
    exercise_observed(count,totals,true,lens::run_13a030,lens::update_13a030,lightmap_resource,0x13a030,{},&sites);
    exercise_observed(count,totals,true,shadow::run_130eb0,shadow::update_130eb0,lightmap_owner,0x130eb0,{},&sites);
    std::printf("{\"compared\":%llu,\"sites\":%u,\"faults\":%llu,\"stores\":%llu,\"children\":%llu}\n",
                (unsigned long long)totals.compared,unsigned(sites.size()),(unsigned long long)totals.faults,
                (unsigned long long)totals.stores,(unsigned long long)totals.children);
}
