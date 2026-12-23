#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_placement_service.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    const Word bytes = target == 0xb9960 || target == 0xcf5a0 ? 12 :
        target == 0xcef90 || target == 0xe8e50 ? 0 : 4;
    Child child(s, target, bytes);
    switch (target) {
    case 0xb9960:
        child.put(s.gp[6], child.arg(1));
        if (child.k == 8) child.put(tag + 0x1c0, 1);
        break;
    case 0xb9b70:
        s.gp[0] = child.k == 6 ? none : other_id;
        if (child.k == 9) child.put(globals + 8, 1);
        break;
    case 0xcfaa0: s.gp[0] = child.k == 5 || child.k == 10; break;
    case 0xcf5a0: s.gp[0] = child.k != 4; break;
    case 0xe8e50: child.put(s.gp[7] + 4, child.ret); break;
    case 0xba570:
        if (child.k == 10) child.put(tag + 0x1c4, row);
        break;
    }
    child.finish();
}

#include "placement_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_c6850[]{0xc6860, 0xc6895, 0xc689b};
    if (pc == 0xc6850 && n < std::size(sites_c6850)) return sites_c6850[n];
    constexpr Word sites_cef90[]{0xcefef, 0xceff7, 0xcf02b, 0xcf038, 0xcf042};
    if (pc == 0xcef90 && n < std::size(sites_cef90)) return sites_cef90[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    g[0] = g[7] = unit_id;
    m.put(0x4f3218, globals);
    m.put(globals + 8, k % 3 == 0 || k == 10 ? 1 : 2);
    if (k == 2 || k == 5 || k == 10) m.put(globals + 8, 2);
    m.put(tag + 0x1c0, k == 11 ? 0 : k == 12 ? none : 1 + k % 4);
    m.put(tag + 0x1c4, input);
    for (Word i = 0; i < 4; ++i) {
        m.put(input + 8*i + 4, k == 7 ? none : other_id);
        m.put(row + 8*i + 4, none);
        m.put(unit + 0x218 + i*4, i == k % 6 ? other_id : i == (k + 3) % 6 ? none : owner_id);
    }
    if (pc == 0xcfaa0) m.put(sp + 4, k % 8 == 6 ? owner_id : other_id);
    if (pc == 0xce3a0) {
        g[1] = (rng() & 0xffff0000) | ((k % 3 - 1) & 0xffff);
        g[3] = k % 5 - 2;
        m.put(unit + 0x23e, k % 4 - 1, 1);
        m.put(unit + 0x23f, k % 5 - 2, 1);
    }
    if (k == 13) m.drop(tag);
    if (k == 14) m.drop(other);
    if (k == 15) m.drop(input);
    if (k == 16) m.drop(rows);
    if (k == 17) m.denied_write = sp - 24;
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0xc6850, owner_c6850::original::run_c6850, owner_c6850::candidate::run_c6850, fixture, trace_target);
    run.compare(0xcef90, owner_cef90::original::run_cef90, owner_cef90::candidate::run_cef90, fixture, trace_target);
    run.compare(0xcfaa0, owner_cfaa0::original::run_cfaa0, owner_cfaa0::candidate::run_cfaa0, fixture, trace_target);
    run.compare(0xcfb00, owner_cfb00::original::run_cfb00, owner_cfb00::candidate::run_cfb00, fixture, trace_target);
    run.compare(0xce3a0, owner_ce3a0::original::run_ce3a0, owner_ce3a0::candidate::run_ce3a0, fixture, trace_target);
    return report(8, run.reference) ? 0 : 1;
}
