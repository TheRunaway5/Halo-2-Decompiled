#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_combat_spin.hpp"

using namespace update_service_harness;
namespace {


#include "combat_spin.inc"

Word trace_target(Word pc, Word n) {

    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    g[0]=unit_id;
    m.put(0x46a0d0,u(1.f));
    m.put(0x46a0ec,u(1.e-5f));
    m.put(0x51df54,globals); m.put(globals+4,u(1.f/30.f));
    m.put(unit+0x12c,rng());
    for (Word i=0; i<12; i+=4) {
        const auto value = k==4 ? 0 : k==7 ? (i ? 0 : u(1.e-5f)) :
            k==10 ? (i ? 0 : u(1.e-6f)) : k==15 ? u(float(i+1)) : special_float(fp_rng);
        m.put(unit+0x94+i,value);
    }
    if (k==12) m.drop(globals);
    if (k==13) m.drop(unit);
    if (k == 29) m.drop(tag_table);
    if (k == 30) m.drop(rows);
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    if (!run.reference) {
        const auto traced = [](Word pc, unsigned n, auto &rng, auto &fp_rng) {
            auto c = fixture(pc, n, rng, fp_rng);
            c.full_observation = true;
            return c;
        };
        check(0x100d40, support_motion::run_100d40, support_motion::candidate,
              run.cases, false, traced, trace_target, 32, true);
    }
    run.compare(0x100d40, owner_100d40::original::run_100d40, owner_100d40::candidate::run_100d40, fixture, trace_target);
    return report(0, run.reference) ? 0 : 1;
}
