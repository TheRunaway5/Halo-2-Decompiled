#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_combat_priority.hpp"

using namespace update_service_harness;
namespace {
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (target!=0xbbe00 || tail) throw std::runtime_error("Unexpected centroid call");
    log_call(site);
    Child child(s,target,0);
    const auto base = s.gp[0] == unit_id ? unit : s.gp[0] == owner_id ? owner : other;
    for (Word i=0; i<12; i+=4) child.put(s.gp[6]+i,r(s.memory, base+0x40+i));
    child.finish();
}

#include "combat_priority.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_153e10[]{0x153e51, 0x153e5d, 0x153e69};
    if (pc == 0x153e10 && n < std::size(sites_153e10)) return sites_153e10[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    if (pc==0x153e10) {
        g[3]=input; g[7]=k==20 ? input : output;
        m.put(0x4f54f4,pool); m.put(pool+0x44,globals); m.put(globals+0x21c+0x2c,unit_id);
        m.put(input,k==3 ? 0x8000u : k==6 ? 0xfffeu : 7); m.put(input+4,owner_id);
        m.put(output,k==5 ? 6 : k==4 ? 8 : k==6 ? 0xffff : 7); m.put(output+4,other_id);
        for (Word i=0; i<12; i+=4) {
            m.put(unit+0x40+i,k==16 ? 0x7f800003u : 0);
            m.put(other+0x40+i,k==17 ? 0x7fc00100u : u(2.f));
            m.put(owner+0x40+i,k==18 ? special_float(fp_rng) : u(float(k%4)));
        }
        if (k==21) m.drop(output);
    } else {
        g[0]=unit; g[1]=k==18 ? unit+0x14 : input;
        m.put(0x51df54,globals); m.put(globals+2,k==11?0x8000:30,2);
        m.put(globals+4,u(1.f/30.f));
        for (Word i=0; i<32; i+=4) m.put(input+i,rng());
        m.put(unit+0x88,rng()); m.put(sp+4,k==7 ? special_float(fp_rng) : u(float(k%5)));
        if (pc==0x1578a0) {
            m.put(g[1],k==20 ? 0xffff : 2,2);
            m.put(g[1]+2,3,2);
            m.put(0x475250,k==8 ? 0 : 1,2);
            m.put(0x47524a,1,2);
            m.put(unit+0x1a,k==6 ? 4 : 3,2);
            m.put(unit+0x7e,48,2);
            m.put(g[1]+4,k==6 ? u(.2f) : special_float(fp_rng));
        } else {
            m.put(g[1],k%3==2 ? u(4.f) : special_float(fp_rng));
            m.put(unit+0x82,60,2);
            m.put(unit+0x98,k==21 ? special_float(fp_rng) : u(2.f));
        }
        if (k==24) m.drop(input);
        if (k==25) m.drop(globals);
    }
    if (k == 29) m.drop(tag_table);
    if (k == 30) m.drop(rows);
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x1578a0, owner_1578a0::original::run_1578a0, owner_1578a0::candidate::run_1578a0, fixture, trace_target);
    run.compare(0x157d70, owner_157d70::original::run_157d70, owner_157d70::candidate::run_157d70, fixture, trace_target);
    run.compare(0x153e10, owner_153e10::original::run_153e10, owner_153e10::candidate::run_153e10, fixture, trace_target);
    return report(3, run.reference) ? 0 : 1;
}
