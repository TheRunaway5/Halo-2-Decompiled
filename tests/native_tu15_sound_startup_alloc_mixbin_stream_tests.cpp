// Validate native TU1.5 sound startup mixbin stream allocator (2275A0).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_startup_alloc_mixbin_stream.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_startup_alloc_mixbin_stream_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("unexpected tail");
    const auto hash = entry_hash(s, target);
    log_call(hash);
    std::mt19937_64 random(hash);
    const auto clobber = [&](std::uint32_t pop_bytes, std::uint32_t ret_eax) {
        s.gp[0] = ret_eax;
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += pop_bytes;
    };
    if (target == 0x38759eu && site == 0x227631u) {
        if (policy == 5u) throw std::runtime_error("create pri fault");
        const std::uint32_t out_ptr = r(s.memory, s.gp[4] + 12u, 4);
        w(s.memory, s.observe, target, out_ptr, 4, 0x41000000u | (std::uint32_t(hash) & 0xffffu));
        clobber(20u, (policy == 2u) ? 0x80004005u : 0u);
        return;
    }
    if (target == 0x38759eu && site == 0x22772du) {
        if (policy == 6u) throw std::runtime_error("create sec fault");
        const std::uint32_t out_ptr = r(s.memory, s.gp[4] + 12u, 4);
        const std::uint32_t desc_ptr = r(s.memory, s.gp[4] + 8u, 4);
        const std::uint32_t flags_val = r(s.memory, desc_ptr + 4u, 4);
        w(s.memory, s.observe, target, kScratch, 4, flags_val ^ std::uint32_t(hash));
        w(s.memory, s.observe, target, out_ptr, 4, 0x42000000u | (std::uint32_t(hash) & 0xffffu));
        clobber(20u, (policy == 3u) ? 0x80004005u : 0u);
        return;
    }
    if (target == 0x38574fu || target == 0x3866c4u) {
        const std::uint32_t acc = r(s.memory, kScratch + 4u, 4);
        w(s.memory, s.observe, target, kScratch + 4u, 4, acc ^ site ^ std::uint32_t(hash));
        clobber(12u, std::uint32_t(random()));
        return;
    }
    if (target == 0x386700u || target == 0x386724u) {
        const std::uint32_t acc = r(s.memory, kScratch + 8u, 4);
        w(s.memory, s.observe, target, kScratch + 8u, 4, acc ^ site ^ std::uint32_t(hash));
        clobber(16u, std::uint32_t(random()));
        return;
    }
    if (target == 0x3857bfu) {
        const std::uint32_t acc = r(s.memory, kScratch + 12u, 4);
        w(s.memory, s.observe, target, kScratch + 12u, 4, acc ^ site ^ std::uint32_t(hash));
        clobber(20u, std::uint32_t(random()));
        return;
    }
    throw std::runtime_error("unexpected dispatch");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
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
    const unsigned shape = n % 10u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    constexpr std::uint32_t hw = 0x20020000u;

    for (std::uint32_t at = stack - 0xc0u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x227810u);
    m.put(stack + 4u, pick(32u));

    m.put(0x52d674u, hw);
    const std::uint16_t slot = (shape == 0u) ? 0x40u : std::uint16_t(pick(16u));
    m.put(hw + 0x6u, slot, 2);
    m.put(hw + 0x2ab0u, 0x40001000u);
    const std::uint32_t slot_base = hw + 0x1a18u + slot * 0x3cu;
    for (std::uint32_t off = 0u; off < 0x3cu; off += 4u) m.put(slot_base + off, std::uint32_t(rng()));
    for (std::uint32_t i = 0u; i < 4u; ++i) m.put(kScratch + i * 4u, std::uint32_t(rng()));

    if (shape == 8u) m.drop(hw);
    else if (shape == 9u) m.drop(hw + 0x2ab0u);

    random_abi(rng, c, stack);
    if (shape == 1u) c.abi.gp[1] = 0u;       // primary_only (bit0=0)
    else if (shape == 2u) c.abi.gp[1] = 1u;  // secondary_unplayed (bit0=1, bit1=0)
    else if (shape == 3u) c.abi.gp[1] = 3u;  // secondary_played (bit0=1, bit1=1)
    else if (shape == 4u) c.abi.gp[1] = 3u;  // secondary_failed
    else if (shape == 5u) c.abi.gp[1] = 1u;  // pri fail + sec unplayed
    else c.abi.gp[1] = 3u;

    if (shape == 4u) c.policy = 3u;      // sec fail
    else if (shape == 5u) c.policy = 2u; // pri fail
    else if (shape == 6u) c.policy = 5u; // fault create pri
    else if (shape == 7u) c.policy = 6u; // fault create sec
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_2275a0(v); }, route);
}
void reference(WorldState &s) { original::run_2275a0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_STARTUP_ALLOC_MIXBIN_STREAM");
    std::mt19937 rng(0x2275a0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 3u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
