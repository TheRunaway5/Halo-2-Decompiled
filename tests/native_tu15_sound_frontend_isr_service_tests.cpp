// Validate native TU1.5 sound frontend hardware ISR service (3892D0).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_frontend_isr_service.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_frontend_isr_service_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
constexpr std::uint32_t kDpcFn = 0x0041b999u;

void poll_notify_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x3891b3u);
    log_call(hash);
    if (policy == 2u) throw std::runtime_error("poll notify fault");
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x3891b3u, kScratch, 4, acc ^ s.gp[1] ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("unexpected tail");
    const auto hash = entry_hash(s, target);
    log_call(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    std::mt19937_64 random(hash);
    if (target == 0x388a1du && site == 0x3892ffu) {
        if (policy == 3u) throw std::runtime_error("dma service fault");
        w(s.memory, s.observe, target, kScratch, 4, acc ^ s.gp[1] ^ std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    if (target == kDpcFn && site == 0x389314u) {
        if (policy == 4u) throw std::runtime_error("dpc queue fault");
        const std::uint32_t a0 = r(s.memory, s.gp[4] + 4u, 4);
        const std::uint32_t a1 = r(s.memory, s.gp[4] + 8u, 4);
        const std::uint32_t a2 = r(s.memory, s.gp[4] + 12u, 4);
        w(s.memory, s.observe, target, kScratch, 4, acc ^ a0 ^ a1 ^ a2 ^ std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 16u; // ret 12
        return;
    }
    throw std::runtime_error("unexpected dispatch");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static std::uint32_t selected(std::uint32_t p, halo2::SourcePhysicsContactImage) { return p; }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
static void run_3891b3(WorldState &s) { poll_notify_stub(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 10u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t ctx = 0x20020000u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x10u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x389330u);

    std::uint32_t irq = 0u;
    if (shape == 0u) irq = (std::uint32_t(rng()) & ~1u);
    else if (shape == 1u) irq = 0x1u;
    else if (shape == 2u) irq = 0x11u;
    else if (shape == 3u) irq = 0x09u;
    else if (shape == 4u) irq = 0x41u;
    else irq = 0x59u; // all three bits set

    m.put(0xfe801000u, irq);
    m.put(ctx + 0x4b8u, std::uint32_t(rng()));
    m.put(0x41b7c4u, kDpcFn);
    m.put(kScratch, std::uint32_t(rng()));

    if (shape == 8u) m.drop(0xfe801000u);
    else if (shape == 9u) m.drop(ctx + 0x4b8u);

    random_abi(rng, c, stack);
    c.abi.gp[1] = ctx;
    if (shape == 5u) c.policy = 2u;
    else if (shape == 6u) c.policy = 3u;
    else if (shape == 7u) c.policy = 4u;
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_3892d0(v); },
        route,
        [](auto &v) { poll_notify_stub(v); });
}
void reference(WorldState &s) { original::run_3892d0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_FRONTEND_ISR_SERVICE");
    std::mt19937 rng(0x3892d0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 5u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
