#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_effect_motion.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    if (target != 0x17aae0) throw std::runtime_error("Unexpected event range service");
    Child child(s, target, 12);
    const auto value = child.k == 0 ? 0x3fc00000u :
        child.k == 1 ? 0u : child.k == 2 ? 0x7f800123u : child.arg(2);
    if (child.k == 17) child.put(s.gp[3] + 0x70, 0x3f800000);
    s.fp.push(ext(f(value)));
    child.finish();
}

#include "effect_motion.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_17aba0[]{0x17abcb};
    if (pc == 0x17aba0 && n < std::size(sites_17aba0)) return sites_17aba0[n];
    constexpr Word sites_17adf0[]{0x17ae0e};
    if (pc == 0x17adf0 && n < std::size(sites_17adf0)) return sites_17adf0[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    c.abi.x87_depth %= 6;
    constexpr Word bits[] = {0x3f800000, 0x7fc12a13, 0xff800011, 0, 0x80000000, 1,
                             0xff800000, 0x7f7fffff};
    const auto scalar = [&]() -> Word {
        return n < 32 ? bits[k % 8] : special_float(fp_rng);
    };
    m.put(0x4f3cd8, globals);
    m.put(0x46a0e8, 0); m.put(0x46a0d0, 0x3f800000);
    m.put(0x46a160, 0x37800080);
    m.put(0x474d04, other);
    for (Word axis=0;axis<12;axis+=4) {
        m.put(input+axis, scalar()); m.put(other+axis, scalar());
        m.put(output+axis, scalar()); m.put(pool+axis, scalar());
    }
    const Word seed = k == 9 ? sp + 8 : k == 10 ? sp + 12 : k == 11 ? sp - 4 :
                      k == 12 ? output : k == 13 ? input : globals;
    if (pc == 0x17aab0) {
        g[0] = k == 7 ? 0x3412ffff : unit_id;
        m.put(tag, n < 32 ? k : Word(rng()));
    } else {
        g[3] = unit;
        g[6] = k == 0 ? 0xffffffffu : Word(rng());
        g[7] = k == 0 ? 0xffffffffu : Word(rng());
        m.put(unit+0x6c, n < 32 ? 0x7fc02a61u : scalar());
        m.put(unit+0x70, n < 32 ? 0x7fc02a62u : scalar());
        m.put(globals, Word(rng()));
        m.put(sp+4, seed);
        if (pc == 0x17aae0) {
            g[2] = n < 32 ? k : Word(rng());
            m.put(sp+8, scalar()); m.put(sp+12, scalar());
        } else {
            for (Word item=0;item<1026;++item) {
                const Word at=0x44b8e8+item*12;
                m.put(at, u(float(item) / 1026.0f));
                m.put(at+4, n < 32 ? 0x3f800000u : 0x7fc0107bu);
                m.put(at+8, n < 32 ? 0u : 0x7f800028u);
            }
            if (pc == 0x17aba0) {
                g[0] = unit;
                m.put(sp+8, input); m.put(sp+12, k == 6 ? input+4 : output);
                m.put(sp+16, k == 7 ? output : pool);
                m.put(sp+20, scalar()); m.put(sp+24, scalar());
                m.put(sp+28, k == 0 ? 0x3e900000u : scalar());
                m.put(sp+32, k == 0 ? 0u : Word(rng()));
                m.put(sp+36, k == 0 ? 0u : Word(rng()));
            } else {
                m.put(sp+8, k == 6 ? other+4 : output);
                m.put(sp+12, scalar()); m.put(sp+16, scalar());
            }
        }
        if (k == 18) m.drop(0x46a160);
        if (k == 19) m.drop(unit);
        if (k == 20) m.drop(globals);
        if (k == 21) m.drop(output);
        if (k == 22) m.drop(0x44b8e8);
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
    run.compare(0x17aab0, owner_17aab0::original::run_17aab0, owner_17aab0::candidate::run_17aab0, fixture, trace_target);
    run.compare(0x17aae0, owner_17aae0::original::run_17aae0, owner_17aae0::candidate::run_17aae0, fixture, trace_target);
    run.compare(0x17aba0, owner_17aba0::original::run_17aba0, owner_17aba0::candidate::run_17aba0, fixture, trace_target);
    run.compare(0x17adf0, owner_17adf0::original::run_17adf0, owner_17adf0::candidate::run_17adf0, fixture, trace_target);
    return report(2, run.reference) ? 0 : 1;
}
