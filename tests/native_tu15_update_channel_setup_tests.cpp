#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_channel_setup.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    Child child(s, target, target == 0x1d5320 ? 20 : 0);
    if (target == 0x1d5320 && child.k == 2) s.gp[3] = 0xabcdeff3;
    if (target == 0x1d5320 && child.k == 3) s.gp[6] = other;
    child.finish();
}

#include "channel_setup.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_1d3380[]{0x1d34b0};
    if (pc == 0x1d3380 && n < std::size(sites_1d3380)) return sites_1d3380[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    m.put(0x46a0d0, special_float(fp_rng));
    if (pc == 0x1d3180) {
        g[0] = k == 4 ? sp - 32 : k == 8 ? 0xfffffff8 : unit + k;
    } else {
        g[6] = k == 6 ? sp - 40 : unit + k;
        g[7] = k == 4 ? none : other_id;
        g[2] = k % 4 == 0 && k != 4 ? none : unit_id;
        m.put(sp + 4, k & 1);
        const Word count = rng() & 0xffff;
        m.put(other_tag + 12, count, 2);
        m.put(tag + 0x78, sign_extend(count, 2) + (k == 5));
    }
    if (k == 29) m.drop(tag_table);
    if (k == 30) m.drop(rows);
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x1d3180, owner_1d3180::original::run_1d3180, owner_1d3180::candidate::run_1d3180, fixture, trace_target);
    run.compare(0x1d3380, owner_1d3380::original::run_1d3380, owner_1d3380::candidate::run_1d3380, fixture, trace_target);
    return report(1, run.reference) ? 0 : 1;
}
