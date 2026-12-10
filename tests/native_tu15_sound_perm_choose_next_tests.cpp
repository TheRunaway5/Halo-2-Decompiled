// Validate native TU1.5 sound permutation chooser (21FA80).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_perm_choose_next.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_perm_choose_next_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
constexpr std::uint32_t kNextRet = 0x10050004u;

void child_stub(WorldState &s, std::uint32_t target) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    std::mt19937_64 random(hash);
    std::uint32_t ret_pop = 0u;
    if (target == 0x21fde0u) {
        ret_pop = 8u;
        s.gp[0] = r(s.memory, kNextRet, 4);
        w(s.memory, s.observe, target, kScratch, 4, acc ^ s.gp[0] ^ std::uint32_t(hash));
    } else if (target == 0x21fd20u || target == 0x21fcc0u) {
        ret_pop = 12u;
        const std::uint32_t a0 = r(s.memory, s.gp[4] + 4u, 4);
        const std::uint32_t a1 = r(s.memory, s.gp[4] + 8u, 4);
        const std::uint32_t a2 = r(s.memory, s.gp[4] + 12u, 4);
        w(s.memory, s.observe, target, kScratch, 4, acc ^ a0 ^ a1 ^ a2 ^ std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random());
    } else if (target == 0x21fed0u) {
        ret_pop = 4u;
        s.gp[0] = std::uint32_t(random());
        w(s.memory, s.observe, target, kScratch, 4, acc ^ s.gp[2] ^ std::uint32_t(hash));
    } else if (target == 0x21fd80u || target == 0x21ff70u) {
        ret_pop = 8u;
        const std::uint32_t a0 = r(s.memory, s.gp[4] + 4u, 4);
        const std::uint32_t a1 = r(s.memory, s.gp[4] + 8u, 4);
        w(s.memory, s.observe, target, kScratch, 4, acc ^ a0 ^ a1 ^ std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random());
    } else if (target == 0x21fb20u) {
        ret_pop = 16u;
        const std::uint32_t mask_ptr = s.gp[6];
        const std::uint32_t cur = r(s.memory, mask_ptr, 4);
        w(s.memory, s.observe, target, mask_ptr, 4, cur ^ 0x5au);
        s.gp[0] = std::uint32_t(random()) & 0x1fu;
    } else {
        throw std::runtime_error("unexpected child target");
    }
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u + ret_pop;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static void run_21fde0(WorldState &s) { child_stub(s, 0x21fde0u); }
static void run_21fd20(WorldState &s) { child_stub(s, 0x21fd20u); }
static void run_21fcc0(WorldState &s) { child_stub(s, 0x21fcc0u); }
static void run_21fed0(WorldState &s) { child_stub(s, 0x21fed0u); }
static void run_21fd80(WorldState &s) { child_stub(s, 0x21fd80u); }
static void run_21fb20(WorldState &s) { child_stub(s, 0x21fb20u); }
static void run_21ff70(WorldState &s) { child_stub(s, 0x21ff70u); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 6u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x60u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));

    constexpr std::uint32_t sound_def = 0x10010000u;
    constexpr std::uint32_t gestalt = 0x10012000u;
    constexpr std::uint32_t pr_base = 0x10014000u;
    constexpr std::uint32_t rng_base = 0x10016000u;

    m.put(stack, 0x21fb19u);
    m.put(stack + 4u, std::uint32_t(std::int32_t((n & 1u) ? int(pick(8u)) : -2)));
    m.put(sound_def + 0x8u, std::uint16_t(4 + int(pick(16u))), 2);
    m.put(0x52d664u, gestalt);
    m.put(gestalt + 0x24u, pr_base);
    m.put(0x4f3cd8u, rng_base);
    m.put(kScratch, std::uint32_t(rng()));
    m.put(kNextRet, (shape == 0u || shape == 2u) ? (pick(32u)) : 0xffffffffu);

    if (shape >= 3u) {
        const std::uint32_t drops[]{sound_def, 0x52d664u, 0x4f3cd8u};
        m.drop(drops[shape - 3u]);
    }

    random_abi(rng, c, stack);
    c.abi.gp[7] = sound_def;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_21fa80(v); },
        [](auto &v, std::uint32_t t) { child_stub(v, t); });
}
void reference(WorldState &s) { original::run_21fa80(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_PERM_CHOOSE_NEXT");
    std::mt19937 rng(0x21fa80u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 1u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
