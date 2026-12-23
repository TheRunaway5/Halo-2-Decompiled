#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_player_event_service.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    Child child(s, target, target == 0x1d1830 || target == 0x267480 ? 4 : target == 0x1ea820 ? 20 : 0);
    auto &g = s.gp;
    const Word k = child.k;
    switch (target) {
        case 0x1e7810: g[0] = child.ret == 0x1f12b4 ? k != 16 : k == 10; break;
        case 0x1d1830: g[0] = k == 11 ? none : other_id; break;
        case 0x267480: g[0] = k == 12 ? none : unit_id; break;
        case 0x267450: g[0] = k == 13 ? 0 : output; break;
        case 0x1d0430: g[0] = k == 14 ? 0 : input; break;
        case 0xbcf70: g[0] = owner_id; break;
        case 0x1ea820: child.put(unit + 0x138, 32, 2); break;
    }
    child.finish();
}

#include "player_event_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_1f1250[]{0x1f12b4};
    if (pc == 0x1f1250 && n < std::size(sites_1f1250)) return sites_1f1250[n];
    constexpr Word sites_1d1f30[]{0x1d1f6a, 0x1d1fbf, 0x1d1fe0, 0x1d2040, 0x1d204f, 0x1d2068, 0x1d209e, 0x1d20b5};
    if (pc == 0x1d1f30 && n < std::size(sites_1d1f30)) return sites_1d1f30[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    g[0] = unit_id;
    m.put(0x51df54, map); m.put(map + 2, 30, 2); m.put(map + 8, rng());
    m.put(other + 0x138, rng(), 2);
    if (pc == 0x1f1250) {
        g[1] = other_id;
        constexpr Word codes[]{3,4,5,19,20,21,22,23,38,39,40,41};
        g[2] = 0xabcd0080 | (k < std::size(codes) ? codes[k] : rng() & 63);
        m.put(0x4f54f4, globals); m.put(globals + 68, pool);
        m.put(pool + 0x21c + 40, k == 12 ? none : 1, 2);
        m.put(pool + 0x21c + 192, rng(), 1);
        m.put(other + 170, k == 13 ? 2 : k % 2, 1);
        m.put(0x52be64, input); m.put(input, 0);
        if (k == 14) m.drop(other);
        if (k == 15) m.drop(pool);
    } else {
        g[2] = other_id;
        m.put(sp + 4, k == 15 ? 1 : 9);
        m.put(sp + 8, k == 8 ? u(-1.f) : k >= 20 && k != 31 ? special_float(fp_rng) : u(.5f));
        m.put(sp + 16, k == 16);
        m.put(0x5020a8, globals); m.put(globals + 1, k != 9, 1);
        m.put(0x46a0e8, 0); m.put(0x46a16c, special_float(fp_rng));
        m.put(other + 0x12c, k == 17 ? none : owner_id);
        m.put(other + 0x13c, k == 18 ? none : other_id);
        m.put(unit + 0x12c, k == 19 ? none : unit_id);
        m.put(unit + 0x1fc, k == 20 ? none : 4, 2);
        m.put(unit + 0x138, rng(), 2); m.put(unit + 20, owner_id);
        m.put(0x50eef0, tag); m.put(0x50eef4, other_tag);
        m.put(tag + 68, pool); m.put(other_tag + 68, row);
        m.put(pool + 68, unit_id); m.put(row + 236, special_float(fp_rng));
        m.put(output + 84, special_float(fp_rng)); m.put(input, 0);
        if (k == 21) m.drop(pool);
        if (k == 22) m.denied_write = output + 84;
    }
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x1f1250, owner_1f1250::original::run_1f1250, owner_1f1250::candidate::run_1f1250, fixture, trace_target);
    run.compare(0x1d1f30, owner_1d1f30::original::run_1d1f30, owner_1d1f30::candidate::run_1d1f30, fixture, trace_target);
    return report(9, run.reference) ? 0 : 1;
}
