#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_combat_feedback.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    const Word bytes = target==0x22c7f0 ? 8 :
        target==0x1578a0 || target==0x2296c0 || target==0x157920 || target==0x157d70 ||
        target==0x18cdd0 || target==0xbcdf0 ? 4 : 0;
    Child child(s,target,bytes);
    const Word k=child.k;
    switch (target) {
    case 0x17f8a0: s.xmm[0]=_mm_set_ss(.25f); break;
    case 0x172200: s.gp[0]=k==25 ? 0 : other; break;
    case 0xbcdf0:
        s.gp[0]=(k==26 && child.arg(1)==3) || (k==27 && child.arg(1)==none) ? 0 : unit;
        break;
    case 0xcd440:
    case 0xbbe00:
        for (Word n=0; n<12; n+=4)
            child.put(s.gp[6]+n,r(s.memory,(target==0xcd440 ? row : owner)+n));
        break;
    case 0x30bd0:
        for (Word n=0; n<12; n+=4) log_call(r(s.memory,s.gp[0]+n));
        s.xmm[0]=_mm_set_ss(f(k==23 ? 0x7fc12345u : k==22 ? 0 : u(1.f)));
        break;
    case 0x157d70:
        if (k==21) child.put(input+4,none);
        break;
    case 0x1578a0:
    case 0x2296c0:
    case 0x157920:
    case 0x22c7f0:
    case 0x18cdd0: break;
    default: throw std::runtime_error("Unexpected feedback service");
    }
    child.finish();
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (tail) throw std::runtime_error("Unexpected tail call");
    log_call(site);
    action_child(s,target);
}

#include "combat_feedback.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_156840[]{0x156a20, 0x156a33, 0x156a4b, 0x156a54, 0x156a75, 0x156a85, 0x156ae1, 0x156b59, 0x156b6a, 0x156b79, 0x156b8e, 0x156ba1, 0x156ca6};
    if (pc == 0x156840 && n < std::size(sites_156840)) return sites_156840[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    const Word local = k%4;
    m.put(sp+4,k==14 ? none : local);
    m.put(sp+8,unit_id);
    m.put(sp+12,input);
    m.put(sp+16,other);
    m.put(sp+20,special_float(fp_rng));
    m.put(sp+24,rng());
    m.put(sp+28,k==16 ? 0 : 1);
    m.put(0x51df5c,output);
    m.put(output,0);
    m.put(0x4f54f0,globals);
    m.put(globals+12+4*local,k==15 ? none : unit_id);
    m.put(0x4f54f4,pool);
    m.put(pool+0x44,map);
    m.put(map+0x21c+0x2c,k==17 ? none : unit_id);
    m.put(input+4,owner_id);
    m.put(unit+0xf0,k%2 ? u(.5f) : 0);
    m.put(unit+0x1fc,k%3 ? 2 : 0xffff,2);
    m.put(tag+0x6c,k==18 ? 0 : k==19 ? 1 : 2);
    m.put(tag+0x70,other_tag);
    m.put(tag+0xac,k==20 ? none : other_id);
    m.put(tag+0x14,k==24 ? 256 : 0);
    m.put(other_tag,k%2);
    m.put(other_tag+0x4c,1-k%2);
    for (Word i=4; i<=32; i+=4)
        m.put(other_tag+0x4c+i,k==13 ? special_float(fp_rng) : u(1.f));
    m.put(0x46a12c,u(.01f));
    m.put(0x46a0cc,u(.5f));
    m.put(0x46a0d0,u(1.f));
    m.put(0x46a16c,u(.5f));
    m.put(0x456910,u(.1f));
    m.put(0x456914,u(.2f));
    m.put(0x456918,u(.3f));
    m.put(0x46a54c,u(.7f));
    m.put(0x46a550,u(-.7f));
    m.put(0x41c4cc,u(2.4f));
    for (Word i=0; i<24; i+=4)
        m.put(other+0x20+i,n>=32 && k%2 ? special_float(fp_rng) : u(i==0 || i==20));
    for (Word i=0; i<12; i+=4) {
        m.put(row+i,n>=32 && k%4==0 ? special_float(fp_rng) : 0);
        m.put(owner+i,n>=32 && k%4==2 ? special_float(fp_rng) : u(float(int(k%7)-3+int(i/4))));
    }
    if (k==28) m.drop(map);
    if (k == 29) m.drop(tag_table);
    if (k == 30) m.drop(rows);
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x156840, owner_156840::original::run_156840, owner_156840::candidate::run_156840, fixture, trace_target);
    return report(13, run.reference) ? 0 : 1;
}
