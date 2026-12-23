#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_constraint_axes.hpp"

using namespace update_service_harness;
namespace {
Word original_estimate(WorldState &, Word);
Word source_estimate(WorldState &s, Word bits) {
    const Word answer = original_estimate(s, bits);
    log_call(mix(bits, answer));
    const Word index = r(s.memory, scratch);
    w(s.memory, s.observe, 0xe00000+index, scratch, 4, index+1);
    return answer;
}

#include "constraint_axes.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_1d65a0[]{0xe00000, 0xe00001, 0xe00002, 0xe00003};
    if (pc == 0x1d65a0 && n < std::size(sites_1d65a0)) return sites_1d65a0[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    g[0]=k==5 ? input : k==7 ? sp-80 : output;
    m.put(output,0);
    for (Word i=0; i!=6; ++i) {
        m.put(sp+8+i*4,input+i*16);
        for (Word lane=0; lane!=4; ++lane) {
            const Word bits = k==8 ? 0 : k<11 ? u(float(lane+i+1)) : special_float(fp_rng);
            m.put(input+16*i+4*lane,bits);
        }
    }
    m.put(0x46a0cc,u(.5f));
    m.put(0x46a0e4,u(3.f));
    if (k!=24) c.reciprocal_sqrt = [k](Word bits) {
        if (k==25) throw std::runtime_error("Estimate interrupted");
        if (k==26) return 0xffc76543u;
        if (k==27) _mm_setcsr(_mm_getcsr() | 0x20);
        return u(_mm_cvtss_f32(_mm_rsqrt_ss(_mm_set_ss(f(bits)))));
    };
    if (k==22) m.drop(output);
    if (k==23) m.drop(0x46a0cc);
    if (k==28) m.drop(input);
    if (k == 29) m.drop(tag_table);
    if (k == 30) m.drop(rows);
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x1d65a0, owner_1d65a0::original::run_1d65a0, owner_1d65a0::candidate::run_1d65a0, fixture, trace_target);
    return report(4, run.reference) ? 0 : 1;
}
