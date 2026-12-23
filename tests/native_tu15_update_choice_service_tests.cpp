#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_choice_service.hpp"

using namespace update_service_harness;
namespace {


#include "choice_service.inc"

Word trace_target(Word pc, Word n) {

    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    g[7] = output;
    g[2] = k == 17 ? output : scratch;
    m.put(g[2], k == 18 ? none : k == 19 ? 2 : 0);
    m.put(sp + 4, input);
    m.put(sp + 8, k == 5 ? 1 : k == 6 ? 4 : none);
    m.put(sp + 12, k == 1 || k == 7 ? 41 : 0);
    m.put(sp + 16, k == 1 ? 3 : k == 2 || k == 7 || k == 8 ? 5 : 0);
    m.put(sp + 20, k >= 9 ? 1 : 0);
    m.put(sp + 24, k == 10 ? 1 : k == 11 ? 0 : 3);
    m.put(input + 8, k == 3 ? none : k == 4 || k == 8 ? 0 : 3);
    m.put(input + 12, row);
    m.put(0x4f3cd8, k == 20 ? row + 12 : globals);
    m.put(globals, rng());
    m.put(0x46a160, u(1.f / 65536.f));
    for (Word i = 0; i < 3; ++i) {
        const Word entry = row + i * 32;
        m.put(entry + 4, k == 17 ? 0 : 0x81 + i, 1);
        m.put(entry + 8, special_float(fp_rng));
        m.put(entry + 12, k == 21 ? none : k == 22 ? 0 : 3);
        m.put(entry + 16, pool);
        const Word choice = pool + i * 24;
        m.put(choice + 4, k == 17 ? 0 : 3 + i, 1);
        m.put(choice + 5, 2 + i, 1);
        m.put(choice + 6, 40 + i, 2);
        m.put(choice + 12, rng());
        m.put(choice + 16, rng());
        m.put(choice + 20, k == 12 ? 0 : k == 13 ? 0x7fc00013 + i :
              k < 17 ? u(0.4f) : special_float(fp_rng));
    }
    c.abi.x87_depth = k == 14 ? 8 : k % 7;
    m.put(output + 92, 0);
    if (k == 15) m.denied_write = globals;
    if (k == 16) { m.denied_write = scratch; m.writes_before_denial = 1; }
    if (k == 23) m.denied_write = output + 20;
    if (k == 24) m.drop(globals);
    if (k == 25) m.drop(pool);
    if (k == 26) m.drop(row);
    if (k == 27) m.drop(output);
    if (k == 28) m.drop(0x46a160);
    if (k == 29) m.drop(scratch);
    if (k == 30) m.drop(sp);
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x170930, owner_170930::original::run_170930, owner_170930::candidate::run_170930, fixture, trace_target);
    return report(0, run.reference) ? 0 : 1;
}
