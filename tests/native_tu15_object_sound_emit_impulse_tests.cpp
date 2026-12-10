// Validate native TU1.5 object sound impulse emitter (18C000).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/objects/native_tu15_object_sound_emit_impulse.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_object_sound_emit_impulse_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    std::mt19937_64 random(hash);
    if (target == 0xbad60u) {
        // stdcall 3 args -> pops 12 + 4 = 16 bytes; writes output pos into caller frame
        const std::uint32_t acc = r(s.memory, kScratch, 4);
        w(s.memory, s.observe, 0xbad60u, kScratch, 4, acc ^ s.gp[3] ^ std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 16u;
        return;
    }
    if (target == 0x18bbc0u || target == 0xbc330u) {
        const std::uint32_t acc = r(s.memory, kScratch, 4);
        w(s.memory, s.observe, target, kScratch, 4, acc ^ s.gp[0] ^ s.gp[1] ^ std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    throw std::runtime_error("unexpected dispatch target");
}

void spatial_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x18c1f0u);
    log_call(hash);
    const std::uint32_t a0 = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t a1 = r(s.memory, s.gp[4] + 8u, 4);
    const std::uint32_t a2 = r(s.memory, s.gp[4] + 0xcu, 4);
    w(s.memory, s.observe, 0x18c1f0u, kScratch, 4, a0 ^ a1 ^ a2 ^ s.gp[3] ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 16u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
static void run_18c1f0(WorldState &s) { spatial_child(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const auto stack = 0x20010500u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x100u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x18c082u);

    constexpr std::uint32_t vec_ptr = 0x10020000u;
    constexpr std::uint32_t desc_ptr = 0x10022000u;
    m.put(0x474d04u, vec_ptr);
    m.put(vec_ptr + 0x0u, std::uint32_t(rng()));
    m.put(vec_ptr + 0x4u, std::uint32_t(rng()));
    m.put(vec_ptr + 0x8u, std::uint32_t(rng()));
    m.put(desc_ptr + 0x4u, std::uint32_t(rng()));
    m.put(desc_ptr + 0x8u, std::uint32_t(rng()));
    m.put(kScratch, 0u);

    if (n % 5u == 4u) {
        const std::uint32_t drops[]{0x474d04u, vec_ptr, desc_ptr};
        m.drop(drops[pick(3u)]);
    }

    random_abi(rng, c, stack);
    c.abi.gp[7] = desc_ptr;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_18c000(v); }, route, spatial_child);
}
void reference(WorldState &s) { original::run_18c000(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_OBJECT_SOUND_EMIT_IMPULSE");
    std::mt19937 rng(0x18c000u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
