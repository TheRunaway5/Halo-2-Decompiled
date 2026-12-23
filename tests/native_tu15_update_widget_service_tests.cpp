#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_widget_service.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    Child child(s, target, 0);
    s.gp[0] = child.k == 5 ? none : 0x7410001 + child.arg(6);
    if (child.k == 6) child.put(tag + 0x9c, 1);
    if (child.k == 7) child.put(input + 4, owner_id);
    if (child.k == 8) child.put(0x4739f8 + 24, 0);
    child.finish();
    s.gp[2] = globals;
}

void dispatch(WorldState &s, Word target, Word site, bool tail) {
    log_call(mix(site, target | Word(tail) << 31));
    Child child(s, target, site == 0xd6f1d ? 8 : 0);
    if (child.k == 9) child.put(unit + 0xdc, owner_id);
    if (child.k == 10) child.put(0x4ecbf0, map);
    s.gp[0] = child.k == 2 || child.k == 11 ? none : other_id;
    child.finish();
    if (site == 0xd6f4a) s.gp[2] = map;
}

#include "widget_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_d6e40[]{0xd6ef0, 0xd6f1f, 0xd6f4f};
    if (pc == 0xd6e40 && n < std::size(sites_d6e40)) return sites_d6e40[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    m.put(tag + 0x9c, k == 3 ? 0 : k == 4 ? none : k == 6 ? 3 : 1 + n % 4);
    m.put(tag + 0xa0, input);
    m.put(0x4ecbf0, globals);
    m.put(globals + 68, pool);
    m.put(map + 68, other);
    m.put(pool, 0);
    for (Word i = 0; i < 3; ++i) {
        m.put(0x4739f8 + i*56, 0x616e7421 + i);
        m.put(0x4739f8 + i*56 + 24, k == 12 ? 0 : k == 13 ? 0x16e6a0 : 0x802200 + i);
    }
    for (Word i = 0; i < 4; ++i) {
        m.put(input + i*8, 0x616e7421 + ((i + k % 3) % 4));
        m.put(input + i*8 + 4, k == 14 ? none : other_id);
    }
    if (k == 15) m.drop(0x4739f8);
    if (k == 16) m.drop(pool);
    if (k == 17) m.denied_write = pool + 14;
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0xd6e40, owner_d6e40::original::run_d6e40, owner_d6e40::candidate::run_d6e40, fixture, trace_target);
    return report(3, run.reference) ? 0 : 1;
}
