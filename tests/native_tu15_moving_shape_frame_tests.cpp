#include "native_tu15_observed_frame_cases.hpp"
#include "physics/runtime/native_tu15_moving_shape_frame.hpp"

namespace {
using namespace frame_misc_harness;
using Word = std::uint32_t;
constexpr Word stack = 0x60080200, agent = 0x61000000, settings = 0x62000000, timer = 0x63000000;
constexpr Word left = 0x64000000, right = 0x65000000, response = 0x66000000;

// These boundaries test the caller independently of its shape and cache
// implementations. A callee can change the velocity or the output owner.
void dispatch(WorldState &s, Word target, Word pc, bool tail) {
    if (tail) throw std::runtime_error("Unexpected tail");
    const Word count = target == 0x2e4550 ? 2 : target == 0x309060 || target == 0x309150 ? 3 :
                       target == 0x2f8b60 ? 4 : target == 0x283380 ? 1 : 0;
    const auto sp = s.gp[4];
    auto h = mix(entry_hash(s, target), pc);
    for (Word i = 0; i <= count; ++i) h = mix(h, r(s.memory, sp + i * 4, 4));
    log_call(h);
    if (policy & 0x80000000u) throw std::runtime_error("Interrupted moving shape child");
    auto put = [&](Word address, Word value) { w(s.memory, s.observe, target, address, 4, value); };
    switch (target) {
    case 0x7000:
    case 0x7010:
        s.gp[0] = pc == 0x2e55ff ? (policy & 4u ? 5 : 1) : (policy & (target == 0x7000 ? 1u : 2u) ? 0x17 : 5);
        break;
    case 0x283380:
        s.gp[0] = policy & 8u ? 0x100 : 0xffffff01u;
        if (policy & 16u) {
            const auto owner = r(s.memory, sp + 4, 4);
            put(r(s.memory, owner + 0x3c, 4) + 0x40, u(0.25f));
        }
        break;
    case 0x2e4550:
        for (Word k = 0; k < 64; k += 4) put(s.gp[1] + k, k + policy);
        break;
    case 0x309060:
    case 0x309150:
        put(s.gp[1], target);
        break;
    case 0x2f8b60:
        if (policy & 32u) put(settings + 12, response + 4);
        break;
    default: throw std::runtime_error("Moving shape reached an unexpected child");
    }
    s.pop();
    if (target != 0x283380) s.gp[4] += count * 4;
}

void run_309150(WorldState& s) { dispatch(s, 0x309150, 0x2e5619, false); }
void run_2f8b60(WorldState& s) { dispatch(s, 0x2f8b60, 0x2e5650, false); }
#include "observed.inc"

Word moving_case(Case &c, std::mt19937 &rng, Word n) {
    const Word base = stack + (n % 4) * 4;
    random_abi(rng, c, base);
    c.full_observation = true;
    c.policy = n >= 128 && n % 19 == 0 ? 0x80000000u : n & 63;
    auto &m = c.memory;
    c.abi.gp[1] = agent;
    m.put(base, rng());
    m.put(base + 4, left);
    m.put(base + 8, right);
    m.put(base + 12, settings);
    m.put(base + 16, response + 16);
    m.put(settings + 12, response);
    // Both inputs to 2E5473 carry different NaNs. A swapped multiply
    // returns the wrong payload even though both results classify as NaN.
    m.put(settings + 16, n == 3 ? 0xffacc21fu : n < 128 ? u(.125f) : Word(rng()));
    m.put(response, rng());
    m.put(response + 4, rng());
    m.put(agent + 0xf0, n % 5);
    m.put(0x48c974, timer);
    m.put(0x48c978, timer + 12 * (n % 3));
    m.put(timer, rng());
    if (n < 128 || n % 13)
        c.timestamp_counter = [n] { log_call(n); return 0xa1234567abcdef00ull + n; };
    for (const Word body : {left, right}) {
        const Word shape = body + 0x100, transform = body + 0x200;
        const Word depth = (n + unsigned(body == left)) % 3;
        m.put(body, shape); m.put(body + 8, transform);
        for (Word j = 0; j <= depth; ++j) {
            const auto row = body + j * 0x40;
            m.put(row + 12, j == depth ? 0 : row + 0x40);
            m.put(row + 0x20, body + 0x400);
        }
        m.put(shape, body + 0x300);
        m.put(body + 0x314, body == left ? 0x7000 : 0x7010);
        m.put(body + 0x43c, body + 0x500);
        for (Word i = 0; i < 12; ++i)
            m.put(transform + 0x20 + i * 4, n < 128 ? u(float(i + 1) / 7) : Word(rng()));
        if (n == 3) m.put(transform + 0x20, 0x7fdd6c40u);
        for (Word i = 0; i < 4; ++i)
            m.put(body + 0x540 + i * 4, n < 128 ? u(float(i + 1)) : Word(rng()));
        constexpr Word limits[]{0x40800000, 0x41600000, 0x7fc12345, 0x3f800000, 0x7f800000};
        m.put(shape + 0x20, limits[(n + unsigned(body == right)) % 5]);
    }
    return n % 3 == 0 ? response : n % 3 == 1 ? right : settings;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 2) return 1;
    Totals totals;
    const auto sites = exercise_observed(std::stoul(argv[1]), totals, false,
        run_2e5320, moving_frame, moving_case, 0x2e5320);
    std::printf("{\"compared\":%llu,\"sites\":%u,\"faults\":%llu,\"stores\":%llu,\"children\":%llu}\n",
                (unsigned long long)totals.compared, sites, (unsigned long long)totals.faults,
                (unsigned long long)totals.stores, (unsigned long long)totals.children);
}
