#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_point_response.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &, Word) { throw std::runtime_error("Unexpected local entry"); }
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (tail || target != 0x1d92c0 || site != 0x1d9428) throw std::runtime_error("Unexpected point service");
    log_call(site);
    Child child(s,target,0);
    child.finish();
}
void required_owner(SourcePhysicsContactMemory &m, const SourcePhysicsContactRuntimeCall &call,
                    SourcePhysicsContactRuntimeAbi &abi, const SourcePhysicsContactRecordObserver &observe) {
    if (call.instruction != 0x1d94ce || call.tail) throw std::runtime_error("Unexpected point call");
    auto &sp = abi.gp[4];
    auto hash = mix(call.target, abi.gp[1]);
    for (Word i=4; i<=8; i+=4) {
        const auto vector = r(m,sp+i);
        for (Word lane=0; lane<16; lane+=4) hash=mix(hash,r(m,vector+lane));
    }
    log_call(hash);
    w(m, observe, r(m,sp), scratch, 4, call.target);
    if (policy%32 == 21) throw std::runtime_error("Point child interrupted");
    sp+=12;
}

#include "point_response.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_1d9410[]{0x1d942d, 0x1d94d1};
    if (pc == 0x1d9410 && n < std::size(sites_1d9410)) return sites_1d9410[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    // The native isotropic child publishes its own instruction sites.
    // Only its PC range is outside this caller's census.
    c.census_child_range={0x323c80,0x323d0b};
    const auto frame=((sp-4)&~15u)-48;
    g[0]=k==13 ? frame+16 : input;
    g[1]=unit;
    g[2]=k==14 ? frame+32 : k==15 ? input : other;
    g[7]=k==9 ? none : 3;
    m.put(unit+4,(rng()&~2u) | (k==0 || k==7 || k==31 ? 2u : 0u));
    m.put(unit+0x70,rows);
    m.put(rows+g[7]*96+0x40,owner);
    const auto body=k==16 ? pool+1 : pool;
    m.put(owner+0x3c,body);
    m.put(body,tag_table);
    m.put(body+0x10,special_float(fp_rng));
    m.put(body+0x2c,k==2 ? u(4.f) : k==3 ? u(-0.f) : k==4 ? 0x7fc12345 :
                       k==5 ? 0x7f800001 : special_float(fp_rng));
    for (Word i=0; i<12; i+=4) {
        m.put(input+i,special_float(fp_rng));
        m.put(other+i,special_float(fp_rng));
    }
    for (Word i=0x40; i<0x80; i+=4) m.put(body+i,special_float(fp_rng));
    m.put(0x46a0d0,u(1.f));
    m.put(tag_table+0x60,k==1 || k==19 ? 0x1d92c0 : k==21 ? 0x392210 :
        k%3==0 || k==16 || k==17 || k==18 ? native_tu15_isotropic_motion_impulse::point_entry : 0x392220);
    if (k==17) m.denied_write=body+0x40;
    if (k==18) m.denied_write=body+0x50;
    if (k==22) m.drop(unit);
    if (k==23) m.drop(input);
    if (k==24) m.drop(other);
    if (k==25) m.drop(owner);
    if (k==26) m.drop(pool);
    if (k==27) m.drop(0x46a0d0);
    if (k==28) m.denied_write=frame+24;
    if (k == 29) m.drop(tag_table);
    if (k == 30) m.drop(rows);
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x1d9410, owner_1d9410::original::run_1d9410, owner_1d9410::candidate::run_1d9410, fixture, trace_target, required_owner);
    return report(2, run.reference) ? 0 : 1;
}
