#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_compound_service.hpp"

using namespace update_service_harness;
namespace {
constexpr Word kind = 0x120000, first = 0x120004, next = 0x120008, child_at = 0x12000c,
    allocate = 0x120010, destroy = 0x120014;
void action_child(WorldState &s, Word target) {
    const Word bytes = target == child_at || target == allocate || target == 0x1df640 || target == 0x306370 ? 8 :
        target == next || target == destroy || target == 0x185910 || target == 0x2e88b0 ? 4 : 0;
    Child child(s, target, bytes);
    auto &g = s.gp;
    const Word k = policy >= 32 && policy <= 34 ? policy : child.k;
    switch (target) {
    case 0x185910:
        if (child.arg(1) == owner && k == 12) w(s.memory, s.observe, 0x1df84c, scratch, 4, target);
        if (child.arg(1) == unit && k == 19) w(s.memory, s.observe, 0x1df909, scratch, 4, target);
        child.put(g[1], r(s.memory, input));
        child.put(g[2], 0);
        break;
    case kind:
        if (g[1] == other) g[0] = k == 26 ? 17 : k == 34 ? 3 : k >= 27 ? 21 : k % 2 ? 2 : 10;
        else if (g[1] == unit) g[0] = k == 4 ? 17 : k >= 17 ? 3 : 21;
        else g[0] = 3;
        break;
    case first: g[0] = k == 2 ? none : 0; break;
    case next: g[0] = k == 20 && !child.arg(1) ? 1 : none; break;
    case child_at: g[0] = child.arg(1) ? owner : unit; break;
    case allocate:
        g[0] = child.arg(1) == 80 ? pool + 256 : pool + 512;
        if (k == 5 && policy >= 64) g[0] = 0;
        break;
    case 0x185020: g[0] = !(k >= 12 && k <= 16) && k != 19; break;
    case 0x1df640:
        g[0] = pool;
        child.put(g[0], tag);
        child.put(g[0] + 6, k == 21 ? 2 : 1, 2);
        break;
    case 0x2e88b0:
        g[0] = g[1];
        child.put(g[0], tag);
        child.put(g[0] + 6, 1, 2);
        break;
    case 0x283450: log_call(child.arg(1)); g[0] = k == 10 || k == 15 || k == 24 || k == 32; break;
    case 0x306370:
        for (Word i = 0; i < child.arg(2); ++i) log_call(r(s.memory, child.arg(1) + i*4));
        g[0] = g[1];
        break;
    case destroy: child.put(g[1] + 4, 0, 2); break;
    default: throw std::runtime_error("Unexpected compound child");
    }
    child.finish();
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    log_call(mix(site, target | Word(tail) << 31));
    action_child(s, target);
}

#include "compound_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_1df6b0[]{0x1df6d4, 0x1df70d, 0x1df731, 0x1df754, 0x1df75d, 0x1df772, 0x1df783, 0x1df79c, 0x1df7ad, 0x1df7b9, 0x1df7fc, 0x1df824, 0x1df84c, 0x1df85d, 0x1df869, 0x1df8a0, 0x1df8c4, 0x1df8da, 0x1df8ee, 0x1df909, 0x1df91e, 0x1df93a, 0x1df94d, 0x1df969, 0x1df983, 0x1df99a, 0x1df9b3, 0x1df9ca, 0x1df9e4, 0x1df9f5, 0x1dfa01, 0, 0x1dfa38, 0x1dfa58, 0x1dfa73};
    if (pc == 0x1df6b0 && n < std::size(sites_1df6b0)) return sites_1df6b0[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    m.put(sp + 4, other);
    m.put(sp + 8, map);
    m.put(sp + 12, special_float(fp_rng));
    m.put(input, special_float(fp_rng));
    m.put(0x46a0cc, u(0.5f));
    m.put(0x48b874, k == 20 ? special_float(fp_rng) : u(0.1f));
    m.put(0x51df54, globals);
    m.put(globals + 2, rng(), 2);
    m.put(0x48c938, globals + 0x100);
    m.put(globals + 0x100, globals + 0x200);
    m.put(globals + 0x210, allocate);
    m.put(pool, 0);
    m.put(tag, destroy);
    m.put(tag + 20, kind);
    m.put(tag + 44, first);
    m.put(tag + 48, next);
    m.put(tag + 52, child_at);
    for (Word shape : {unit, other, owner}) {
        m.put(shape, tag);
        m.put(shape + 12, owner);
        m.put(shape + 6, 2, 2);
        for (Word i = 16; i < 80; i += 4) m.put(shape + i, rng());
    }
    if (n >= 64) {
        if (k == 22) m.denied_write = pool + 516;
        if (k == 23) m.denied_write = pool + 6;
        if (k == 24) m.drop(0x46a0cc);
        if (k == 25) m.drop(pool);
        if (k == 26) m.drop(tag);
        if (k == 27) m.drop(globals);
        if (k == 28) m.drop(unit);
        if (k == 29) m.drop(other);
        if (k == 30) m.drop(sp);
    }
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x1df6b0, owner_1df6b0::original::run_1df6b0, owner_1df6b0::candidate::run_1df6b0, fixture, trace_target);
    return report(34, run.reference) ? 0 : 1;
}
