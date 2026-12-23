#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_inventory_service.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    Child child(s, target, 12);
    if (child.k == 6) child.put(tag + 0x2c4, other);
    if (child.k == 7) child.put(rows + 20, owner);
    if (child.k == 8) child.put(child.sp + 32, 24);
    if (child.k == 9) child.put(tag + 0x2c0, 0);
    if (child.k == 10) s.gp[6] = other;
    s.gp[0] = target;
    child.finish();
}

#include "inventory_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_102ad0[]{0x102b40};
    if (pc == 0x102ad0 && n < std::size(sites_102ad0)) return sites_102ad0[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    const Word data = k == 3 ? unit + 0x226 : input + (n & 3);
    m.put(tag + 0x2c0, k == 1 ? 0 : k == 2 ? none : 1 + n % 3);
    m.put(tag + 0x2c4, data);
    m.put(tag + 0x2c8, k == 4 ? none : 1 + n % 2);
    m.put(tag + 0x2d0, k == 5 ? none : n % 3);
    for (Word i = 0; i < 3; ++i) {
        m.put(data + i*92 + 6, k == 3 ? 15 : rng(), 2);
        m.put(data + i*92 + 10, k == 3 ? 6 : rng(), 2);
        m.put(data + i*92 + 12, k == 3 ? 7 : rng(), 2);
    }
    if (k == 11) m.denied_write = unit + 0x22c;
    if (k == 12) m.drop(tag);
    if (k == 13) m.drop(data);
    if (k == 14) m.drop(rows);
    if (k == 15) m.denied_write = unit + 0x258;
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x102ad0, owner_102ad0::original::run_102ad0, owner_102ad0::candidate::run_102ad0, fixture, trace_target);
    return report(1, run.reference) ? 0 : 1;
}
