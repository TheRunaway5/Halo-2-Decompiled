#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_scale_service.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    Child child(s, target, target == 0xfd100 ? 0 : 4);
    if (target == 0xbc380) {
        if (child.k == 2) child.put(unit + 0x10e, 0xffd0, 2);
        if (child.k == 3) s.xmm[3] = _mm_set_ss(0.f);
        if (child.k == 4) s.xmm[2] = _mm_set_ss(-0.f);
        if (child.k == 5) s.gp[7] = other;
    }
    s.gp[0] = child.ret;
    child.finish();
}

void required_owner(SourcePhysicsContactMemory &m, const SourcePhysicsContactRuntimeCall &call,
                    SourcePhysicsContactRuntimeAbi &abi, const SourcePhysicsContactRecordObserver &observe) {
    if (call.instruction != 0xb9757 || call.target != 0xbf050 || call.tail)
        throw std::runtime_error("Unexpected scale owner");
    auto &sp = abi.gp[4];
    log_call(mix(call.instruction, r(m, sp + 4)));
    w(m, observe, r(m, sp), scratch, 4, call.target);
    if (policy % 32 == 20) throw std::runtime_error("Scale notification interrupted");
    abi.gp[0] = call.target;
    sp += 8;
}

#include "scale_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_fa820[]{0xfa8aa};
    if (pc == 0xfa820 && n < std::size(sites_fa820)) return sites_fa820[n];
    constexpr Word sites_fd100[]{0xfd189};
    if (pc == 0xfd100 && n < std::size(sites_fd100)) return sites_fd100[n];
    constexpr Word sites_b96b0[]{0xb970d, 0xb975c};
    if (pc == 0xb96b0 && n < std::size(sites_b96b0)) return sites_b96b0[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    g[0] = k == 12 ? none : unit_id;
    m.put(0x46a0d0, u(1.f));
    m.put(0x46a0cc, u(.25f));
    m.put(0x46a0e4, u(8.f));
    m.put(0x46a0e8, 0);
    m.put(0x474d10, k == 1 ? unit + 0x154 : input);
    m.put(0x51df54, globals);
    m.put(globals + 8, rng());
    for (Word i = 0; i < 12; i += 4) m.put(input + i, rng());
    m.put(unit + 4, rng());
    m.put(0x4f3218, map);
    m.put(map + 8, k & 1 ? 2 : 1);
    m.put(unit + 0x12c, k == 8, 1);
    const Word scale = k == 0 || k == 1 ? u(2.f) : k == 2 ? u(.125f) : k == 3 ? u(32.f) :
        k == 4 ? u(.25f) : k == 5 ? u(8.f) : k == 6 ? 0x7f800001 : special_float(fp_rng);
    m.put(tag + 0xc4, k & 1 ? scale : rng());
    m.put(tag + 0xc8, k & 1 ? rng() : scale);
    c.abi.xmm[3][0] = k < 6 || k == 20 || k == 31 ? u(2.f) : scale;
    m.put(unit + 0xa0, special_float(fp_rng));
    m.put(unit + 0x112, k == 1 ? none : 0, 2);
    m.put(unit + 0x10e, 0x202, 2);
    m.put(other + 0x10e, 0x202, 2);
    for (Word i = 0; i < 16; i += 4) m.put(unit + 0x212 + i, special_float(fp_rng));
    if (k == 11) m.denied_write = unit + 0x160;
    if (k == 13) m.drop(tag);
    if (k == 14) m.drop(input);
    if (k == 15) m.drop(rows);
    if (k == 16) m.drop(0x46a0d0);
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0xfa820, owner_fa820::original::run_fa820, owner_fa820::candidate::run_fa820, fixture, trace_target);
    run.compare(0xfd100, owner_fd100::original::run_fd100, owner_fd100::candidate::run_fd100, fixture, trace_target);
    run.compare(0xb96b0, owner_b96b0::original::run_b96b0, owner_b96b0::candidate::run_b96b0, fixture, trace_target, required_owner);
    return report(4, run.reference) ? 0 : 1;
}
