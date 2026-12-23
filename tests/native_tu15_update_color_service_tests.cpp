#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_color_service.hpp"
#include "gameplay/objects/native_tu15_factory_colors.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    Child child(s, target, target == 0x3dd00 ? 8 : 0);
    if (target == 0x37dc0a) {
        s.fp.st(1) = std::fmod(s.fp.st(1), s.fp.st(0));
        s.fp.pop();
        if (child.k == 19) child.put(unit + 104, u(-2.f));
    } else if (target == 0x1343e0 || target == 0x134510) {
        const Word source = target == 0x1343e0 ? s.gp[1] : s.gp[2];
        const Word output = target == 0x1343e0 ? s.gp[2] : s.gp[1];
        for (Word i = 0; i < 12; i += 4) child.put(output + i, r(s.memory, source + i));
    } else if (target != 0x3dd00) throw std::runtime_error("Unexpected color service");
    child.finish();
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (tail || target != 0x37dc0a) throw std::runtime_error("Unexpected color dispatch");
    log_call(site);
    action_child(s, target);
}

#include "color_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_c0270[]{0xc03d5, 0xc03f7, 0xc050b, 0xc0517, 0xc05be, 0xc0673};
    if (pc == 0xc0270 && n < std::size(sites_c0270)) return sites_c0270[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    (void)pc;
    // The placement caller passes &request->colors (BA1F7). The second
    // caller pushes a null mask and pointer (14EBC9), including on a
    // populated object. Neither permits a speculative override read.
    const bool reset = k == 0 || k == 5 || k == 6;
    m.put(sp, reset ? 0x14ebce : 0xba1fc);
    g[3] = unit_id;
    m.put(sp + 8, k == 7 || k == 8 ? 1 : k == 9 ? 2 : 0);
    m.put(sp + 12, reset ? 0 : k == 8 ? unit + 0x3fc : input);
    m.put(unit + 0x124, k == 6 ? 0 : k == 23 ? 23 : k == 9 || k == 10 ? 48 : 24, 2);
    m.put(unit + 0x126, 0x400, 2);
    m.put(unit + 0xb1, k == 11 ? none : 0, 1);
    m.put(unit + 100, u(-0.75f));
    m.put(unit + 104, k == 20 ? u(1.25f) : u(0.6f));
    m.put(unit + 108, u(0.0f));
    m.put(tag + 56, k == 12 ? none : other_id);
    m.put(other_tag + 84, row); m.put(row, 9);
    m.put(tag + 176, globals);
    for (Word i = 0; i < 2; ++i) {
        m.put(globals + 16*i, k == 13 ? 0 : k == 14 ? none : 2);
        m.put(globals + 16*i + 4, pool);
        m.put(pool + 32*i, k == 15 ? 0 : k == 16 ? u(-1.f) : k == 17 ? 0x7fc00001 : u(1.f));
        m.put(pool + 32*i + 28, k == 18 ? 8 : i ? 9 : 0);
        for (Word j = 0; j < 6; ++j)
            m.put(pool + 32*i + 4 + j*4, n >= 32 ? special_float(fp_rng) :
                  j % 3 ? u(0.8f*j - 0.2f) : u(((k & 1) != 0) == (j == 0) ? 0.1f : 0.9f));
    }
    m.put(0x474c70, map);
    for (Word i = 0; i < 24; i += 4) {
        m.put(input + i, special_float(fp_rng)); m.put(map + i, special_float(fp_rng));
        m.put(unit + 0x3fc + i, special_float(fp_rng));
    }
    m.put(0x46a0d0, u(1.f)); m.put(0x46a0cc, u(0.5f));
    m.put(0x46a1d0, 0); m.put(0x46a1d4, 0x3ff00000);
    for (Word i = 0; i < 20; i += 4) m.put(0x46a46c + i, u(0.13f + 0.04f*i));
    if (k == 21) m.drop(pool);
    if (k == 22) m.drop(map);
    if (k == 24) m.drop(other_tag);
    if (k == 25) c.abi.x87_depth = 7;
    if (k == 26) c.abi.x87_depth = 8;
    if (k == 27) m.drop(0x46a0cc);
    if (k == 28) m.denied_write = unit + 0x404;
    if (k == 29) m.denied_write = sp - 44;
    if (k == 30) m.drop(globals);
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0xc0270, owner_c0270::original::run_c0270, owner_c0270::candidate::run_c0270, fixture, trace_target);
    run.compare(0xc0270, owner_c0270::fallback::run_c0270, owner_c0270::candidate::run_c0270, fixture, trace_target);
    return report(12, run.reference) ? 0 : 1;
}
