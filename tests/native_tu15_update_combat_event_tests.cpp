#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_combat_event.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    const auto bytes = target == 0x223cd0 || target == 0x226130 ? 4u : target == 0x13de70 ? 8u : 0u;
    Child child(s,target,bytes);
    switch (target) {
    case 0x1903a0: s.gp[0]=child.k==9 ? none : other_id;break;
    case 0x223d70: if (child.k==5) child.put(row+0x48,input);break;
    case 0x13de70:
        s.xmm[0]=_mm_set_ss(f(child.k==12 ? 0x7fc12345u : child.k==13 ? 0xbf800000u :
                                 child.k==14 ? 0x40000000u : child.k==20 ? 0x7f800005u : 0x3f400000u));
        if (child.k==6) child.put(row+0x48,input);
        break;
    case 0x223cd0: s.gp[0]=owner_id;break;
    case 0x229340: child.put(s.gp[6],unit_id);break;
    case 0x226130: child.put(child.arg(1)+4,unit_id);break;
    default: throw std::runtime_error("Unexpected event service");
    }
    child.finish();
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (tail) throw std::runtime_error("Unexpected event tail");
    log_call(site);
    action_child(s,target);
}

#include "combat_event.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_22c7f0[]{0x22c823, 0x22c847, 0x22c85f, 0x22c8aa, 0x22c8cd, 0x22c8dc};
    if (pc == 0x22c7f0 && n < std::size(sites_22c7f0)) return sites_22c7f0[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    if (pc==0x2296c0) {
        g[0]=k==9 ? 0xffffu : 1;
        g[6]=k==17 ? none : unit_id; g[7]=k==18 ? none : owner_id;
        const Word at=pool+0x88;
        m.put(0x50ebf8,pool); m.put(sp+4,special_float(fp_rng));
        for (Word i=0;i<8;++i) {
            m.put(at+0x60+4*i, n<16 ? u(i==k || (k==0 && i==4) ? 3.f : 0.125f) :
                k==23 ? 0x7fc01234u : special_float(fp_rng));
        }
        if (k==25) m.drop(pool);
    } else {
        m.put(sp+4,unit_id);m.put(sp+8,1);
        m.put(tag+0x70,row-0x4c);m.put(row+0x3c,other_id);
        m.put(row+0x44,k==15 ? none : k==16 ? 0u : 1u);
        m.put(row+0x48,k==8 ? 0 : pool);
        m.put(0x52d684,globals);m.put(globals,k==10 ? 0 : 1);m.put(globals+4,k==11 ? none : unit_id);
        m.put(0x46a0d0,0x3f800000);
        for (const auto address:{pool,input}) {
            m.put(address, k==7 ? 0xa000u : 0u);
            m.put(address+4,k==12 ? 0x7fc12896u : special_float(fp_rng));
            m.put(address+8,k==12 ? 0x7fc12567u : special_float(fp_rng));
        }
        if(k==15) m.drop(globals);
        if(k==16) m.drop(row);
        if(k==20) m.drop(pool);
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
    run.compare(0x2296c0, owner_2296c0::original::run_2296c0, owner_2296c0::candidate::run_2296c0, fixture, trace_target);
    run.compare(0x22c7f0, owner_22c7f0::original::run_22c7f0, owner_22c7f0::candidate::run_22c7f0, fixture, trace_target);
    return report(6, run.reference) ? 0 : 1;
}
