#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_point_query_service.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    Child child(s, target, target == 0x16b870 || target == 0x1f7e90 ? 8 :
                                 target == 0x1f7e00 || target == 0x1f8080 ? 4 : 0);
    auto &g = s.gp;
    const auto k = child.k;
    switch (target) {
        case 0x16b870:
            if (g[1] == other_id) w(s.memory, s.observe, 0x16bd77, scratch, 4, 0x16bc80);
            if (k == 18) child.put(unit + 76, 0x3f000000);
            g[0] = k != 5;
            break;
        case 0x1f7e00:
            child.put(g[6], child.arg(1));
            g[0] = k != 6;
            break;
        case 0x1f8080:
            if (k == 17) child.put(child.sp + 60, output);
            g[0] = k == 7 || (k == 8 && r(s.memory, child.arg(1)) == other_id);
            break;
        case 0xbbd10:
            g[0] = k == 9;
            break;
        case 0x1f7e90:
            child.put(child.arg(1), 0);
            if (k == 18) child.put(unit + 16, pool);
            break;
        case 0x1f7f60: {
            const auto i = r(s.memory, g[6]);
            child.put(g[6], i+1);
            child.put(g[6] + 20, (k == 15 ? 255u : i) | 0xabcd1200);
            child.put(g[6] + 24, tag + 4*i);
            g[0] = i < (k == 5 ? 0u : k == 15 ? 1u : 2u);
            break;
        }
        case 0x14cdb0:
            if (k == 17) child.put(pool + 52, 0);
            if (k == 19) s.xmm[4] = _mm_set_ss(3.f);
            g[0] = k == 6 || (k == 7 && g[1] == tag + 4) ? none : 7;
            break;
        default: throw std::runtime_error("Unknown point query child");
    }
    child.finish();
}

#include "point_query_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_16bc80[]{0x16bcc9, 0x16bd30, 0x16bd3c, 0x16bd5f, 0x16bd77};
    if (pc == 0x16bc80 && n < std::size(sites_16bc80)) return sites_16bc80[n];
    constexpr Word sites_1f8080[]{0x1f809e, 0x1f80a7, 0x1f81c7, 0x1f81d5};
    if (pc == 0x1f8080 && n < std::size(sites_1f8080)) return sites_1f8080[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    if (pc == 0x16bc80) {
        m.put(sp + 8, k == 10 || k == 11);
        m.put(sp + 12, k == 11 ? 0x20000 : 0);
        m.put(sp + 16, input);
        m.put(unit + 16, k == 12 ? none : other_id); m.put(unit + 12, k == 13 ? owner_id : none);
        for (Word p : {other, owner}) { m.put(p + 12, none); m.put(p + 16, none); }
        for (Word p : {unit, other, owner}) {
            for (Word i = 0; i < 3; ++i) m.put(p + 64 + 4*i, k >= 22 ? special_float(fp_rng) : 0);
            m.put(p + 76, k >= 22 ? special_float(fp_rng) : k == 14 ? 0 : 0x3f800000);
        }
        for (Word i = 0; i < 3; ++i) {
            m.put(input + 4*i, k >= 22 ? special_float(fp_rng) : i ? 0 : 0x3f800000);
            m.put(output + 4*i, 0);
        }
        if (k == 15) m.drop(input);
        if (k == 16) m.drop(other);
    } else {
        g[7] = input;
        m.put(sp + 4, unit);
        m.put(unit + 4, tag); m.put(unit + 8, row); m.put(unit + 12, owner);
        const Word matrix = k == 12 ? sp - 64 : k == 13 ? pool + 0xce4 : pool;
        m.put(unit + 16, k == 18 ? 0 : matrix);
        m.put(0x46a0d0, 0x3f800000);
        for (Word i = 0; i < 3; ++i) m.put(input + 4*i, special_float(fp_rng));
        for (Word i = 0; i < (k == 12 ? 1u : 2u); ++i) {
            const Word base = matrix + 52*(k == 15 ? 255 : i);
            for (Word j = 4; j < 52; j += 4) m.put(base + j, special_float(fp_rng));
            m.put(base, k >= 20 ? special_float(fp_rng) : k == 8 ? 0x80000000 :
                  k == 9 ? 0x7fc12345 : i == 1 || k == 10 ? 0x3f800000 : 0x40000000);
        }
        if (k == 11) m.drop(input);
        if (k == 14) m.drop(pool);
        if (k == 16) m.denied_write = sp - 36;
    }
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x16bc80, owner_16bc80::original::run_16bc80, owner_16bc80::candidate::run_16bc80, fixture, trace_target);
    run.compare(0x1f8080, owner_1f8080::original::run_1f8080, owner_1f8080::candidate::run_1f8080, fixture, trace_target);
    return report(9, run.reference) ? 0 : 1;
}
