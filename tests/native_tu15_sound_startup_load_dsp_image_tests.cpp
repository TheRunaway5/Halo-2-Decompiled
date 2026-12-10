// Validate native TU1.5 sound startup DSP image loader (1972C0).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_startup_load_dsp_image.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_startup_load_dsp_image_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("unexpected tail");
    const auto hash = entry_hash(s, target);
    log_call(hash);
    std::mt19937_64 random(hash);
    if (target == 0x2df851u && site == 0x1972d0u) {
        s.gp[0] = (policy == 2u) ? 0u : 0x30001000u;
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u; // stdcall ret 4 + ret addr
        return;
    }
    if (target == 0x166a80u && site == 0x197314u) {
        if (policy == 4u) throw std::runtime_error("alloc log fault");
        const std::uint32_t delta = r(s.memory, s.gp[0], 4);
        w(s.memory, s.observe, target, kScratch, 4, delta ^ std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u;
        return;
    }
    if (target == 0x38594du && site == 0x197364u) {
        const std::uint32_t d0 = r(s.memory, r(s.memory, s.gp[4] + 8u, 4), 4);
        w(s.memory, s.observe, target, kScratch + 4u, 4, d0 ^ std::uint32_t(hash));
        s.gp[0] = (policy == 3u) ? 0x80004005u : 0u;
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 20u; // stdcall ret 16 + ret addr
        return;
    }
    if (target == 0x2df86cu && site == 0x197376u) {
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u;
        return;
    }
    if (target == 0x3856c6u) {
        if (policy == 5u && site == 0x1973a6u) throw std::runtime_error("query fault");
        const std::uint32_t acc = r(s.memory, kScratch + 8u, 4);
        w(s.memory, s.observe, target, kScratch + 8u, 4, acc ^ site ^ std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 24u; // stdcall ret 20 + ret addr
        return;
    }
    throw std::runtime_error("unexpected dispatch");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    constexpr std::uint32_t arena_base = 0x30020000u;

    for (std::uint32_t at = stack - 0x80u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x1973e0u);
    m.put(stack + 4u, 0x40001000u);

    for (std::uint32_t at = arena_base; at < arena_base + 0x200u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(0x51db00u, arena_base);
    m.put(0x51db04u, pick(0x40u));
    m.put(0x51df90u, 0u);
    m.put(kScratch, std::uint32_t(rng()));
    m.put(kScratch + 4u, std::uint32_t(rng()));
    m.put(kScratch + 8u, std::uint32_t(rng()));

    if (shape == 6u) m.drop(0x51db00u);
    else if (shape == 7u) m.drop(arena_base);

    random_abi(rng, c, stack);
    if (shape == 0u) c.policy = 2u;      // section_missing
    else if (shape == 1u) c.policy = 3u; // download_failed
    else if (shape == 4u) c.policy = 4u; // fault in 166a80
    else if (shape == 5u) c.policy = 5u; // fault in 3856c6
    else c.policy = 0u;                  // loaded_and_queried
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1972c0(v); }, route);
}
void reference(WorldState &s) { original::run_1972c0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_STARTUP_LOAD_DSP_IMAGE");
    std::mt19937 rng(0x1972c0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
