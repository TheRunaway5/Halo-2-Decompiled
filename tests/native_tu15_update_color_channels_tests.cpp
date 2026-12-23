#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_color_channels.hpp"
using namespace update_service_harness;

namespace {
#include "color_channels.inc"

Word trace_target(Word, Word) { return 0; }

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &m = c.memory;
    const Word k = n % 32;
    const auto source = (k == 13 ? input + 0xcfb : input + n % 4);
    const auto dest = k == 10 ? source : k == 11 ? source - 4 : k == 12 ? source + 4 :
                      k == 14 ? source + 8 : k == 15 ? source - 8 : output + n % 3;
    const bool rgb = pc == 0x1343e0;
    c.abi.gp[1] = rgb ? source : dest;
    c.abi.gp[2] = rgb ? dest : source;
    for (Word i = 0; i < 12; i += 4) m.put(dest + i, rng());
    constexpr float triples[][3]{{1, 0.5, 0.75}, {0.5, 1, 0.25}, {0.25, 0.5, 1}, {0, 0, 0},
                                 {1, 1, 1}, {0.1, 0.1, 0.5}, {0, 1, 1}, {0, 0, 1}};
    if (rgb) {
        for (Word i = 0; i < 3; ++i)
            m.put(source + i*4, n < 32 ? u(triples[k%8][i]) : special_float(fp_rng));
    } else {
        m.put(source, n < 32 ? u(k == 16 ? -0.1f : k == 17 ? 1.f : (0.25f + k%6) / 6.f) : special_float(fp_rng));
        m.put(source + 4, k == 6 ? 0u : n < 32 ? u(0.75f) : special_float(fp_rng));
        m.put(source + 8, n < 32 ? u(0.5f) : special_float(fp_rng));
    }
    for (Word i = 0; i < 6; ++i)
        m.put(0x134610 + 4*i, k == 18 ? none : k == 19 ? 0 : 0x1345a3 + 0x12*(k == 20 ? 5 - i : i));
    m.put(0x46a0d0, u(1.f)); m.put(0x46a0e8, 0); m.put(0x46a10c, u(6.f));
    m.put(0x46a11c, u(2.f)); m.put(0x46a120, u(4.f)); m.put(0x46a1b8, u(1.f / 6.f));
    if (n > 32 && n % 7 == 0) m.put(0x46a10c, special_float(fp_rng));
    if (n > 32 && n % 5 == 0) m.put(0x46a1b8, special_float(fp_rng));
    if (k == 21) m.drop(source);
    if (k == 22) m.drop(0x134610);
    if (k == 23) m.drop(0x46a0d0);
    if (k == 24) m.drop(c.abi.gp[4]);
    if (k >= 25 && k <= 27) m.denied_write = dest + (k - 25) * 4;
    if (k == 28) m.put(source + 4, 0x7fc51003u);
    if (k == 29) m.put(source + 4, 0x7f801025u);
    return c;
}
} // namespace
int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x1343e0, owner_1343e0::original::run_1343e0, owner_1343e0::candidate::run_1343e0, fixture, trace_target);
    run.compare(0x134510, owner_134510::original::run_134510, owner_134510::candidate::run_134510, fixture, trace_target);
    return report(0, run.reference) ? 0 : 1;
}
