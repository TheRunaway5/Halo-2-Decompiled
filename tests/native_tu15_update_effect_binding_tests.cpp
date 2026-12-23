#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_effect_binding.hpp"

using namespace update_service_harness;
namespace {
constexpr Word left=0x392210, right=0x392220, pair=0x392230, alloc=0x392240;
void action_child(WorldState &s, Word target) {
    Child child(s,target,target==0x1704c0 ? 40 : target==0x17a030 ? 4 : 0);
    if (target==0x17a030 && child.k==16) child.put(child.arg(1)+2,0x12,1);
    if (target==0x1704c0 && child.k==15) child.put(unit+0xb1,0xaa,1);
    child.finish();
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (tail) throw std::runtime_error("Unexpected tail call");
    log_call(site);
    Child child(s,target,target==0x2e44d0 || target==alloc ? 8 :
          target==pair ? 16 : target==0x1ce0e0 ? 4 : 0);
    const Word k = child.k;
    if (target==alloc) s.gp[0]=k==8 ? unit+4 : output;
    if (target==0x2e44d0 && k==7) child.put(unit+4,0xaabbccdd);
    if (target==left) {
        s.gp[0]=k==10 ? none : 1;
        if (k==6) child.put(s.gp[5]+12,input);
    }
    if (target==right) s.gp[0]=k==11 ? 2 : 3;
    if (target==pair) {s.gp[0]=child.arg(1); s.gp[4]+=4; return;}
    child.finish();
}

#include "effect_binding.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_bc820[]{0xbc8c7, 0xbc8ce, 0xbc8d8};
    if (pc == 0xbc820 && n < std::size(sites_bc820)) return sites_bc820[n];
    constexpr Word sites_17a0f0[]{0x17a161, 0x17a191};
    if (pc == 0x17a0f0 && n < std::size(sites_17a0f0)) return sites_17a0f0[n];
    constexpr Word sites_2f7190[]{0x2f71c3, 0x2f7242, 0x2f7269, 0x2f7275, 0x2f7295};
    if (pc == 0x2f7190 && n < std::size(sites_2f7190)) return sites_2f7190[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    if (pc==0xbc820) {
        m.put(tag+0x38,k==19 ? none : owner_id);
        m.put(unit+0x118,k==9 ? 0xfff6 : 10*(n%15)+n%10,2);
        m.put(unit+0x11a,k==15 ? 0xffe0 : 0x140,2);
        m.put(unit+0xb1,rng(),1);
        for (Word i=0; i<24; i+=4) m.put(unit+0x140+i,rng());
    } else if (pc==0x17a0f0) {
        g[7]=k==12 ? none : k==14 ? 0x80230001 : unit_id;
        m.put(0x4f720c,globals);
        m.put(globals+0x38,k==13 ? 1 : 10);
        m.put(globals+0x44,rows);
        m.put(globals+0x24,0x40);
        m.put(rows+0x40,k==7 ? 0 : k==8 ? 0x3333 : g[7]>>16,2);
        m.put(rows+0x42,k%3==0 ? 2 : 0,1);
        m.put(rows+0x48,k==9 ? none : other_id);
        m.put(0x4f9b5c,pool);
        m.put(pool+0x44,map);
        m.put(map+52,rng(),1);
        m.put(sp+4,k%2);
    } else {
        c.abi.fs_base = k==5 ? sp+4 : globals;
        m.put(globals,rng());
        m.put(0x48c938,scratch);
        m.put(scratch,tag_table);
        m.put(tag_table+16,alloc);
        m.put(sp+4,unit);m.put(sp+8,rows);m.put(sp+12,table);m.put(sp+16,rng());
        m.put(unit,other);m.put(unit+4,rng());m.put(unit+8,k==17 ? sp-128 : pool);
        for (Word i=0; i<96; i+=4) m.put(pool+i,special_float(fp_rng));
        m.put(other+12,owner);m.put(owner,tag);m.put(tag+20,left);
        m.put(rows,other_tag);m.put(input,other_tag);m.put(other_tag,row);m.put(row+20,right);
        m.put(table,map);m.put(output,0);
        const Word which=(k==10 ? none : 1u)*32+(k==11 ? 2u : 3u);
        m.put(map+0x18c+4*which,pair);
        if (k==13) m.drop(owner);
        if (k==14) m.drop(pool);
        if (k==15) m.drop(output);
    }
    if (k==26) m.drop(unit);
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
    run.compare(0xbc820, owner_bc820::original::run_bc820, owner_bc820::candidate::run_bc820, fixture, trace_target);
    run.compare(0x17a0f0, owner_17a0f0::original::run_17a0f0, owner_17a0f0::candidate::run_17a0f0, fixture, trace_target);
    run.compare(0x2f7190, owner_2f7190::original::run_2f7190, owner_2f7190::candidate::run_2f7190, fixture, trace_target);
    return report(10, run.reference) ? 0 : 1;
}
