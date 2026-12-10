// Validate native TU1.5 sound frontend hardware notification poll (3891B3).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_frontend_poll_notify.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_frontend_poll_notify_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void event_dispatch_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x389132u);
    log_call(hash);
    if (policy == 2u) throw std::runtime_error("event dispatch fault");
    const std::uint32_t a0 = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t a1 = r(s.memory, s.gp[4] + 8u, 4);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x389132u, kScratch, 4, acc ^ s.gp[1] ^ a0 ^ a1 ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 12u; // ret 8
}

void ack_channel_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x38e5abu);
    log_call(hash);
    if (policy == 3u) throw std::runtime_error("ack channel fault");
    const std::uint32_t ch = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x38e5abu, kScratch, 4, acc ^ s.gp[1] ^ ch ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u; // ret 4
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static std::uint32_t selected(std::uint32_t p, halo2::SourcePhysicsContactImage) { return p; }
static void run_389132(WorldState &s) { event_dispatch_stub(s); }
static void run_38e5ab(WorldState &s) { ack_channel_stub(s); }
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

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x10u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x389200u);

    m.put(0xfe801100u, (shape == 0u) ? (std::uint32_t(rng()) & ~0xf00u) : (std::uint32_t(rng()) | 0xf00u));
    m.put(0xfe801300u, std::uint32_t(rng()));
    m.put(0xfe801304u, std::uint32_t(rng()));
    m.put(kScratch, std::uint32_t(rng()));

    if (shape == 4u) m.drop(0xfe801100u);
    else if (shape == 5u) m.drop(0xfe801300u);

    random_abi(rng, c, stack);
    c.abi.gp[1] = 0x20020000u;
    c.policy = (shape == 2u) ? 2u : ((shape == 3u) ? 3u : 0u);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_3891b3(v); },
        [](auto &v) { event_dispatch_stub(v); },
        [](auto &v) { ack_channel_stub(v); });
}
void reference(WorldState &s) { original::run_3891b3(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_FRONTEND_POLL_NOTIFY");
    std::mt19937 rng(0x3891b3u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
