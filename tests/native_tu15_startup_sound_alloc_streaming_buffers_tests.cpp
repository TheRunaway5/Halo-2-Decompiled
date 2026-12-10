// Validate native TU1.5 startup sound streaming buffers allocator (2131B0).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_startup_sound_alloc_streaming_buffers.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_startup_sound_alloc_streaming_buffers_detail;

namespace {
void stub_33b3ac(WorldState &s) {
    const auto hash = entry_hash(s, 0x33b3acu);
    log_call(hash);
    if (policy == 3u) throw std::runtime_error("alloc fault");
    std::mt19937_64 random(hash);
    s.gp[0] = (policy == 4u) ? 0u : (0x40000000u | (std::uint32_t(random()) & 0xfff00u));
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 20u; // stdcall ret 16
}

void stub_dispatch(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (policy == 2u && target == 0x166a80u) throw std::runtime_error("account fault");
    if (policy == 5u && target == 0x2dbc2eu) throw std::runtime_error("error report fault");
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += (target == 0x166a80u) ? 8u : 4u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_33b3ac(WorldState &s) { stub_33b3ac(s); }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t pc, bool b) {
    stub_dispatch(s, target, pc, b);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 7u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x213230u);
    m.put(0x4f2950u, 0x30000000u + pick(256u) * 4u);
    m.put(0x4f2954u, pick(4096u) * 4u);
    m.put(0x52be90u, 0u);
    m.put(0x52be94u, 0u);
    m.put(0x52be98u, 0u);
    if (shape == 6u) m.drop(0x52be98u);
    random_abi(rng, c, stack);
    if (shape == 1u) c.policy = 4u;
    else if (shape == 2u) c.policy = 2u;
    else if (shape == 3u) c.policy = 3u;
    else if (shape == 4u) c.policy = 5u;
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_2131b0(v); },
        [](auto &v) { stub_33b3ac(v); },
        [](auto &v, std::uint32_t target, std::uint32_t pc) { stub_dispatch(v, target, pc, false); });
}
void reference(WorldState &s) { original::run_2131b0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_STARTUP_SOUND_ALLOC_STREAMING_BUFFERS");
    std::mt19937 rng(0x2131b0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
