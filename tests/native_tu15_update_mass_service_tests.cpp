#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_mass_service.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    Child child(s, target, target == 0x2e4690 ? 8 : target == 0x2e5a50 ? 0 : 4);
    const Word k = child.k;
    if (target == 0x2e4690) {
        for (Word i = 0; i < 16; i += 4) child.put(s.gp[1] + i, r(s.memory, child.arg(2) + i));
        if (k == 9) child.put(globals + 4, 1);
        if (k == 10) child.put(globals, pool);
    } else if (target == 0x2e4a20) {
        child.put(s.gp[1], r(s.memory, child.arg(1)));
        if (k == 11) child.put(globals, pool);
    } else if (target == 0x2e5a50) {
        for (Word i = 1; i <= 3; ++i) log_call(mix(i, child.arg(i)));
        child.put(child.arg(3), r(s.memory, child.arg(1)));
    } else if (target == 0x2e4900) {
        for (Word i = 0; i < 48; i += 4) child.put(s.gp[1] + i, r(s.memory, child.arg(1) + i));
        if (k == 12) child.put(globals + 4, 1);
    } else throw std::runtime_error("Unexpected inertia service");
    child.finish();
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (tail || target != 0x2e4690) throw std::runtime_error("Unexpected mass dispatch");
    log_call(site);
    action_child(s, target);
}

#include "mass_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_2e5af0[]{0x2e5b43, 0x2e5c3e, 0x2e5c54, 0x2e5c79, 0x2e5c88};
    if (pc == 0x2e5af0 && n < std::size(sites_2e5af0)) return sites_2e5af0[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    if (pc == 0x2e5a50) {
        const Word position = k == 7 ? output : k == 8 ? sp + 8 : k == 12 ? output + 16 : input;
        const Word tensor = k == 14 ? sp + 8 : output;
        for (Word i = 0; i < 48; i += 4) m.put(tensor + i, special_float(fp_rng));
        for (Word i = 0; i < 12; i += 4) m.put(position + i, special_float(fp_rng));
        m.put(sp + 4, position);
        m.put(sp + 8, k == 4 ? u(10.f) : special_float(fp_rng));
        m.put(sp + 12, tensor);
        if (k == 15) m.drop(input);
        if (k == 16) m.denied_write = output + 16;
        if (k == 17) m.denied_write = output + 36;
        if (k == 18) m.denied_write = output + 8;
        if (k >= 22 && k <= 25) c.abi.x87_depth = k - 17;
    } else {
        m.put(sp + 4, globals);
        m.put(sp + 8, k == 20 ? input : output);
        m.put(globals, input); m.put(globals + 4, k == 5 ? 0 : k == 6 ? none : k == 7 ? 1 : 2);
        m.put(0x46a0d0, u(1.f)); m.put(0x46a0e8, u(0.f));
        for (Word base : {input, pool}) {
            for (Word i = 0; i < 2; ++i) {
                const Word part = base + i*0x90;
                m.put(part, k < 10 ? u(2.25f) : special_float(fp_rng));
                m.put(part + 4, k == 8 ? 0 : k == 13 ? u(-1.f) : k == 14 ? 0x7fcaa101 :
                     n < 32 || k < 10 ? u(1.75f + i) : special_float(fp_rng));
                for (Word j = 16; j < 144; j += 4) m.put(part + j, special_float(fp_rng));
            }
        }
        // A quiet-NaN volume followed by a denormal must be accumulated
        // with FADD m32. An extra FLD would set the denormal status bit.
        if (k == 27) {
            m.put(input, 0x7fc12340); m.put(input + 0x90, 1);
            m.put(input + 4, u(1.f)); m.put(input + 0x94, u(1.f));
        }
        m.put(output, rng());
        if (k == 15) m.drop(input);
        if (k == 16) m.denied_write = output + 24;
        if (k == 17) m.denied_write = output + 40;
        if (k == 18) m.drop(0x46a0d0);
        if (k == 19) c.abi.x87_depth = 8;
    }
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x2e5a50, owner_2e5a50::original::run_2e5a50, owner_2e5a50::candidate::run_2e5a50, fixture, trace_target);
    run.compare(0x2e5af0, owner_2e5af0::original::run_2e5af0, owner_2e5af0::candidate::run_2e5af0, fixture, trace_target);
    return report(5, run.reference) ? 0 : 1;
}
