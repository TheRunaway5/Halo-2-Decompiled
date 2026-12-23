#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_cinematic_channels_service.hpp"

using namespace update_service_harness;
namespace {
template<auto Body>
decltype(auto) with_speech_symbols(WorldState &s) {
    SourceUnitSpeechChannelSymbolsTu15 symbols(s.memory, policy % 2 != 0, [](Word code) -> std::string {
        if (code == 0x08000149) return "phonemes";
        if (code == 0x0c00025b) return "mouth_closed";
        throw std::runtime_error("Unknown channel symbol");
    });
    return Body(s);
}
void action_child(WorldState &s, Word target) {
    Child child(s, target, 8);
    if (target != 0x1e5360) throw std::runtime_error("Unexpected cinematic child");
    child.put(child.arg(1), child.arg(2) ^ s.gp[2]);
    if (child.ret == 0x1102ff) {
        if (child.k == 5) child.put(unit + 0x568, owner_id);
        if (child.k == 6) child.put(0x4f0414, 0);
    }
    child.finish();
}

#include "cinematic_channels_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_1102a0[]{0x1102ff, 0x11032a};
    if (pc == 0x1102a0 && n < std::size(sites_1102a0)) return sites_1102a0[n];
    constexpr Word sites_111000[]{0x111072};
    if (pc == 0x111000 && n < std::size(sites_111000)) return sites_111000[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    g[0] = unit_id;
    const Word state = k == 4 ? unit - 0x100 : k == 8 ? unit + 0xc80 : unit + 0x680;
    m.put(unit + 0x33e, state - unit, 2);
    m.put(unit + 0x12a, 0x500, 2); m.put(unit + 0x568, other_id);
    m.put(0x46a0d0, k == 9 ? rng() : u(1.f));
    m.put(0x474c24, rng(), 2);
    constexpr Word values[]{0x0a000066, 0x0f00067f, 0x09000008, 0x09000009, 0x0900000a,
                            0x7fffffff, 0x80000000, 0x09000007, 0x0a000065};
    m.put(state + 164, k < std::size(values) ? values[k] : rng());
    m.put(state + 256, rng());
    if (pc == 0x11e5c0) {
        g[0] = output; g[1] = k & 1 ? none : k == 6 ? 0xffff0001 : 1;
        m.put(0x4ecc18, globals);
        m.put(globals + 48, map); m.put(map + 8, rng(), 2); m.put(output, 0);
        if (k == 10) m.drop(map);
    }
    if (k == 10) m.drop(unit);
    if (k == 11) m.denied_write = state + 224;
    if (k == 12) m.denied_write = state + 48;
    if (k == 13) m.drop(tag_table);
    if (k == 14) m.drop(0x46a0d0);
    if (k == 15) m.denied_write = state + 128;
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x111720, owner_111720::original::run_111720, owner_111720::candidate::run_111720, fixture, trace_target);
    run.compare(0x1102a0, with_speech_symbols<owner_1102a0::original::run_1102a0>,
                with_speech_symbols<owner_1102a0::candidate::run_1102a0>, fixture, trace_target);
    run.compare(0x111000, owner_111000::original::run_111000, owner_111000::candidate::run_111000, fixture, trace_target);
    run.compare(0x115f50, owner_115f50::original::run_115f50, owner_115f50::candidate::run_115f50, fixture, trace_target);
    run.compare(0x11e5c0, owner_11e5c0::original::run_11e5c0, owner_11e5c0::candidate::run_11e5c0, fixture, trace_target);
    run.compare(0x1136a0, owner_1136a0::original::run_1136a0, owner_1136a0::candidate::run_1136a0, fixture, trace_target);
    return report(3, run.reference) ? 0 : 1;
}
