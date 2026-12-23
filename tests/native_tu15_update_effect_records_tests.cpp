#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_effect_records.hpp"

using namespace update_service_harness;
namespace {
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (tail) throw std::runtime_error("Unexpected tail call");
    log_call(site);
    Child child(s,target,site==0x2f6c91 ? 4 : 0);
    if (site==0x1d8437) {
        if (target!=0x2e3250 || child.arg(2)!=12) throw std::runtime_error("Unexpected growth");
        child.put(child.arg(1),output);
        if (child.k==15) child.put(child.arg(1)+4,6);
    } else if (site==0x2f6c88 && child.k%2) child.put(unit,other_tag);
    child.finish();
}

#include "effect_records.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_1d8400[]{0x1d843c};
    if (pc == 0x1d8400 && n < std::size(sites_1d8400)) return sites_1d8400[n];
    constexpr Word sites_2f6c80[]{0x2f6c8b, 0x2f6c93};
    if (pc == 0x2f6c80 && n < std::size(sites_2f6c80)) return sites_2f6c80[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    m.put(0x46a0d0,special_float(fp_rng));
    for (Word i=0; i<64; i+=4) m.put(input+i,rng());
    m.put(output,0);
    if (pc==0x178d80) {
        g[2]=k==6 ? sp-32 : k==9 ? 0xfffffff0 : output+k;
    } else if (pc==0x116920) {
        g[0]=unit_id;
        m.put(unit+0x33e,k==12 ? 0x8000 : k%2 ? 0xffc3 : 32,2);
    } else if (pc==0x1706f0) {
        g[0]=unit_id;
        g[7]=k==5 ? 0xffffff80 : k%3;
        m.put(tag+0x70,k==8 ? 0xffffffff : k==7 ? 0 : k==10 ? 0x10000001 : 4);
        m.put(tag+0x74,input);
        for (Word i=0; i<4; ++i) m.put(input+5+16*i,i==2 && k%2 ? 128 : i,1);
    } else if (pc==0x1ce670) {
        g[1]=input; g[0]=k==0 ? output : k<16 ? input+k : input+15-k;
    } else if (pc==0x1d8400) {
        g[2]=unit;
        m.put(unit+0x7c,input); m.put(unit+0x80,k%3==1 ? 3 : 4);
        m.put(unit+0x84,k%3==2 ? 4 : 0x80000004);
        m.put(sp+4,rng()); m.put(sp+8,rng()); m.put(sp+12,rng());
    } else {
        g[1]=unit;
        m.put(unit+12,other); m.put(other,input); m.put(input+20,0x123450);
        m.put(unit,tag); m.put(tag,0x112200); m.put(other_tag,0x304050);
    }
    if (k==26) m.drop(input);
    if (k==27) m.drop(output);
    if (k==28) m.drop(unit);
    if (k == 29) m.drop(tag_table);
    if (k == 30) m.drop(rows);
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x116920, owner_116920::original::run_116920, owner_116920::candidate::run_116920, fixture, trace_target);
    run.compare(0x178d80, owner_178d80::original::run_178d80, owner_178d80::candidate::run_178d80, fixture, trace_target);
    run.compare(0x1706f0, owner_1706f0::original::run_1706f0, owner_1706f0::candidate::run_1706f0, fixture, trace_target);
    run.compare(0x1ce670, owner_1ce670::original::run_1ce670, owner_1ce670::candidate::run_1ce670, fixture, trace_target);
    run.compare(0x1d8400, owner_1d8400::original::run_1d8400, owner_1d8400::candidate::run_1d8400, fixture, trace_target);
    run.compare(0x2f6c80, owner_2f6c80::original::run_2f6c80, owner_2f6c80::candidate::run_2f6c80, fixture, trace_target);
    return report(3, run.reference) ? 0 : 1;
}
