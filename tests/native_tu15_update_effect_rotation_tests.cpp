#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_effect_rotation.hpp"

using namespace update_service_harness;
namespace {


#include "effect_rotation.inc"

Word trace_target(Word pc, Word n) {

    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    g[0] = k==5 ? input : k==6 ? input+4 : k==7 ? sp-16 : output;
    g[1] = input;
    g[7] = k==8 ? input+4 : globals;
    const Word seed = rng(), sample = seed*1664525u + 1013904223u;
    const Word at = 0x44b8e8 + 12*(((sample>>16)*1026)>>16);
    for (Word i=0; i<12; i+=4) {
        const Word value = k==10 || n>=32 && k%3==0 ? special_float(fp_rng) : u(i==4);
        m.put(at+i, value);
        m.put(input+i,k==2 ? value : k==3 ? 0 : k==9 || n>=32 && k%5==0 ? special_float(fp_rng) : u(i==0));
    }
    m.put(g[7],seed); m.put(output,0);
    m.put(sp+4,n>=32 && k%5==2 ? special_float(fp_rng) : u(-.2f));
    m.put(sp+8,n>=32 && k%7==3 ? special_float(fp_rng) : u(.15f));
    m.put(0x46a0ec,u(.00001f)); m.put(0x46a0d0,u(1.f));
    m.put(0x46a0e8,0); m.put(0x46a160,u(1.f/65535.f));
    if (k==24) m.drop(at);
    if (k==25) m.drop(input);
    if (k==26) m.drop(output);
    if (k==27) m.drop(0x46a0ec);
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
    run.compare(0x148e20, owner_148e20::original::run_148e20, owner_148e20::candidate::run_148e20, fixture, trace_target);
    return report(0, run.reference) ? 0 : 1;
}
