#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_vehicle_action.hpp"

using namespace update_service_harness;
namespace {
void dispatch(WorldState &s, Word target, Word pc, bool tail) {
    if (tail || target != 0x37dc0a || pc != 0xf6965) throw std::runtime_error("Unexpected angle remainder");
    log_call(pc);
    Child child(s, target, 0);
    auto &st = s.fp;
    st.st(1) = std::fmod(st.st(1), st.st(0));
    st.pop();
    if (child.k == 18) child.put(0x46a5e0, u(-0.75f));
    if (child.k == 19) st.pop();
    child.finish();
}
#include "vehicle_action.inc"

Word trace_target(Word pc, Word n) { return pc == 0xf68c0 && n == 0 ? 0xf696a : 0; }
Case fixture(Word, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &m = c.memory;
    auto &g = c.abi.gp;
    g[0] = unit_id;
    const Word k = n % 32;
    m.put(unit + 0x348, k == 1 ? 0x40 : 0x48, 1);
    m.put(unit + 0x148, k == 2 ? 0x800 : 0);
    m.put(0x46a13c, 0x3f400000); m.put(0x46a22c, 0x3f333333);
    m.put(0x46a5d4, 0x40c644f8); m.put(0x46a5d8, 0x3db2b8c2);
    m.put(0x46a5dc, 0x4071463a); m.put(0x46a5e0, 0x4020d97c);
    m.put(0x46a5e8, 0x60000000); m.put(0x46a5ec, 0x401921fb); m.put(0x46a5f0, 0x41490fdb);
    m.put(unit + 0x1b0, k == 3 ? u(0.75f) : k == 4 ? 0 : k == 5 || k == 6 ? u(-1.f) :
                      k == 7 || k == 8 ? u(1.f) : n >= 32 ? special_float(fp_rng) : u(1.f));
    m.put(unit + 0x1b4, k == 3 ? u(0.7f) : k == 6 ? 0 : k == 7 ? u(-1.f) :
                      k == 8 ? 0x7fc12345 : n >= 32 ? special_float(fp_rng) : u(1.f));
    if (k == 24) m.drop(unit);
    if (k == 25) m.drop(table);
    if (k == 26) m.denied_write = g[4] - 8;
    if (k == 27) m.drop(0x46a5e8);
    if (k == 28) m.drop(rows);
    if (k == 29) m.denied_write = g[4] - 12;
    if (k == 30) m.drop(g[4]);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0xf68c0, owner_f68c0::original::run_f68c0, owner_f68c0::candidate::run_f68c0, fixture, trace_target);
    return report(1, run.reference) ? 0 : 1;
}
