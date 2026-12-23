#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_object_removal.hpp"
using namespace update_service_harness;

namespace {
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (target != 0x18c4b0 || tail || site != 0xfa6ae) throw std::runtime_error("Object event dispatch changed");
    log_call(site);
    Child child(s, target, 4);
    child.put(output, child.arg(1));
    child.finish();
}
#include "object_removal.inc"

Word trace_target(Word pc, Word n) { return pc == 0xfa670 && n == 0 ? 0xfa6b3 : 0; }
Case fixture(Word, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word k = n % 32;
    g[0] = k == 30 ? 0x561f4891 : unit_id;
    m.put(output, 0);
    m.put(tag + 0x138, k == 1 ? none : rng() | 2u);
    m.put(0x46a0d0, n < 32 ? u(1.f) : special_float(fp_rng));
    const Word index = n < 3 ? n : rng();
    m.put(g[4] + 4, index);
    const Word slot = k == 4 ? g[4] : k == 5 ? unit + 0xaf : output + n%8;
    m.put(0x4f3218, globals);
    m.put(globals + 12, k == 2 || k == 7 ? 4 : k == 8 ? 0xff : 1, 1);
    m.put(0x4f63b8, slot - 0x7dc - index * 8);
    if (k == 7 || k == 11) m.drop(0x4f63b8);
    if (k == 15) m.drop(table);
    if (k == 16) m.drop(tag_table);
    if (k == 17) m.drop(0x46a0d0);
    if (k == 18) m.drop(unit);
    if (k == 19) m.drop(tag);
    if (k == 20) m.drop(globals);
    if (k == 21) m.denied_write = slot;
    if (k == 22) m.denied_write = unit + 0xaf;
    if (k == 23) m.denied_write = g[4] - 4;
    if (k == 24) m.drop(g[4]);
    return c;
}
} // namespace
int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0xfa670, owner_fa670::original::run_fa670, owner_fa670::candidate::run_fa670, fixture, trace_target);
    run.compare(0x15dc40, owner_15dc40::original::run_15dc40, owner_15dc40::candidate::run_15dc40, fixture, trace_target);
    return report(1, run.reference) ? 0 : 1;
}
