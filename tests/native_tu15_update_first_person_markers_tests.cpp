#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_first_person_markers.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    const Word cleanup = target == 0x158290 || target == 0x11e060 ? 0 : target == 0x1e1360 ? 32 : 4;
    Child child(s, target, cleanup);
    const auto k = child.k;
    switch (target) {
    case 0xbcdf0: s.gp[0] = k == 7 ? 0 : unit; break;
    case 0x169112: s.gp[0] = k == 8 ? none : k % 4; break;
    case 0x158290: s.gp[0] = k == 9; break;
    case 0x16945e: s.gp[0] = k == 10 ? none : k % 2; break;
    case 0x11e060: s.gp[0] = k == 11 ? 0 : row; break;
    case 0x1e1360:
        s.gp[0] = k == 16 ? 0xbeef8000 : k == 17 ? 0xffff : k == 18 ? 0 : 1 + k % 3;
        child.put(child.arg(7), s.gp[0]);
        break;
    case 0x145560: child.put(child.arg(1), s.gp[1]); break;
    default: throw std::logic_error("Unexpected first-person marker child");
    }
    child.finish();
}

void dispatch(WorldState &s, Word target, Word pc, bool tail) {
    if (tail || !((target == 0xbcdf0 && pc == 0x16919d) || (target == 0x1e1360 && pc == 0x1692ab)))
        throw std::logic_error("Unexpected first-person marker dispatch");
    log_call(pc);
    action_child(s, target);
}

#include "first_person_markers.inc"

Word trace_target(Word, Word n) {
    constexpr Word returns[]{0x1691a2, 0x1691b6, 0x1691c6, 0x1691d8, 0x169224, 0x1692b0, 0x1692cf};
    return n < std::size(returns) ? returns[n] : 0;
}

Case fixture(Word, unsigned n, std::mt19937 &rng, std::mt19937_64 &) {
    auto c = initial(n, rng);
    auto &m = c.memory;
    const Word sp = c.abi.gp[4], k = n % 32;
    const Word users = 0x24002000u + (n & 3), view = users + k % 4 * 0x20cc;
    const Word slot = view + 12 + k % 2 * 0x1010;
    const Word variant = k % 4;
    const bool hands = k == 15 || (k >= 19 && k < 25);
    m.put(sp + 8, hands ? 0xa0000b6u : 0x1234);
    m.put(sp + 12, k == 25 ? sp - 8 : output);
    m.put(sp + 16, k == 26 ? 0x8fff : 3);
    m.put(0x4f6498, users);
    m.put(view + 8, variant);
    m.put(slot, k == 12 || k == 20 ? 0 : 6, 1);
    m.put(slot + 0xf4, rng());
    m.put(slot + 0xf8, rng());
    m.put(0x4ecc1c, globals);
    m.put(globals + 0x13c, map);
    m.put(map + variant * 0xbc + 4, k == 21 ? none : unit_id);
    m.put(row + 4, k == 13 ? none : other_id);
    m.put(row + 12, k == 14 ? none : owner_id);
    for (Word i = 0; i < 0x200; i += 4) m.put(output + i, rng());
    if (k == 22) m.drop(globals);
    if (k == 23) m.drop(map);
    if (k == 24) m.drop(slot);
    if (k == 27) m.drop(unit);
    if (k == 28) m.drop(sp);
    if (k == 29) m.drop(output);
    if (k == 30) m.drop(row);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x16918f, owner_16918f::original::run_16918f,
                owner_16918f::candidate::run_16918f, fixture, trace_target);
    return report(7, run.reference) ? 0 : 1;
}
