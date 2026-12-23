#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_feedback_ring_service.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    Child child(s, target, target == 0x1494f0 ? 4 : target == 0x203d80 ? 20 : 0);
    auto &g = s.gp;
    const Word k = child.k;
    if (target == 0x149150) g[0] = 200;
    if (target == 0x1494f0) g[0] = child.arg(1) == u(1.f) ? 30 : 90;
    if (target == 0x24530) {
        s.xmm[0] = _mm_set_ss(k == 12 ? 1.f : k == 13 ? f(0x7fc12345) : .5f);
        if (k == 14) child.put(g[1] + 12, 60);
        if (k == 15) child.put(g[1] - 4, 0xffff, 2);
        if (k == 16) child.put(globals + 62, 2, 2);
    }
    if (target == 0x203d80) {
        auto hash = mix(child.arg(1), child.arg(2));
        for (Word offset = 0; offset < 24; offset += 4)
            hash = mix(hash, r(s.memory, child.arg(5) + offset));
        log_call(hash);
    }
    child.finish();
}

#include "feedback_ring_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_1d2940[]{0x1d295c, 0x1d2981, 0x1d2993, 0x1d29a5, 0x1d2a28, 0x1d2c8d};
    if (pc == 0x1d2940 && n < std::size(sites_1d2940)) return sites_1d2940[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    m.put(0x5020a8, globals);
    m.put(globals + 1, k != 7, 1);
    m.put(0x46a0d0, u(1.f));
    m.put(sp + 8, input); m.put(sp + 12, 11, 2);
    m.put(sp + 16, k == 8 ? none : k == 9 ? 0 : 5, 2);
    const Word head = k == 10 ? 31 : 0;
    const Word count = k == 5 ? 0 : k == 11 && n < 32 ? 31 : 2;
    m.put(globals + 60, head, 2);
    m.put(globals + 62, (head + count) & 31, 2);
    for (Word i = 0; i < 3; ++i) m.put(input + 4*i, special_float(fp_rng));
    for (Word i = 0; i < count; ++i) {
        const auto record = globals + 64 + 24*((head + i) & 31);
        m.put(record, k == 11 || k == 17 || (k == 18 && i == 0) ? 10 : 11, 2);
        m.put(record + 4, k == 19 ? 0x7fff : 2, 2);
        for (Word j = 0; j < 3; ++j) m.put(record + 8 + j*4, special_float(fp_rng));
        m.put(record + 20, k == 6 ? 150 : k == 10 && i == 0 ? 80 :
                  k == 17 && i == 1 ? 60 : k == 20 ? 170 : k == 21 ? 0 : 192);
    }
    if (k == 22) m.drop(input);
    if (k == 23) m.denied_write = globals + 68;
    if (k == 24) m.drop(globals);
    if (k == 25) m.drop(0x46a0d0);
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x1d2940, owner_1d2940::original::run_1d2940, owner_1d2940::candidate::run_1d2940, fixture, trace_target);
    return report(6, run.reference) ? 0 : 1;
}
