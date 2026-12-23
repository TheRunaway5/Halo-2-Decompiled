#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_attribution_service.hpp"

using namespace update_service_harness;
namespace {
constexpr Word players = pool - 0x200, stride = 0x21c;
constexpr Word player(Word id) { return players + stride*(id & 0xffff); }
void action_child(WorldState &s, Word target) {
    Word bytes{};
    switch (target) {
        case 0xbcdf0: case 0x19b7d0: case 0x1f2b60: bytes = 4; break;
        case 0x19bb60: bytes = 8; break;
        case 0x1f2890: bytes = 12; break;
        case 0x15f8b0: case 0x1f1fc0: case 0x1f2a50: bytes = 16; break;
    }
    Child child(s, target, bytes);
    auto &g = s.gp;
    const Word k = child.k;
    switch (target) {
        case 0xbcdf0: g[0] = k == 18 ? 0 : unit; break;
        case 0x16e940: g[0] = k == 19 ? 0 : player(g[0]); break;
        case 0x1e7810:
            g[0] = 1;
            if (child.ret == 0x1f2380) g[0] = k == 19;
            if (child.ret == 0x1f253e) g[0] = k != 20;
            if (child.ret == 0x1f260c) g[0] = k != 15 && k != 21;
            if (child.ret == 0x1f2681) g[0] = k != 22;
            if (child.ret == 0x1f270f) g[0] = k != 23;
            break;
        case 0xbcfb0: g[0] = owner_id; break;
        case 0x1f2890:
            if (k == 24) child.put(unit + 0x30c, none);
            if (k == 25) child.put(player(other_id) + 44, none);
            if (k == 26) child.put(owner + 0x248, other_id);
            break;
        case 0x1f1fc0:
            if (k == 27) child.put(0x4f63b8, output);
            if (k == 28) child.put(input, 0);
            break;
    }
    child.finish();
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    log_call(mix(site, target | Word(tail) << 31));
    action_child(s, target);
}

#include "attribution_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_1f2280[]{0x1f22a0, 0x1f2380, 0x1f23d1, 0x1f23e6, 0x1f253e, 0x1f2558, 0x1f256a, 0x1f260c, 0x1f2681, 0x1f269c, 0x1f270f, 0x1f2745, 0x1f276b, 0x1f2775, 0x1f27c0, 0x1f27f9, 0x1f287e};
    if (pc == 0x1f2280 && n < std::size(sites_1f2280)) return sites_1f2280[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    m.put(sp + 4, input); m.put(sp + 8, unit_id);
    m.put(sp + 12, k == 17 ? none : k == 16 ? unit_id : other_id);
    m.put(sp + 16, 1); m.put(sp + 20, rng());
    m.put(input, k != 30);
    m.put(0x4f54f4, globals);
    m.put(globals + 56, k == 29 ? 1 : 4); m.put(globals + 36, stride); m.put(globals + 68, players);
    m.put(0x51df54, map); m.put(map + 2, 30, 2); m.put(map + 8, 1000);
    m.put(0x44aac8, 0); m.put(0x46a0e8, 0); m.put(0x46a120, u(4.f));
    m.put(0x46a10c, u(2.f)); m.put(0x46a240, u(.5f));
    m.put(0x4f63b8, row); m.put(row, 0); m.put(row + 0xc14, 2);
    m.put(0x56dfa8, k != 23); m.put(0x4f3218, output); m.put(output + 0x184, k != 24, 1);
    m.put(rows + 39, 0, 1);
    m.put(owner + 0x248, unit_id);
    m.put(unit + 0x13c, unit_id);
    for (Word id : {unit_id, other_id, owner_id}) {
        m.put(player(id), id >> 16, 2);
        m.put(player(id) + 44, id);
        m.put(player(id) + 192, k == 16 ? 1 : id & 255, 1);
        m.put(player(id) + 0x1c4, 0xffff, 2);
    }
    for (Word i = 0; i < 4; ++i) {
        const Word rec = unit + 0x2f0 + i*16;
        m.put(rec, k == 19 ? 0 : 990);
        m.put(rec + 4, n < 32 ? u(i ? 75.f : 100.f) : special_float(fp_rng));
        m.put(rec + 12, k == 17 ? none : i ? owner_id : other_id);
        m.put(unit + 0x330 + i, 7*i, 1);
    }
    if (k == 20) m.put(player(other_id) + 0x1c4, 0x7fff, 2);
    if (k == 21) m.put(player(owner_id), 0x1234, 2);
    if (k == 22) m.put(player(other_id), 0, 2);
    if (k == 25) m.denied_write = row;
    if (k == 26) m.drop(output);
    if (k == 28) m.drop(owner);
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x1f2280, owner_1f2280::original::run_1f2280, owner_1f2280::candidate::run_1f2280, fixture, trace_target);
    return report(17, run.reference) ? 0 : 1;
}
