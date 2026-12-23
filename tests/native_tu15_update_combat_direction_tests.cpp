#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_combat_direction.hpp"

using namespace update_service_harness;
namespace {
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (tail) throw std::runtime_error("Unexpected tail call");
    log_call(site);
    Child child(s,target,0);
    const Word k = child.k;
    if (target==0x30bd0) {
        const auto base = s.gp[0];
        if (site==0x157c31 && k==22) s.gp[7] = unit+0x20;
        for (Word i=0; i<12; i+=4) log_call(r(s.memory,base+i));
        const bool first = site==0x157996, last = site==0x157c31;
        const bool horizontal = first || (k%4==1);
        const Word direction = k%4==2 ? u(-1.f) : u(1.f);
        child.put(base, k==23 ? u(2.f) : horizontal ? direction : 0u);
        child.put(base+4, horizontal ? 0u : direction);
        child.put(base+8, (first && k==8) || (!first && k==9) ? u(1.f) :
                    last && k==21 ? 0x7f800021 : 0);
    } else if (target==0x32ccd8) {
        s.fp.st(0) = ext(f(k==20 ? 0x7f800123u : u(1.5707964f)));
    } else throw std::runtime_error("Unexpected direction call");
    child.finish();
}

#include "combat_direction.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_157920[]{0x15799b, 0x1579eb, 0x157aba, 0x157c36};
    if (pc == 0x157920 && n < std::size(sites_157920)) return sites_157920[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    c.abi.x87_depth = n>=32 && k>=1 && k<=3 ? 5+k : c.abi.x87_depth%6;
    g[0]=other;
    g[1]=k==19 ? unit+0x34 : input;
    g[2]=k%4;
    g[6]=unit;
    m.put(0x51df54,globals);
    m.put(globals+2,k==9 ? 0x8000 : 30,2);
    m.put(globals+4,u(1.f/30.f));
    m.put(0x4f9b54,rows);
    m.put(rows+0x24+0x94*g[2],k==16 ? special_float(fp_rng) : u(.5f));
    m.put(rows+0x28+0x94*g[2],k==17 ? special_float(fp_rng) : u(.25f));
    m.put(unit+0x80,k==5 ? 60 : 4,2);
    m.put(unit+0x9c,k==11 ? u(5.f) : u(1.f));
    m.put(unit+0x88,rng());
    m.put(sp+4,k==7 ? special_float(fp_rng) : k==11 ? u(1.f) : k==5 ? u(1.f) : u(2.f));
    m.put(g[1],k==13 ? special_float(fp_rng) : k==5 ? u(1.5f) : k==6 ? u(5.f) : u(.75f));
    for (Word i=4; i<24; i+=4)
        m.put(g[1]+i,k>=14 ? special_float(fp_rng) : u(.01f*float(i)));
    for (Word i=0; i<12; i+=4) m.put(other+i,special_float(fp_rng));
    m.put(0x46a0d0,u(1.f));
    m.put(0x46a0dc,u(-1.f));
    m.put(0x46a0ec,k==12 ? u(.0f) : k==23 ? u(10.f) : u(.0001f));
    m.put(0x46a160,u(1.f/65535.f));
    m.put(0x44923c,u(6.2831855f));
    m.put(0x4f3cd8,pool);
    m.put(pool+4,rng());
    m.put(0x474d10,tag);
    for (Word i=0; i<12; i+=4) m.put(tag+i,k==18 ? special_float(fp_rng) : u(i==8));
    if (k==24) m.drop(pool);
    if (k==25) m.drop(other);
    if (k==26) m.drop(unit);
    if (k==27) m.drop(tag);
    if (k==28) m.drop(globals);
    if (k == 29) m.drop(tag_table);
    if (k == 30) m.drop(rows);
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x157920, owner_157920::original::run_157920, owner_157920::candidate::run_157920, fixture, trace_target);
    return report(4, run.reference) ? 0 : 1;
}
