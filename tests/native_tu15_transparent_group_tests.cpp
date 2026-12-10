// Validate native TU1.5 transparent render group dispatcher (423B0) against
// its source body in source_transparent_group_tu15_generated.cpp.
#include "rendering/native_tu15_transparent_group.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_transparent_group_detail;

namespace {
constexpr std::uint32_t desc_base = 0x10000000u;
constexpr std::uint32_t scratch = 0x10010000u;

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("Unexpected tail dispatch in 423b0");
    auto hash = mix(entry_hash(s, target), site);
    std::uint32_t pop_bytes = 4u;
    switch (target) {
    case 0x352d0u: pop_bytes = 12u; break;
    case 0x44c80u: pop_bytes = 36u; break;
    case 0x14ba0u: pop_bytes = 12u; break;
    case 0x14b40u: pop_bytes = 16u; break;
    case 0x15660u:
    case 0x15350u:
    case 0x44540u:
    case 0x445c0u:
    case 0x44360u: pop_bytes = 4u; break;
    default: throw std::runtime_error("Unexpected 423b0 dispatch");
    }
    for (std::uint32_t off = 0u; off < pop_bytes; off += 4u) {
        hash = mix(hash, r(s.memory, s.gp[4] + off, 4));
    }
    log_call(hash);
    w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));

    std::mt19937_64 random(hash);
    if (target == 0x44c80u) {
        // Simulate 44c80 populating the active layer bitmask at 0x4ce270!
        w(s.memory, s.observe, site, 0x4ce270u, 4, policy & 0x000fffffu);
    }
    if (target == 0x44360u) {
        const bool ret_true = (s.gp[7] == 0xfu) ? ((policy & (1u << 20)) != 0u) : ((policy & (1u << 21)) != 0u);
        s.gp[0] = (std::uint32_t(random()) & 0xffffff00u) | (ret_true ? 1u : 0u);
    } else {
        s.gp[0] = std::uint32_t(random());
    }
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += pop_bytes;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    dispatch_child(s, target, site, tail);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 12u;
    const auto stack = 0x20010100u + pick(32u) * 4u;

    for (std::uint32_t at = stack - 0x80u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(scratch, 0u);
    m.put(desc_base + 0x0u, pick(16u));
    m.put(desc_base + 0x4u, std::uint32_t(rng()));

    m.put(0x473690u, std::uint32_t(rng()));
    m.put(0x473694u, std::uint32_t(rng()));
    m.put(0x473698u, std::uint32_t(rng()));
    m.put(0x4920b8u, 5u);
    m.put(0x4920d4u, std::uint32_t(rng()));
    m.put(0x4920d8u, 0x22334455u);
    m.put(0x492295u, 0u, 1);
    m.put(0x492296u, 0u, 1);
    m.put(0x4c6842u, 1u, 1);
    m.put(0x4c6843u, 1u, 1);
    m.put(0x4ce26cu, 0x11223344u);
    m.put(0x4ce270u, 0x55667788u);
    m.put(0x4ce274u, 0u);
    m.put(0x4ce278u, 0u);

    constexpr std::uint32_t all_bits = (1u << 1) | (1u << 2) | (1u << 3) | (1u << 7) | (1u << 8) | (1u << 16);
    std::uint32_t custom_policy = all_bits | (1u << 20) | (1u << 21);

    switch (shape) {
    case 0u: // all bits OFF, aux OFF
        custom_policy = 0u;
        break;
    case 1u: // all bits ON, mode = 3 (< 4 -> out of range), guards = 0, aux ON
        m.put(0x4920b8u, 3u);
        break;
    case 2u: // all bits ON, mode = 8 (> 7 -> out of range), guard_a != 0
        m.put(0x4920b8u, 8u);
        m.put(0x492295u, 1u, 1);
        break;
    case 3u: // all bits ON, mode = 4 (boundary in range), guard_b != 0
        m.put(0x4920b8u, 4u);
        m.put(0x492296u, 1u, 1);
        break;
    case 4u: // all bits ON, mode = 7 (boundary in range), p3/p5 gates clear
        m.put(0x4920b8u, 7u);
        m.put(0x4c6842u, 0u, 1);
        m.put(0x4c6843u, 0u, 1);
        custom_policy = all_bits; // aux 7 & 8 OFF
        break;
    case 5u: // random subset of bits + aux
        custom_policy = std::uint32_t(rng()) & (all_bits | (1u << 20) | (1u << 21));
        m.put(0x4920b8u, pick(10u));
        break;
    case 11u: { // fault injection
        const std::uint32_t targets[]{desc_base, 0x4ce26cu, 0x473690u, 0x4920b8u, 0x492295u, 0x4c6842u};
        m.drop(targets[pick(6u)]);
        break;
    }
    default:
        m.put(0x4920b8u, pick(10u));
        break;
    }

    m.put(stack, 0x42300u + pick(0x100u));
    m.put(stack + 4u, desc_base);
    random_abi(rng, c, stack);
    c.policy = custom_policy;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_423b0(v); }, dispatch_child);
}
void reference(WorldState &s) { original::run_423b0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_TRANSPARENT_GROUP");
    std::mt19937 rng(0x423b0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
