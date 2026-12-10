// Validate native TU1.5 object-type broadcast (BD8B0) against both unit copies
// (physics_live_support and source_combat_action). Stubs BCEE0 (dispatched, RET 4)
// and 10DFA0 (direct, RET 4, EBX handle + stack arg), covering empty lists,
// multi-object iteration, policy-injected register/stack drift, and faults.
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/runtime/native_tu15_object_type_broadcast.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_object_type_broadcast_detail;

namespace {
constexpr std::uint32_t scratch = 0x10600000u;
unsigned remaining_objects = 0;

void stub_bcee0(WorldState &s) {
    std::uint64_t h = entry_hash(s, 0xbcee0u);
    const auto iter = r(s.memory, s.gp[4] + 4u);
    h = mix(h, iter);
    h = mix(h, r(s.memory, iter));
    h = mix(h, r(s.memory, iter + 4u, 1));
    h = mix(h, r(s.memory, iter + 6u, 2));
    h = mix(h, r(s.memory, iter + 8u));
    h = mix(h, r(s.memory, iter + 12u));
    h = mix(h, remaining_objects);
    log_call(h);

    std::mt19937_64 rng(h);
    std::uint32_t answer = 0u;
    if (remaining_objects > 0u) {
        --remaining_objects;
        const auto handle = 0x80000000u | std::uint32_t(rng() & 0x7fffffffu);
        w(s.memory, s.observe, 0xbcee1u, iter + 8u, 4, handle);
        answer = 0x10100000u + std::uint32_t(rng() % 0x1000u) * 4u;
    }
    w(s.memory, s.observe, 0xbcee2u, scratch + std::uint32_t(rng() % 64u) * 4u, 4, std::uint32_t(rng()));
    s.gp[0] = answer;
    s.gp[1] = std::uint32_t(rng());
    s.gp[2] = std::uint32_t(rng());
    if ((policy & 2u) && rng() % 5 == 0) {
        // Occasionally clobber EBX to equal answer (testing CMP EAX, EBX vs CMP EAX, 0).
        s.gp[3] = (rng() % 2 == 0) ? answer : std::uint32_t(rng());
    }
    if ((policy & 2u) && rng() % 7 == 0) s.gp[6] = std::uint32_t(rng());
    s.flags.load(std::uint32_t(rng()) & 0x8d5u);
    if (policy & 1u) _mm_setcsr(_mm_getcsr() | std::uint32_t(rng() % 64u));
    std::uint32_t cleanup = 0u;
    if ((policy & 2u) && rng() % 19 == 0) cleanup = 4u * std::uint32_t(rng() % 3u);
    s.gp[4] += 8u + cleanup;
}

void stub_10dfa0(WorldState &s) {
    std::uint64_t h = entry_hash(s, 0x10dfa0u);
    h = mix(h, s.gp[3]);
    h = mix(h, r(s.memory, s.gp[4] + 4u));
    log_call(h);

    std::mt19937_64 rng(h);
    w(s.memory, s.observe, 0x10dfa1u, scratch + std::uint32_t(rng() % 64u) * 4u, 4, std::uint32_t(rng()));
    s.gp[0] = std::uint32_t(rng());
    s.gp[1] = std::uint32_t(rng());
    s.gp[2] = std::uint32_t(rng());
    if ((policy & 2u) && rng() % 7 == 0) s.gp[6] = std::uint32_t(rng());
    s.flags.load(std::uint32_t(rng()) & 0x8d5u);
    if (policy & 1u) _mm_setcsr(_mm_getcsr() | std::uint32_t(rng() % 64u));
    std::uint32_t cleanup = 0u;
    if ((policy & 2u) && rng() % 19 == 0) cleanup = 4u * std::uint32_t(rng() % 3u);
    s.gp[4] += 8u + cleanup;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_10dfa0(WorldState &s) { stub_10dfa0(s); }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    if (target == 0xbcee0u) stub_bcee0(s);
    else throw std::runtime_error("Unbound object type broadcast dispatch target");
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
unsigned case_objects = 0;

Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto shape = index % 12u;
    const auto stack = 0x20020000u + std::uint32_t(rng() % 16u) * 4u;
    for (auto at = stack - 0x60u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    for (auto at = scratch; at < scratch + 0x100u; at += 4u)
        m.put(at, std::uint32_t(rng()));

    m.put(stack, 0x0bd000u + std::uint32_t(rng() % 0x100u));
    m.put(stack + 4u, std::uint32_t(rng()));
    random_abi(rng, c, stack);

    if (shape < 3u) case_objects = 0u;
    else if (shape < 6u) case_objects = 1u;
    else if (shape < 10u) case_objects = 2u + unsigned(rng() % 4u);
    else {
        case_objects = 2u;
        if (shape == 10u) m.drop(stack);
        else m.drop(scratch);
    }
    return c;
}

bool native(WorldState &s) {
    remaining_objects = case_objects;
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_bd8b0(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site) { original::dispatch(v, target, site, false); },
        [](auto &v) { original::run_10dfa0(v); });
}

void reference(WorldState &s) {
    remaining_objects = case_objects;
    original::run_bd8b0(s);
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_OBJECT_TYPE_BROADCAST");
    std::mt19937 rng(0xbd8b0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const auto c = author(rng, n);
        if (!compare(n, c, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 4u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
