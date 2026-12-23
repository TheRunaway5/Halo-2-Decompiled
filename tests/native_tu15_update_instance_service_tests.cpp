#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_instance_service.hpp"

using namespace update_service_harness;
namespace {
constexpr Word allocate = 0x120000, deallocate = 0x120004, kind = 0x120008, destroy = 0x12000c;
void action_child(WorldState &s, Word target) {
    const Word bytes = target == 0x1de810 || target == deallocate ? 12 : target == 0x1de8e0 ? 48 :
        target == allocate || target == 0x306370 ? 8 :
        target == 0x145560 || target == 0x2e4650 || target == 0x2e88b0 || target == destroy ? 4 : 0;
    Child child(s, target, bytes);
    auto &g = s.gp;
    const Word k = child.k;
    switch (target) {
    case 0x1de8e0:
        child.put(child.arg(9), k == 17 ? 0 : k == 18 || k == 25 ? 1 : 2 + k % 2);
        break;
    case kind:
        g[0] = child.ret == 0x1de55e && k % 2 ? 21 : k == 23 ? 19 : 3;
        break;
    case allocate:
        g[0] = k == 26 && child.ret == 0x1de5ab ? 0 : k == 27 && child.ret == 0x1de756 ? 0 :
            child.arg(1) == 0x50 ? pool + 0x500 : child.arg(1) == 0x38 ? pool + 0x800 : pool;
        break;
    case 0x144090: case 0x145560: {
        const Word matrix = target == 0x144090 ? g[0] : child.arg(1);
        for (Word i = 0; i < 52; i += 4) child.put(matrix + i, (target + i) ^ k);
        break;
    }
    case 0x2e88b0:
        g[0] = g[1];
        child.put(g[0], other_tag);
        child.put(g[0] + 6, 1, 2);
        break;
    case 0x2e5af0:
        log_call(mix(child.arg(1), child.arg(2)));
        for (Word i = 0; i < 80; i += 4) child.put(child.arg(2) + i, target + i);
        break;
    case 0x306370: g[0] = g[1]; break;
    case 0x283450: log_call(child.arg(1)); g[0] = k % 2 ? 0 : 1; break;
    }
    child.finish();
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    log_call(mix(site, target | Word(tail) << 31));
    action_child(s, target);
}

#include "instance_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_1de170[]{0x1de1a9, 0x1de1d5, 0x1de2de, 0x1de31d, 0x1de457, 0x1de46f, 0x1de55e, 0x1de570, 0x1de587, 0x1de5ab, 0x1de5b7, 0x1de700, 0x1de756, 0x1de76e, 0x1de798, 0x1de7af, 0x1de7e4};
    if (pc == 0x1de170 && n < std::size(sites_1de170)) return sites_1de170[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    const Word arguments[]{owner, unit, input, input + 0x100, output, owner, owner, map,
        output + 16, output + 32, output + 48, output + 0x90, output + 0x94, output + 0x98, output + 0x9c};
    for (Word i = 0; i < std::size(arguments); ++i) m.put(sp + 4 + 4*i, arguments[i]);
    m.put(unit + 0x48, globals);
    m.put(globals + 0x3c, row);
    m.put(unit + 0x44, globals);
    m.put(globals + 4, unit_id);
    m.put(tag + 0x4c, tag + 0x100);
    m.put(0x474d30, tag + 0x300);
    m.put(0x46a0d0, 0x3f800000);
    m.put(0x48c938, globals + 0x100);
    m.put(globals + 0x100, globals + 0x200);
    m.put(globals + 0x210, allocate);
    m.put(globals + 0x214, deallocate);
    for (Word i = 0; i < 3; ++i) {
        m.put(input + i, k == 19 ? 7 : k == 20 ? 6 : 1, 1);
        m.put(input + 0x100 + i, i, 1);
        const Word part = row + i*0x90, shape = other + i*0x100;
        m.put(part, k == 21 ? none : k == 22 ? 0 : i, 2);
        m.put(part + 24, rng(), 1);
        m.put(part + 30, rng(), 2);
        m.put(part + 0x38, shape);
        m.put(part + 0x3c, rng());
        for (Word j = 0x40; j < 0x80; j += 4) m.put(part + j, rng());
        m.put(part + 0x8e, 1, 1);
        m.put(shape, other_tag);
        m.put(shape + 6, 2, 2);
        m.put(shape + 12, owner);
    }
    m.put(other_tag, destroy);
    m.put(other_tag + 20, kind);
    m.put(owner, other_tag);
    m.put(owner + 6, 1, 2);
    m.put(owner + 12, other);
    m.put(pool, 0);
    m.put(map, 0);
    m.put(output, 0);
    if (k == 24) m.denied_write = pool + 0x3c;
    if (k == 25) m.denied_write = output + 64;
    if (k == 28) m.drop(row);
    if (k == 29) m.drop(other_tag);
    if (k == 30) m.drop(sp);
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x1de170, owner_1de170::original::run_1de170, owner_1de170::candidate::run_1de170, fixture, trace_target);
    return report(17, run.reference) ? 0 : 1;
}
