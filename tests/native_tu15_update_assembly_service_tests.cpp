#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_assembly_service.hpp"

using namespace update_service_harness;
namespace {
constexpr Word allocate = 0x120000, release = 0x120004, kind = 0x120008;
void action_child(WorldState &s, Word target) {
    const Word bytes = target == 0x2e4350 || target == 0x2e4470 || target == 0x31bc40 || target == 0x2e5d60 ? 4 :
        target == 0x2e44d0 || target == 0x2e4690 || target == allocate || target == 0x1dfa80 ? 8 :
        target == release || target == 0x2e6030 ? 12 : 0;
    Child child(s, target, bytes);
    const Word k = child.k;
    auto &g = s.gp;
    switch (target) {
    case 0x31b3e0:
        child.put(g[1] + 12, map);
        child.put(g[1] + 20, k == 15 ? 0x80000000 : 3);
        break;
    case 0x2e44d0:
        for (Word i = 0; i < 64; i += 4) child.put(g[1] + i, target ^ i);
        break;
    case 0x2e4350: case 0x2e4690: case 0x2e4470:
        for (Word i = 0; i < 16; i += 4) child.put(g[1] + i, target ^ i);
        break;
    case 0x31bc40:
        for (Word i = 0; i < 0xb5; i += 4) log_call(r(s.memory, child.arg(1) + i));
        g[0] = g[1];
        break;
    case 0x2e6030: g[0] = g[1]; break;
    case kind: g[0] = k == 16 ? 3 : child.ret == 0x1df4b7 ? 19 : 21; break;
    case allocate: g[0] = k == 20 ? 0 : pool; break;
    case 0x1dfa80: log_call(r(s.memory, g[1] + 4)); break;
    default: break;
    }
    child.finish();
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    log_call(mix(site, target | Word(tail) << 31));
    action_child(s, target);
}

#include "assembly_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_1df380[]{0x1df3a7, 0x1df3b4, 0x1df3f5, 0x1df4b7, 0x1df4d7, 0x1df4f8, 0x1df516, 0x1df51f, 0x1df52e, 0x1df543, 0x1df565, 0x1df577, 0x1df59c};
    if (pc == 0x1df380 && n < std::size(sites_1df380)) return sites_1df380[n];
    constexpr Word sites_1df640[]{0x1df653, 0x1df66b, 0x1df676, 0x1df6a0};
    if (pc == 0x1df640 && n < std::size(sites_1df640)) return sites_1df640[n];
    constexpr Word sites_1ded80[]{0x1dee0f, 0x1dee23};
    if (pc == 0x1ded80 && n < std::size(sites_1ded80)) return sites_1ded80[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    g[0] = output;
    g[1] = output;
    g[7] = owner;
    m.put(output + 4, rng());
    m.put(output + 8, unit_id);
    m.put(0x48c938, globals);
    m.put(globals, globals + 0x100);
    m.put(globals + 0x110, allocate);
    m.put(globals + 0x114, release);
    m.put(pool, 0);
    m.put(sp + 4, other);
    if (pc == 0x1df380) {
        m.put(sp + 8, k == 13 ? 0 : 1);
        m.put(sp + 12, k == 14);
        m.put(sp + 16, input);
        m.put(sp + 28, input + 16);
        m.put(sp + 40, input + 64);
        m.put(sp + 44, k % 2 ? 10 : 3);
        m.put(sp + 48, k % 2);
        m.put(unit + 0xc0, k % 2 ? 0x20 : 0, 1);
        for (Word i = 0; i < 128; i += 4) m.put(input + i, rng());
        m.put(other, other_tag);
        m.put(other + 12, owner);
        m.put(owner, other_tag);
        m.put(owner + 12, row);
        m.put(other_tag + 20, kind);
        if (k == 17) m.denied_write = output + 4;
        if (k == 18) m.denied_write = sp + 36;
    } else if (pc == 0x1df640) {
        m.put(sp + 8, special_float(fp_rng));
        m.put(0x46a130, k == 10 ? special_float(fp_rng) : u(0.5f));
        if (k == 11) m.drop(0x46a130);
    } else {
        m.put(output + 112, input);
        m.put(output + 116, k == 0 ? 1 : k == 2 ? none : k == 3 ? 0 : 3);
        m.put(owner + 72, globals);
        m.put(globals + 60, row);
        for (Word i = 0; i < 3; ++i) {
            m.put(input + 72 + i*96, map + i);
            m.put(input + 76 + i*96, k == 4 ? 0 : 1);
            m.put(map + i, i, 1);
            m.put(row + i*144, k == 0 || (k == 6 && i == 1) ? none : k == 5 ? 3 - i : rng(), 2);
        }
        if (k == 7) { m.denied_write = output + 25; m.writes_before_denial = 1; }
    }
    if (k == 21) m.denied_write = pool + 4;
    if (k == 23) m.drop(row);
    if (k == 24) m.drop(other_tag);
    if (k == 25) m.drop(unit);
    if (k == 26) m.drop(input);
    if (k == 27) m.drop(globals);
    if (k == 28) m.drop(owner);
    if (k == 29) m.drop(output);
    if (k == 30) m.drop(sp);
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x1df380, owner_1df380::original::run_1df380, owner_1df380::candidate::run_1df380, fixture, trace_target);
    run.compare(0x1df640, owner_1df640::original::run_1df640, owner_1df640::candidate::run_1df640, fixture, trace_target);
    run.compare(0x1ded80, owner_1ded80::original::run_1ded80, owner_1ded80::candidate::run_1ded80, fixture, trace_target);
    return report(19, run.reference) ? 0 : 1;
}
