#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_combat_contact.hpp"

using namespace update_service_harness;
namespace {
constexpr Word left=0x392210, right=0x392220, pair=0x392230;
void action_child(WorldState &s, Word target) {
    if (target != 0x2f6eb0) throw std::runtime_error("Unexpected shape wrapper service");
    Child child(s,target,16);
    if (child.k==5) child.put(child.sp+32, 0x77ab1382);
    s.gp[0]=child.arg(1);
    s.gp[4]+=4;
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (tail) throw std::runtime_error("Unexpected shape tail call");
    log_call(site);
    Child child(s,target,target==0x2e44d0 ? 8 : target==pair ? 16 : 0);
    const auto k=child.k;
    if(target==0x2e44d0) {
        if(k==2) child.put(unit+4,0x12770409);
        if(k==3) child.put(other+12,owner+4);
    } else if(target==left) {
        s.gp[0]=k==7 ? 0xffffffffu : 1u;
        if(k==8) child.put(s.gp[5]+12,input);
    } else if(target==right) {
        s.gp[0]=k==9 ? 2u : 3u;
        if(k==10) child.put(s.gp[5]+20,0x34234565u);
    } else if(target==pair) {
        s.gp[0]=child.arg(1);
        s.gp[4]+=4;
        return;
    } else throw std::runtime_error("Unknown shape service");
    child.finish();
}

#include "combat_contact.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_2f6eb0[]{0x2f6ee8, 0x2f6f07, 0x2f6f13, 0x2f6f2f};
    if (pc == 0x2f6eb0 && n < std::size(sites_2f6eb0)) return sites_2f6eb0[n];
    constexpr Word sites_2f7130[]{0x2f717f};
    if (pc == 0x2f7130 && n < std::size(sites_2f7130)) return sites_2f7130[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    c.abi.fs_base = k==4 ? sp+4 : globals;
    m.put(globals, rng());
    m.put(sp+4,unit);m.put(sp+8,rows);m.put(sp+12,table);m.put(sp+16,output);
    m.put(unit,other);m.put(unit+4,rng());m.put(unit+8,k==6 ? sp-128 : pool);
    for (Word i=0;i<32;i+=4)m.put(pool+i,special_float(fp_rng));
    m.put(other+12,owner);m.put(owner,tag);m.put(owner+4,tag);
    m.put(tag+20,left);
    m.put(rows,other_tag);m.put(input,other_tag);m.put(other_tag,row);m.put(row+20,right);
    m.put(table,map);
    const Word which=(k==7 ? 0xffffffffu : 1u)*32+(k==9 ? 2u : 3u);
    m.put(map+0x218c+4*which,pair);
    if(k==13)m.drop(owner);
    if(k==14)m.drop(globals);
    if(k==15)m.drop(pool);
    if(k==16)m.drop(map+0x218c+4*which);
    if (k == 29) m.drop(tag_table);
    if (k == 30) m.drop(rows);
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x2f6eb0, owner_2f6eb0::original::run_2f6eb0, owner_2f6eb0::candidate::run_2f6eb0, fixture, trace_target);
    run.compare(0x2f7130, owner_2f7130::original::run_2f7130, owner_2f7130::candidate::run_2f7130, fixture, trace_target);
    return report(5, run.reference) ? 0 : 1;
}
