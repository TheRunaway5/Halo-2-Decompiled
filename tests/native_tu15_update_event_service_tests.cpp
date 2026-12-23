#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_event_service.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    if (target != 0x22e000) throw std::runtime_error("Unexpected index child");
    Child child(s, target, 16);
    auto eq = [&](Word a, Word b) { return std::uint16_t(child.arg(a)) == std::uint16_t(child.arg(b)); };
    s.set(0, (eq(1, 3) && eq(2, 4)) || (eq(1, 4) && eq(2, 3)), 1);
    child.finish();
}

#include "event_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_22e040[]{0x22e0a7};
    if (pc == 0x22e040 && n < std::size(sites_22e040)) return sites_22e040[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    if (pc == 0x19b1d0) {
        const Word id = rng() % 45, player = rng() % 16, team = rng() % 8;
        const Word base = 0x47a388 + 16*id;
        const Word value = 0x51eef4 + 2*(437*player + id), combined = 0x522994 + 2*(45*team + id);
        g[0] = k % 7 == 1 ? none : player;
        g[1] = id;
        g[2] = k % 7 == 2 ? none : team;
        m.put(0x51dfa0, k != 3, 1);
        m.put(0x51dfa1, k == 4, 1);
        m.put(base, k == 21 ? 0xffff : 23, 2);
        m.put(base + 2, k == 22 ? 0 : 10000, 2);
        m.put(value, k % 3 ? rng() : 0x8000, 2);
        m.put(combined, k % 3 ? rng() : 2000, 2);
        constexpr Word deltas[]{0, 1, none, 0x7fffffff, 0x80000000, -200u, 35000};
        m.put(sp + 4, n % 2 ? rng() : deltas[(n / 2) % std::size(deltas)]);
        if (k == 23) m.denied_write = value;
        if (k == 24) m.denied_write = combined;
        if (k == 25) m.drop(base);
        if (k == 26) m.drop(value);
        if (k == 27) m.drop(combined);
    } else {
        const Word first = sp + (pc == 0x22e040 ? 8 : 4);
        const Word a = rng(), b = k == 8 ? a : rng();
        m.put(first, a);
        m.put(first + 4, b);
        m.put(first + 8, ((k & 2) ? a : b) ^ 0x12340000u);
        m.put(first + 12, ((k & 2) ? b : a) ^ (k % 5 == 1 ? 1u : 0x45670000u));
        if (pc == 0x22e040) {
            m.put(sp + 4, unit_id);
            m.put(sp + 24, tag);
            m.put(sp + 28, k == 4 ? other_tag : tag);
            m.put(sp + 32, k & 1, 1);
            m.put(sp + 36, (k & 1) ^ (k % 5 == 3), 1);
            m.put(sp + 40, owner);
            m.put(sp + 44, k == 2 ? other : owner);
            g[1] = other_id;
            g[2] = k == 10 ? none : k & 4 ? other_id : unit_id;
            g[7] = k == 12 ? none : k & 4 ? unit_id : other_id;
        }
    }
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x22e040, owner_22e040::original::run_22e040, owner_22e040::candidate::run_22e040, fixture, trace_target);
    run.compare(0x22e000, owner_22e000::original::run_22e000, owner_22e000::candidate::run_22e000, fixture, trace_target);
    run.compare(0x19b1d0, owner_19b1d0::original::run_19b1d0, owner_19b1d0::candidate::run_19b1d0, fixture, trace_target);
    return report(1, run.reference) ? 0 : 1;
}
