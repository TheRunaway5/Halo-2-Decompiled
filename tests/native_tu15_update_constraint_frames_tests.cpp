#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_constraint_frames.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &, Word) { throw std::runtime_error("Unexpected local entry"); }
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (tail) throw std::runtime_error("Unexpected tail call");
    log_call(site);
    Child child(s, target, target==0x3161e0 ? 0 : target==0x145560 ? 4 : 8);
    if (target==0x1e0690) {
        for (Word i=0; i<52; i+=4) child.put(s.gp[6]+i, i^child.arg(1));
        if (child.k==18) child.put(s.gp[5]+32, input+4);
    } else if (target==0x145560) {
        for (Word i=0; i<52; i+=4)
            child.put(child.arg(1)+i, r(s.memory,s.gp[2]+i));
    } else if (target==0x3161e0) s.gp[0]=other;
    else if (target==0x2e44d0) {
        child.put(s.gp[1], r(s.memory,child.arg(2)));
        if (child.k==17) child.put(0x52be48, row);
    }
    child.finish();
}

#include "constraint_frames.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_1e01a0[]{0x1e02ae, 0x1e02c0, 0x1e050c, 0x1e051e, 0x1e066e, 0x1e0679};
    if (pc == 0x1e01a0 && n < std::size(sites_1e01a0)) return sites_1e01a0[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    g[0]=k==12 ? input+16 : k==14 ? sp-128 : output;
    m.put(sp+4,unit); m.put(sp+8,other); m.put(sp+12,globals);
    m.put(sp+16,k==13 ? input+64 : k==15 ? output : owner);
    m.put(sp+20,k==16 ? input+4 : globals+0x110);
    m.put(sp+24,globals+0x114);
    m.put(sp+28,input);
    m.put(unit+0x70,rows); m.put(other+0x48,pool); m.put(pool+0x3c,map);
    m.put(0x52be48,other); m.put(owner,0); m.put(output,0);
    m.put(input+4,k==8 ? 0xffff : 2,2);
    m.put(input+6,k==4 || k==5 || k==17 ? 0xffff : 3,2);
    for (Word i=8; i<=112; i+=4) m.put(input+i,special_float(fp_rng));
    m.put(globals+6,0,1); m.put(globals+7,k==9 ? 0xff : 1,1);
    m.put(globals+0x104,0,1);
    for (Word i=0; i<2; ++i) {
        const Word base=rows+96*i;
        m.put(base+0x40,tag+256*i);
        m.put(tag+256*i+0x3c,tag_table);
        m.put(base+0x48,row+8*i);
        m.put(base+0x4c,k==10 ? 0 : k==11 ? none : 2);
        m.put(row+8*i,i,1);
        m.put(row+8*i+1,2+i,1);
        m.put(map+i*144,k<6 || (k%4 & (1u<<i)) ? i+7 : i+2,2);
        m.put(map+(i+2)*144,k==20 ? 8 : i+2,2);
    }
    if (k==23) m.drop(unit);
    if (k==24) m.drop(output);
    if (k==25) m.drop(owner);
    if (k==26) m.drop(row);
    if (k==27) m.drop(map);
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
    run.compare(0x1e01a0, owner_1e01a0::original::run_1e01a0, owner_1e01a0::candidate::run_1e01a0, fixture, trace_target);
    return report(6, run.reference) ? 0 : 1;
}
