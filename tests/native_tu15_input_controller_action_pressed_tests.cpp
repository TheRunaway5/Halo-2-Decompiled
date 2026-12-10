// Validate native TU1.5 input controller action pressed query (14BB3C).
#include "native_tu15_frame_misc_harness.hpp"
#include "input/native_tu15_input_controller_action_pressed.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_input_controller_action_pressed_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void slot_clamp_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x193ed6u);
    log_call(hash);
    if (policy == 10u) throw std::runtime_error("slot clamp fault");
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x193ed6u, kScratch, 4, acc ^ s.gp[0] ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = (policy == 0u) ? 0xffffffffu : ((policy <= 3u) ? 4u : (s.gp[0] & 3u));
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}

void binding_active_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x149e96u);
    log_call(hash);
    if (policy == 11u) throw std::runtime_error("binding active fault");
    const std::uint32_t ptr = s.gp[0];
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x149e96u, kScratch, 4, acc ^ ptr ^ std::uint32_t(hash));
    bool active = false;
    if (policy == 4u && ptr >= 0x55c714u && ptr < 0x55c82cu) active = true;
    else if (policy == 5u && ptr >= 0x55c5fcu && ptr < 0x55c714u) active = true;
    else if (policy == 6u && ptr >= 0x55c4bcu && ptr < 0x55c5fcu) active = true;
    std::mt19937_64 random(hash);
    s.gp[0] = active ? 1u : 0u;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}

void button_pressed_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x23bc5bu);
    log_call(hash);
    if (policy == 12u) throw std::runtime_error("button pressed fault");
    const std::uint32_t btn = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x23bc5bu, kScratch, 4, acc ^ s.gp[1] ^ btn ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = (std::uint32_t(random()) & ~0xffu) | ((policy == 4u || policy == 5u || policy == 6u) ? 1u : 0u);
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u; // ret 4
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static void run_193ed6(WorldState &s) { slot_clamp_stub(s); }
static void run_149e96(WorldState &s) { binding_active_stub(s); }
static void run_23bc5b(WorldState &s) { button_pressed_stub(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 15u;
    const auto stack = 0x20010400u + pick(32u) * 4u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x14bc30u);
    m.put(stack + 4u, pick(4u));

    m.put(0x55c834u, (shape == 1u) ? 1u : 0u);
    m.put(0x55c838u, (shape == 0u) ? 1u : 0u);
    m.put(0x55ca40u, (shape == 2u) ? 1u : 0u);
    m.put(0x55ca44u, 0u);
    m.put(0x55c878u, (shape == 3u) ? 1u : 0u);
    m.put(0x55c87cu, 0u);
    m.put(kScratch, std::uint32_t(rng()));

    if (shape == 13u) m.drop(0x55c834u);
    else if (shape == 14u) m.drop(stack);

    random_abi(rng, c, stack);
    if (shape <= 6u) c.policy = shape;
    else if (shape == 7u) c.policy = 7u;  // slot misses -> retries fallback 4 -> none_active
    else if (shape == 8u) c.policy = 10u; // slot_clamp fault
    else if (shape == 9u) c.policy = 11u; // binding_active fault
    else if (shape == 10u) c.policy = 12u; // button_pressed fault (on slot_primary)
    else c.policy = 7u;
    if (shape == 10u) {
        m.put(0x55c834u, 1u);
        c.policy = 12u;
    }
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_14bb3c(v); },
        [](auto &v) { slot_clamp_stub(v); },
        [](auto &v) { binding_active_stub(v); },
        [](auto &v) { button_pressed_stub(v); });
}
void reference(WorldState &s) { original::run_14bb3c(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_INPUT_CONTROLLER_ACTION_PRESSED");
    std::mt19937 rng(0x14bb3cu + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 4u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
