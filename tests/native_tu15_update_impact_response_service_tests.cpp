#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_impact_response_service.hpp"
#include "rendering/effects/source_effect_compiled_symbols_tu15.cpp"

using namespace update_service_harness;
// Record the observer edges around the required owner, including an
// exception on either edge. No game listener is registered by the fixture.
namespace halo2 {
std::optional<SourceProjectileContactCapture> source_begin_projectile_contact_effect_tu15(
    SourcePhysicsContactMemory &, Word frame, Word stack, Word site) {
    log_call(mix(mix(site, frame), stack));
    if (policy % 32 == 19) throw std::runtime_error("Contact capture interrupted");
    if (policy % 32 == 12) return {};
    return SourceProjectileContactCapture{.effect = stack};
}
void source_complete_projectile_contact_effect_tu15(
    SourcePhysicsContactMemory &, const SourceProjectileContactCapture &capture, Word instance) {
    log_call(mix(capture.effect, instance));
    if (policy % 32 == 20) throw std::runtime_error("Contact publication interrupted");
}
}
namespace {
Memory mcc_namespace;
std::string compiled_name(Word id) {
    struct Name { Word original, mcc; const char *text; };
    static constexpr Name strings[]{
#include "ui/mcc_frontend_string_ids.inc"
    };
    for (const auto &row : strings) if (row.mcc == id) return row.text;
    throw std::logic_error("Missing compiled string");
}

void action_child(WorldState &s, Word target) {
    const Word bytes = target == 0x102740 || target == 0xb8050 ? 24 :
        target == 0x179230 || target == 0x18cdd0 ? 4 : target == 0x18b1d0 ? 48 : 0;
    Child child(s, target, bytes);
    switch (target) {
    case 0x11e600:
        child.put(s.gp[6], unit_id); child.put(s.gp[6] + 4, owner_id);
        break;
    case 0x102740: {
        const Word slots[]{s.gp[6], s.gp[7], child.arg(6), child.arg(5), s.gp[1], s.gp[2]};
        for (Word i = 0; i < 6; ++i)
            child.put(slots[i], child.k == 6 || child.k == 7 && i != 4 || child.k == 8 && i >= 3 ? none : other_id + i);
        break;
    }
    case 0x179230: child.put(s.gp[0], child.arg(1)); break;
    case 0x18bbc0: s.gp[0] = 17; break;
    case 0x18cdd0: log_call(r(s.memory, s.gp[0] + 12)); break;
    case 0x18b1d0: child.put(child.arg(7), other_id); break;
    case 0xbbe00: case 0xbbff0: child.put(s.gp[6], target); break;
    case 0xb8050: log_call(r(s.memory, child.arg(5))); break;
    }
    child.finish();
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    log_call(mix(site, target | Word(tail) << 31));
    action_child(s, target);
}

void required_owner(SourcePhysicsContactMemory &m, const SourcePhysicsContactRuntimeCall &call,
                    SourcePhysicsContactRuntimeAbi &abi, const SourcePhysicsContactRecordObserver &observe) {
    if ((call.instruction != 0x101db8 && call.instruction != 0x101fd1) || call.target != 0x178e30 || call.tail)
        throw std::runtime_error("Unexpected effect call");
    auto &sp = abi.gp[4];
    const Word request = r(m, sp + 4);
    auto hash = mix(call.instruction, request);
    for (Word i = 0; i < 96; i += 4) hash = mix(hash, r(m, request + i));
    log_call(hash);
    w(m, observe, r(m, sp), scratch, 4, call.target);
    if (policy % 32 == 21) throw std::runtime_error("Effect allocation interrupted");
    abi.gp[0] = policy % 32 == 22 ? none : owner_id;
    sp += 8;
}

#include "impact_response_service.inc"

template<auto Function>
auto with_symbols(WorldState &s) {
    std::optional<SourceEffectCompiledSymbolsTu15> lease;
    if (policy % 2) lease.emplace(s.memory, mcc_namespace);
    return Function(s);
}

Word trace_target(Word pc, Word n) {
    constexpr Word sites_101bc0[]{0x101dbd};
    if (pc == 0x101bc0 && n < std::size(sites_101bc0)) return sites_101bc0[n];
    constexpr Word sites_101ea0[]{0x101ecf, 0x101f08, 0x101f36, 0x101fd6, 0x102025, 0x1020b8};
    if (pc == 0x101ea0 && n < std::size(sites_101ea0)) return sites_101ea0[n];
    constexpr Word sites_102740[]{0x10277e};
    if (pc == 0x102740 && n < std::size(sites_102740)) return sites_102740[n];
    constexpr Word sites_b2710[]{0xb2785, 0xb2794, 0xb27df};
    if (pc == 0xb2710 && n < std::size(sites_b2710)) return sites_b2710[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    c.abi.eflags &= ~1024u;
    if (k == 11 && pc != 0x101ea0) c.abi.eflags |= 1024u;
    m.put(0x46a0d0, u(1.f));
    m.put(0x474d1c, input); m.put(0x474d10, input + 16);
    m.put(0x474d04, input + 32);
    for (Word i = 0; i < 48; i += 4) m.put(input + i, special_float(fp_rng));
    m.put(output, 0);
    if (pc == 0x101bc0) {
        g[0] = k == 8 ? sp - 124 : input; g[1] = input + 16; g[2] = unit_id;
        g[6] = k % 3 ? input + 32 : 0;
        m.put(sp + 4, k % 3 == 1); m.put(sp + 8, k % 3 == 2);
        m.put(tag + 0x114, unit_id); m.put(tag + 0xf4, other_id); m.put(tag + 0xfc, owner_id);
    } else if (pc == 0x101ea0) {
        g[0] = unit_id; g[5] = unit;
        m.put(sp, 0x1019cd); m.put(sp + 4, input); m.put(sp + 8, input + 16);
        m.put(sp + 12, k == 9 ? 0 : input + 32);
        m.put(sp + 16, 4); m.put(sp + 20, unit + 0x134);
    } else if (pc == 0x102740) {
        g[1] = output + 4; g[2] = output + 8; g[6] = k == 2 ? 0 : output + 12; g[7] = output + 16;
        m.put(sp + 4, input); m.put(sp + 8, tag); m.put(sp + 20, output); m.put(sp + 24, output + 20);
        m.put(tag + 88, k % 3 == 0 ? other_id : none);
        m.put(0x48a0b0, 8, 2);
    } else {
        g[3] = k % 2 ? 4 : 0;
        m.put(0x4f3218, globals); m.put(globals + 12, k < 3 || k >= 12 ? 5 : k, 1);
        m.put(unit + 0xd4, k == 12 ? none : 1);
        m.put(0x4db64c, rng()); m.put(sp + 8, input); m.put(sp + 12, input + 16);
    }
    if (k == 15) m.drop(input);
    if (k == 16) m.drop(0x46a0d0);
    if (k == 17) m.drop(0x474d04);
    if (k == 18) m.denied_write = sp - 72;
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    const SourceEffectCompiledSymbolsTu15 symbols_for_mcc(mcc_namespace, true, compiled_name);
    run.compare(0x101bc0, with_symbols<owner_101bc0::original::run_101bc0>,
                with_symbols<owner_101bc0::candidate::run_101bc0>, fixture, trace_target, required_owner);
    run.compare(0x101ea0, owner_101ea0::original::run_101ea0, owner_101ea0::candidate::run_101ea0, fixture, trace_target, required_owner);
    run.compare(0x102740, owner_102740::original::run_102740, owner_102740::candidate::run_102740, fixture, trace_target);
    run.compare(0xb2710, owner_b2710::original::run_b2710, owner_b2710::candidate::run_b2710, fixture, trace_target);
    return report(11, run.reference) ? 0 : 1;
}
